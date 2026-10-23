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

#include "dcp_rpc_threadpool.h"

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "securec.h"

#include <stdint.h>

#define TAG "NSTACKX_RPC_THREADPOOL"

ThreadPoolContext g_threadPoolContext = {0};

int32_t g_runStatus = 1;

static int32_t GetNewThreadIndex(void)
{
    int32_t index;

    for (index = 0; index < (int32_t)g_threadPoolContext.maxThreadNum; index++) {
        if (g_threadPoolContext.workTid[index] == INVALID_TID) {
            return index;
        }
    }

    LOGI(TAG, "thread pool is full, current thread num is %u max thread num is %u",
        g_threadPoolContext.curThreadNum, g_threadPoolContext.maxThreadNum);

    return -1;
}

int32_t AddOneWorkThread(void *(*entry)(void *), void *arg, uint32_t isCore)
{
    int32_t ret;
    int32_t index = GetNewThreadIndex();
    if (index < 0) {
        return NSTACKX_EFAILED;
    }
    ThreadArgs *temp = (ThreadArgs *)malloc(sizeof(ThreadArgs));
    if (temp == NULL) {
        LOGE(TAG, "malloc failed");
        return NSTACKX_EFAILED;
    }
    temp->index = (uint32_t)index;
    temp->isCore = isCore;
    temp->arg = arg;
    ret = PthreadCreate(&(g_threadPoolContext.workTid[index]), NULL, entry, temp);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "create work thread failed");
        free(temp);
        return NSTACKX_EFAILED;
    }

    __sync_fetch_and_add(&(g_threadPoolContext.curThreadNum), 1);

    return ret;
}

void DestroyOneThread(uint32_t index, uint32_t spendTime, uint32_t timeOut)
{
    g_threadPoolContext.workTid[index] = INVALID_TID;
    __sync_fetch_and_sub(&(g_threadPoolContext.curThreadNum), 1);
    LOGI(TAG, "work thread%u exit because of timeOut spendTime %u timeOut %u", index, spendTime, timeOut);
}

ThreadPoolContext* GetThreadPoolContext(void)
{
    return &g_threadPoolContext;
}

void DeInitThreadPool(void)
{
    uint32_t index;

    if (g_threadPoolContext.valid == 0) {
        LOGI(TAG, "thread pool has deinit!");
        return;
    }

    g_threadPoolContext.valid = 0;

    g_runStatus = 0;

    for (index = 0; index < g_threadPoolContext.maxThreadNum; index++) {
        if (g_threadPoolContext.workTid[index] != INVALID_TID) {
            PthreadJoin(g_threadPoolContext.workTid[index], NULL);
            g_threadPoolContext.workTid[index] = INVALID_TID;
        }
    }

    if (g_threadPoolContext.workTid != NULL) {
        free(g_threadPoolContext.workTid);
        g_threadPoolContext.workTid = NULL;
    }

    LOGI(TAG, "deinit thread pool success!");
}

int32_t InitThreadPool(uint32_t coreThreadNum, uint32_t maxThreadNum, uint32_t timeOut, uint32_t taskNumPerThread)
{
    uint32_t index;

    g_threadPoolContext.coreThreadNum = coreThreadNum;
    g_threadPoolContext.maxThreadNum = maxThreadNum;
    g_threadPoolContext.timeOut = timeOut;
    g_threadPoolContext.taskNumPerThread = taskNumPerThread;

    g_threadPoolContext.curThreadNum = 0;

    g_threadPoolContext.workTid = (pthread_t *)malloc(sizeof(pthread_t) * maxThreadNum);
    if (g_threadPoolContext.workTid == NULL) {
        LOGE(TAG, "malloc failed");
        return NSTACKX_EFAILED;
    }

    for (index = 0; index < maxThreadNum; index++) {
        g_threadPoolContext.workTid[index] = INVALID_TID;
    }

    g_threadPoolContext.valid = 1;

    LOGI(TAG, "init thread pool success");

    return NSTACKX_EOK;
}

bool IsThreadPoolStart(void)
{
    return (g_threadPoolContext.valid == 1) ? true : false;
}

bool IsNeedNewThread(uint32_t taskCount)
{
    if (taskCount > g_threadPoolContext.curThreadNum * g_threadPoolContext.taskNumPerThread) {
        return true;
    } else {
        return false;
    }
}
