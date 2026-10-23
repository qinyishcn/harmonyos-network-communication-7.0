/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "worker.h"

#include <string.h>

#include "api.h"
#include "clock.h"
#include "connection.h"
#include "platform_mutex.h"
#include "platform_posix.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_WORKER
#define MAXINUM_EAT_IN_WORKER 100
#define MAXINUM_WORKER_IN_WORKERPOOL 256
#define MAXINUM_WORKER_COUNT 256
#define WAIT_EXTERNAL_DRIVER_COUNT 10
#define WAIT_EXTERNAL_DRIVER_TIMEOUT_US 10000

uint32_t g_eachListenerPktQueueSize = EAT_LISTENER_QUEUE_SIZE;
uint32_t g_eachConnectionPktQueueSize = EAT_RECV_QUEUE_SIZE;

static inline void EAT_WorkerLock(EAT_Worker *worker)
{
    EAT_LockAcquire(&worker->lock);
}

static inline void EAT_WorkerUnLock(EAT_Worker *worker)
{
    EAT_LockRelease(&worker->lock);
}

static void EAT_RunWorkerLoop(EAT_Worker *worker, uint64_t timeOutUs, uint64_t *nextTimerUs)
{
    if (worker == NULL) {
        EAT_LOG_DTL("worker is null");
        return;
    }
    uint64_t workerNextTimerUs = 0;
    EAT_WorkerProcess(worker, timeOutUs, &workerNextTimerUs);
    worker->timeOutUs = EAT_CurrentTimeUs64() + workerNextTimerUs;
    if (nextTimerUs != NULL) {
        *nextTimerUs = workerNextTimerUs;
    }
}

static void EAT_ThreadCallBack(void *worker)
{
    EAT_Worker *work = (EAT_Worker *)worker;
    work->pid = EAT_CurrentThreadID();
    uint64_t nextWaitTime = 0;
    while (work->enabled) {
        EAT_RunWorkerLoop(work, UINT64_MAX, &nextWaitTime);
        if (nextWaitTime == 0) {
            continue;
        }
        PlatEventBlockWaitRecv(&work->ready, nextWaitTime);
    }
}

static void WorkerStaticInit(EAT_Worker *worker)
{
    worker->maxLoadNum = MAXINUM_EAT_IN_WORKER;
    worker->enabled = false;
    worker->clean = false;
    worker->eatThread = false;
    atomic_init(&worker->useCount, 0);
    HLIST_INIT(&worker->eats);
    EAT_FlexCachePoolInit(&worker->cachePool);
    worker->workerIdx = 0;
}

// EAT_WorkerInitialize 初始化EAT的Worker
EAT_ErrorCode EAT_WorkerInitialize(EAT_Worker *worker, const EAT_WorkerConfig *cfg)
{
    const EAT_WorkerExternalPollDriver *externalPollDriver = cfg->externalPollDriver;

    WorkerStaticInit(worker);
    if (cfg->needsCreateThread) {
        worker->eatThread = true;
        worker->workerIdx = cfg->workerIndex;
    } else if (externalPollDriver) {
        worker->pollDriver = externalPollDriver->getPollDriver(externalPollDriver->pollDriverPool, cfg->workerIndex);
        if (worker->pollDriver == NULL) {
            EAT_LOG_ERR("Failed to get external poll driver for worker %u", cfg->workerIndex);
            return EAT_ERROR_CODE_FAILED;
        }
        worker->workerIdx = cfg->workerIndex;
    }

    EAT_LockInit(&worker->lock, cfg->lockFree);
    (void)PlatEventInit(&worker->ready);
    if (!EAT_TimerInitialize(&worker->timer, EAT_CurrentTimeUs64())) {
        EAT_LOG_ERR("Failed to create timer");
        EAT_LockUninit(&worker->lock);
        (void)PlatEventDestroy(&worker->ready);
        return EAT_ERROR_CODE_FAILED;
    }
    if (worker->eatThread) {
        worker->cpuIndex = cfg->cpuIndex % EAT_CpuCount();
        worker->setAffinity = cfg->setAffinity;
    } else if (externalPollDriver) {
        worker->addExecutionContext = externalPollDriver->addExecutionContext;
        worker->deleteExecutionContext = externalPollDriver->deleteExecutionContext;
        worker->wakeupExecutionContext = externalPollDriver->wakeupExecutionContext;
    }

    return EAT_WorkerStart(worker);
}

EAT_ErrorCode EAT_WorkerUninitialize(EAT_Worker *worker)
{
    EAT_FlexCachePoolUninit(&worker->cachePool);
    if (worker->enabled) {
        (void)EAT_WorkerStop(worker);
    }
    int retry = WAIT_EXTERNAL_DRIVER_COUNT;
    while (EAT_GetTimeOutUs(worker) >= 0) {
        if (worker->pollDriver) {
            if (retry-- > 0) {
                usleep(WAIT_EXTERNAL_DRIVER_TIMEOUT_US);
                continue;
            }
            EAT_LOG_ERR("worker uninitialize failed, external objects may need to schedule, eats size[%d]",
                worker->eats.size);
            return EAT_ERROR_CODE_FAILED;
        }
        EAT_RunSchedule(worker, UINT64_MAX, NULL);
    }
    if (!HLIST_EMPTY(&worker->eats)) {
        EAT_LOG_ERR("worker uninitialize failed, eats size[%d] is not empty", worker->eats.size);
        return EAT_ERROR_CODE_FAILED;
    }
    EAT_LockUninit(&worker->lock);
    (void)PlatEventDestroy(&worker->ready);

    EAT_TimerFinalize(&worker->timer);

    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_FreeWorkerPool(EAT_WorkerPool *workerPool)
{
    if (workerPool != NULL) {
        free((void *)workerPool);
    }
    EAT_LOG_DTL("worker pool was free");
}

EAT_EXPORT void EAT_WorkerQueueEat(EAT_Worker *worker, EAT *eat)
{
    if (eat == NULL || worker == NULL) {
        EAT_LOG_WARN("eat or worker is null");
        return;
    }

    EAT_WorkerLink *workerLink = (EAT_WorkerLink *)malloc(sizeof(EAT_WorkerLink));
    if (workerLink == NULL) {
        EAT_LOG_WARN("failed to allocate memory for workLink");
        return;
    }
    workerLink->eat = eat;
    eat->cachePool = &worker->cachePool;

    EAT_WorkerLock(worker);
    if (eat->workLink != NULL) {
        EAT_WorkerUnLock(worker);
        free(workerLink);
        EAT_LOG_WARN("eat is already in worker");
        return;
    }
    eat->workLink = (void *)workerLink;
    if (worker->eatThread || worker->pollDriver) {
        eat->lockFree = false;
    } else {
        eat->lockFree = true;
    }
    HlistAddTail(&worker->eats, &workerLink->link);
    EAT_WorkerUnLock(worker);
    EAT_WorkerGet(worker);

    EAT_WorkerProcessEat(worker, eat);
}

bool EAT_WorkerIsIdle(const EAT_Worker *worker)
{
    if (worker != NULL) {
        return HLIST_EMPTY(&worker->eats);
    }
    EAT_LOG_WARN("failed to worker is null.");
    return false;
}

bool EAT_WorkerIsOverloaded(EAT_Worker *worker)
{
    return worker->eats.size > worker->maxLoadNum;
}

void EAT_SetMaxWorkerLoadEatNum(EAT_Worker *worker, uint32_t num)
{
    worker->maxLoadNum = num;
}

EAT_EXPORT bool EAT_WorkerDeleteEat(EAT_Worker *worker, EAT *eat)
{
    if (worker == NULL || eat == NULL) {
        EAT_LOG_DTL("The worker fails to delete the eat because the worker or eat is empty.");
        return false;
    }

    EAT_WorkerLock(worker);
    EAT_WorkerLink *wl = (EAT_WorkerLink *)eat->workLink;
    if (wl == NULL || !HLIST_NODE_LINKED(&wl->link) || wl->link.list == NULL) {
        EAT_WorkerUnLock(worker);
        EAT_LOG_DTL("eat is not in worker");
        return false;
    }

    HlistDel(&worker->eats, &wl->link);
    eat->workLink = NULL;
    eat->lockFree = false;
    EAT_WorkerUnLock(worker);
    EAT_WorkerPut(worker);

    free(wl);
    EAT_LOG_DTL("delete eat[%lu] from worker success", EAT_GetConnSrcId(eat->conn));
    return true;
}

static void WorkerConfigInit(
    EAT_WorkerConfig *cfg, const EAT_WorkerPoolConfig *poolConfig, uint32_t workerIdx, uint32_t cpuIdx)
{
    cfg->workerIndex = workerIdx;
    cfg->cpuIndex = cpuIdx;
    cfg->needsCreateThread = poolConfig->needsCreateThread;
    cfg->lockFree = false;
    cfg->externalPollDriver = poolConfig->externalPollDriver;
}

static int WorkerPoolConfigCheck(const EAT_WorkerPoolConfig *config, EAT_WorkerPool **newWorkerPool)
{
    if (config == NULL || newWorkerPool == NULL) {
        EAT_LOG_ERR("EAT_WorkerPoolConfig or EAT_WorkerPool is NULL");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if ((!config->needsCreateThread) && (config->externalPollDriver != NULL)) {
        if ((config->externalPollDriver->getPollDriver == NULL) ||
            (config->externalPollDriver->addExecutionContext == NULL) ||
            (config->externalPollDriver->wakeupExecutionContext == NULL) ||
            (config->externalPollDriver->deleteExecutionContext == NULL)) {
            EAT_LOG_ERR("INVALID parameter externalPollDriver");
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static int CheckProcCount(
    const char *coreMask, uint16_t workerCount, EAT_ProcConfig *procConfig, EAT_WorkerConfig *workerCfg)
{
    if (workerCount == 0) {
        return EAT_ERROR_CODE_SUCCESS;
    }

    if (workerCount > MAXINUM_WORKER_COUNT) {
        EAT_LOG_ERR("The value of workerCount exceeds the maximum.");
        if (procConfig->procList != NULL) {
            EAT_FREE(procConfig->procList, EAT_MEM_DEFAULT);
        }
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (coreMask == NULL && procConfig->procCount == 0) {
        procConfig->procCount = workerCount;
        procConfig->procList = NULL;
        workerCfg->setAffinity = false;
    } else {
        if (workerCount > procConfig->procCount) {
            EAT_LOG_ERR("Check whether the workerCount and coreMask parameters conflict");
            if (procConfig->procList != NULL) {
                EAT_FREE(procConfig->procList, EAT_MEM_DEFAULT);
            }
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_WorkerPoolInitialize(const EAT_WorkerPoolConfig *config, EAT_WorkerPool **newWorkerPool)
{
    if (WorkerPoolConfigCheck(config, newWorkerPool) != EAT_ERROR_CODE_SUCCESS) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_ProcConfig procConfig = {0};
    uint16_t workerCount = config->workerCount;
    EAT_ErrorCode errorCode = EAT_ERROR_CODE_SUCCESS;
    if (config->coreMask != NULL) {
        errorCode = EAT_ParseCoreMask(config->coreMask, &procConfig);
        if (errorCode != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("INVALID coreMask");
            return errorCode;
        }
    }
    // When needsCreateThread is true, procCount cannot be 0 or coreMask cannot be empty.
    // When needCreateThread is false, procCount can be 0 or coreMask can be empty. In this case, procCount is 64.
    if (procConfig.procCount == 0 || config->coreMask == NULL) {
        if (workerCount == 0 && config->needsCreateThread) {
            EAT_LOG_ERR("Check whether the needsCreateThread and coreMask parameters conflict");
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
        procConfig.procCount = (config->needsCreateThread) ? procConfig.procCount : MAXINUM_WORKER_IN_WORKERPOOL;
    }
    g_eachListenerPktQueueSize =
        config->listenerPktQueueSize == 0 ? EAT_LISTENER_QUEUE_SIZE : config->listenerPktQueueSize;
    g_eachConnectionPktQueueSize =
        config->connectionPktQueueSize == 0 ? EAT_RECV_QUEUE_SIZE : config->connectionPktQueueSize;

    EAT_WorkerConfig workerCfg;
    workerCfg.setAffinity = true;

    errorCode = CheckProcCount(config->coreMask, workerCount, &procConfig, &workerCfg);
    if (errorCode != EAT_ERROR_CODE_SUCCESS) {
        return errorCode;
    }

    EAT_WorkerPool *workerPool =
        (EAT_WorkerPool *)calloc(1, (sizeof(EAT_WorkerPool) + procConfig.procCount * sizeof(EAT_Worker)));
    if (workerPool == NULL) {
        EAT_FREE(procConfig.procList, EAT_MEM_DEFAULT);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    workerPool->workerCount = procConfig.procCount;

    for (uint16_t i = 0; i < procConfig.procCount; i++) {
        WorkerConfigInit(&workerCfg,
            config,
            i,
            (config->needsCreateThread && workerCfg.setAffinity) ? procConfig.procList[i] : (uint32_t)0);
        errorCode = EAT_WorkerInitialize(&workerPool->workers[i], &workerCfg);
        if (errorCode != EAT_ERROR_CODE_SUCCESS) {
            for (uint16_t j = 0; j < i; j++) {
                (void)EAT_WorkerUninitialize(&workerPool->workers[j]);
            }
            EAT_FREE(procConfig.procList, EAT_MEM_DEFAULT);
            EAT_FreeWorkerPool(workerPool);
            return errorCode;
        }
    }
    EAT_FREE(procConfig.procList, EAT_MEM_DEFAULT);
    *newWorkerPool = workerPool;
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT void EAT_WorkerPoolUninitialize(EAT_WorkerPool *workerPool)
{
    if (workerPool == NULL) {
        EAT_LOG_WARN("workerPool is null");
        return;
    }
    EAT_ErrorCode errorCode;

    for (uint16_t i = 0; i < workerPool->workerCount; i++) {
        errorCode = EAT_WorkerUninitialize(&workerPool->workers[i]);
        if (errorCode != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("worker [%d] uninitialize failed", i);
        }
    }
    EAT_FreeWorkerPool(workerPool);
}

EAT_EXPORT uint32_t EAT_WorkerPoolGetWorkerCount(EAT_WorkerPool *workerPool)
{
    if (workerPool == NULL) {
        return 0;
    }

    return workerPool->workerCount;
}

EAT_EXPORT EAT_Worker *EAT_WorkerPoolGetWorker(EAT_WorkerPool *workerPool, uint16_t index)
{
    if (workerPool == NULL) {
        return NULL;
    }

    uint16_t i = index;
    if (i >= workerPool->workerCount) {
        i = (uint16_t)(workerPool->workerCount - 1);
    }

    return &workerPool->workers[i];
}

EAT_EXPORT void EAT_WorkerProcessEat(void *event, EAT *eat)
{
    if (event == NULL || eat == NULL) {
        EAT_LOG_ERR("event or eat is null");
        return;
    }
    EAT_Worker *worker = (EAT_Worker *)event;
    worker->isNotified = true;
    if (worker->eatThread) {
        (void)PlatEventSend(&worker->ready);
    } else if (worker->pollDriver && worker->wakeupExecutionContext) {
        // wakeup external driver to run EAT_RunSchedule for worker
        worker->wakeupExecutionContext(worker->pollDriver, worker);
    }
}

void EAT_WorkerProcess(EAT_Worker *worker, uint64_t timeOutUs, uint64_t *nextTimerUs)
{
    uint64_t startScheduleTime = 0;
    uint64_t minNextTimerUs = UINT64_MAX;
    worker->isNotified = false;
    if (HLIST_EMPTY(&worker->eats)) {
        *nextTimerUs = minNextTimerUs;
        return;
    }
    uint32_t eatCnt = worker->eats.size;

    for (uint32_t i = 0; i < eatCnt; i++) {
        uint64_t currentTime = EAT_CurrentTimeUs64();
        if (i == 0) {
            startScheduleTime = currentTime;
        }
        if (timeOutUs != UINT64_MAX && (currentTime - startScheduleTime >= timeOutUs)) {
            minNextTimerUs = 0;
            break;
        }

        EAT_WorkerLock(worker);
        HlistNode *workerLinkNode = HlistPopHead(&worker->eats);
        EAT_WorkerLink *wl = EAT_WorkerLinkCast(workerLinkNode);
        if (wl == NULL) {
            EAT_WorkerUnLock(worker);
            continue;
        }
        if (wl->eat == NULL) {
            EAT_LOG_DTL("exist worker link without EAT.");
            free(wl);
            EAT_WorkerUnLock(worker);
            continue;
        }
        wl->eat->workLink = NULL;
        EAT_WorkerUnLock(worker);
        if (worker->clean && wl->eat->state.isFinalized == 0) {
            EAT_Finalize(wl->eat, NULL);
        }

        uint64_t nextTime = 0;
        EAT_ErrorCode err = EAT_MainProcess(wl->eat, currentTime, &nextTime);
        if (err != EAT_ERROR_CODE_SUCCESS) {
            free(wl);
            EAT_WorkerPut(worker);
            continue;
        }
        minNextTimerUs = nextTime < minNextTimerUs ? nextTime : minNextTimerUs;
        EAT_WorkerLock(worker);
        HlistAddTail(&worker->eats, workerLinkNode);
        wl->eat->workLink = wl;
        EAT_WorkerUnLock(worker);
    }

    *nextTimerUs = minNextTimerUs;
}

EAT_EXPORT EAT_ErrorCode EAT_WorkerStart(EAT_Worker *worker)
{
    if (worker == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    if (worker->enabled) {
        return EAT_ERROR_CODE_SUCCESS;
    }
    worker->enabled = true;
    EAT_ErrorCode errorCode = EAT_ERROR_CODE_SUCCESS;
    if (worker->eatThread) {
        EAT_ThreadConfig threadConfig = {
            .callBack = (ThreadCallBack)EAT_ThreadCallBack,
            .index = worker->cpuIndex,
            .context = worker,
            .setAffinity = worker->setAffinity
        };
        (void)sprintf_s((char *)threadConfig.name, MAX_THREAD_NAME_LENGTH, "eat_worker%u", worker->cpuIndex);
        errorCode = EAT_IoThreadCreate(&threadConfig, &worker->thread);
        if (errorCode != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("Failed to create the worker thread.");
        }
    } else if (worker->pollDriver) {
        errorCode = worker->addExecutionContext(worker->pollDriver, worker, EAT_RunSchedule);
        if (errorCode != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("Failed to register external poll driver.");
        }
    }
    if (errorCode == EAT_ERROR_CODE_SUCCESS) {
        worker->clean = false;
    } else {
        worker->enabled = false;
    }
    return errorCode;
}

EAT_EXPORT EAT_ErrorCode EAT_WorkerStop(EAT_Worker *worker)
{
    if (worker == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    if (!worker->enabled) {
        return EAT_ERROR_CODE_SUCCESS;
    }
    EAT_ErrorCode errorCode = EAT_ERROR_CODE_SUCCESS;
    worker->enabled = false;
    if (worker->eatThread) {
        (void)PlatEventSend(&worker->ready);
        EAT_ThreadWait(&worker->thread);
    } else if (worker->pollDriver) {
        // delete external driver to run EAT_RunSchedule for worker
        errorCode = worker->deleteExecutionContext(worker->pollDriver, worker);
    }
    worker->clean = true;
    return errorCode;
}

EAT_EXPORT bool EAT_RunSchedule(void *worker, uint64_t timeOutUs, uint64_t *nextTimerUs)
{
    if (worker == NULL) {
        return false;
    }
    EAT_Worker *work = (EAT_Worker *)worker;
    EAT_RunWorkerLoop(work, timeOutUs, nextTimerUs);
    return true;
}

EAT_EXPORT int64_t EAT_GetTimeOutUs(void *worker)
{
    if (worker == NULL) {
        return -1;
    }
    EAT_Worker *work = (EAT_Worker *)worker;
    atomic_uint useCount = atomic_load(&work->useCount);
    if (useCount == 0) {
        return -1;
    }

    if (work->isNotified) {
        return 0;
    }
    int64_t diffTime = (int64_t)(work->timeOutUs - EAT_CurrentTimeUs64());
    return diffTime < 0 ? 0 : diffTime;
}