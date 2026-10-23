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

#ifndef EAT_WORKER_H
#define EAT_WORKER_H

#ifndef WIN32
#include <unistd.h>
#endif

#ifdef __cplusplus
#include <atomic>
using std::atomic_uint;
#else
#include <stdatomic.h>
#endif

#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>

#include "defines.h"
#include "platform_mutex.h"
#include "timer.h"
#include "eat_worker.h"
#include "flex_cache.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_WorkerLink {
    HlistNode link;
    EAT *eat;
} EAT_WorkerLink;

static inline EAT_WorkerLink *EAT_WorkerLinkCast(HlistNode *node)
{
    return (node == NULL) ? NULL : EAT_CONTAINER_OF(node, EAT_WorkerLink, link);
}

struct EAT_Worker {
    PlatEvent ready;
    pthread_t thread;
    PlatSpinLock lock;
    Hlist eats;
    EAT_Timer timer;
    uint32_t maxLoadNum;
    uint32_t cpuIndex;
    uint64_t timeOutUs;
    uint64_t startTime;
    uint32_t pid;
    atomic_uint useCount;
    bool isNotified;
    bool eatThread;
    bool setAffinity;
    volatile bool enabled;
    volatile bool clean;
    void *pollDriver;
    // Add execution |context| to |pollDriver|, and |pollDriver| will schedule it periodically.
    // |executionEntry| return false when it's time to exit, and |pollDriver| will remove external execution |context|.
    EAT_ErrorCode (*addExecutionContext)(void *pollDriver, void *context,
        bool (*executionEntry)(void *context, uint64_t timeout, uint64_t *nextTimeout));
    // Delete external execution |context| from |worker|, and |worker| will not schedule it after calling.
    EAT_ErrorCode (*deleteExecutionContext)(void *pollDriver, void *context);
    // wakeup |pollDriver| to run external execution context specified by |context|.
    void (*wakeupExecutionContext)(void *pollDriver, void *context);
    EAT_FlexCachePool cachePool;
    int32_t workerIdx;
};

struct EAT_WorkerPool {
    uint16_t workerCount;
    EAT_Worker workers[0];
};

typedef struct EAT_WorkerConfig {
    uint32_t workerIndex;
    uint32_t cpuIndex;

    bool needsCreateThread; // whether to create an independent thread for eat.
    bool lockFree;          // whether the worker is lock free

    const EAT_WorkerExternalPollDriver *externalPollDriver; // external poll driver for EAT worker
    bool setAffinity; // whether Bind the worker thread to the CPU.
} EAT_WorkerConfig;

bool EAT_WorkerIsOverloaded(EAT_Worker *worker);

EAT_ErrorCode EAT_WorkerInitialize(EAT_Worker *worker, const EAT_WorkerConfig *cfg);

EAT_ErrorCode EAT_WorkerUninitialize(EAT_Worker *worker);

bool EAT_WorkerIsIdle(const EAT_Worker *worker);

void EAT_FreeWorkerPool(EAT_WorkerPool *workerPool);

void EAT_SetMaxWorkerLoadEatNum(EAT_Worker *worker, uint32_t num);

void EAT_WorkerProcess(EAT_Worker *worker, uint64_t timeOutUs, uint64_t *nextTimerUs);

static inline void EAT_WorkerGet(EAT_Worker *worker)
{
#ifdef __cplusplus
    worker->useCount.fetch_add(1);
#else
    atomic_fetch_add(&worker->useCount, 1);
#endif
}

static inline void EAT_WorkerPut(EAT_Worker *worker)
{
#ifdef __cplusplus
    worker->useCount.fetch_sub(1);
#else
    atomic_fetch_sub(&worker->useCount, 1);
#endif
}

#ifdef __cplusplus
}
#endif

#endif