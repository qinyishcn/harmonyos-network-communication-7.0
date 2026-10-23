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

#ifndef EAT_EAT_WORKER_H
#define EAT_EAT_WORKER_H

#include "eat.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_WorkerPool EAT_WorkerPool;
typedef struct EAT_Worker EAT_Worker;

typedef struct EAT_WorkerExternalPollDriver {
    void *pollDriverPool;
    // Obtains the pollDriver specified by |index| from the worker pool.
    void *(*getPollDriver)(void *pollDriverPool, uint32_t index);
    // Add execution |context| to |pollDriver|, and |pollDriver| will schedule it periodically.
    // |executionEntry| return false when it's time to exit, and |pollDriver| will remove external execution |context|.
    EAT_ErrorCode (*addExecutionContext)(void *pollDriver, void *context,
        bool (*executionEntry)(void *context, uint64_t timeout, uint64_t *nextTimeout));
    // Delete external execution |context| from |worker|, and |worker| will not schedule it after calling.
    EAT_ErrorCode (*deleteExecutionContext)(void *pollDriver, void *context);
    // wakeup |pollDriver| to run external execution context specified by |context|.
    void (*wakeupExecutionContext)(void *pollDriver, void *context);
} EAT_WorkerExternalPollDriver;

typedef struct EAT_WorkerPoolConfig {
    bool needsCreateThread;          // Whether to create an independent thread for eat.
    const char *coreMask;            // Number of threads to be created, Bind CPU cores in binary mode.
                                     // user MUST ensure that it ends with "\0".
    //  external poll driver for EAT worker. It will be ignored if |needsCreateThread| is true.
    const EAT_WorkerExternalPollDriver *externalPollDriver;
    bool enableUvs;                  // Whether enable the support for uvs
    // Number of worker threads that are not bound to CPU cores, less than coreMask
    // When coreMask is NULL, indicate the number of worker that are not bound to CPU cores
    uint16_t workerCount;
    uint32_t listenerPktQueueSize;    // Whether to set listener packet queue size
    uint32_t connectionPktQueueSize;  // Whether to set connection packet queue size
} EAT_WorkerPoolConfig;

/**
 * @brief Initializes the worker thread pool. Multiple threads are created.
 * @param config configuration for worker pool.
 * @param newWorkerPool;  // Variable used for the internal thread pool of the Eat.
 * @return EAT_ErrorCode Whether the thread pool is successfully created.
 */
EAT_EXPORT EAT_ErrorCode EAT_WorkerPoolInitialize(const EAT_WorkerPoolConfig *config, EAT_WorkerPool **newWorkerPool);

/**
 * @brief Cancel the worker thread pool and release the worker threads in the pool.
 * @param workerPool Specified Thread Pool.
 * @return none.
 */
EAT_EXPORT void EAT_WorkerPoolUninitialize(EAT_WorkerPool *workerPool);

/**
 * @brief Get the count of workers of the pool.
 * @param workerPool Specified Thread Pool.
 * @return The count of workers in the pool.
 */
EAT_EXPORT uint32_t EAT_WorkerPoolGetWorkerCount(EAT_WorkerPool *workerPool);

/**
 * @brief Obtains the specified worker thread from the thread pool.
 * @param workerPool worker thread pool.
 * @param index Index worker in the thread pool.
 * @return EAT_worker Specified worker in the thread pool.
 */
EAT_EXPORT EAT_Worker *EAT_WorkerPoolGetWorker(EAT_WorkerPool *workerPool, uint16_t index);

/**
 * @brief Add eat to the worker queue.
 * @param worker EAT worker.
 * @param eat EAT instance.
 * @return none.
 */
EAT_EXPORT void EAT_WorkerQueueEat(EAT_Worker *worker, EAT *eat);

/**
 * @brief Removes eat from the worker thread.
 * @param worker EAT worker.
 * @param eat EAT in the worker thread.
 * @return bool Check whether eat is successfully deleted from the worker.
 */
EAT_EXPORT bool EAT_WorkerDeleteEat(EAT_Worker *worker, EAT *eat);

/**
 * @brief Add eat to the worker queue of the specified thread.
 * @param event Workers to be placed in the EAT.
 * @param EAT instance.
 * @return none.
 */
EAT_EXPORT void EAT_WorkerProcessEat(void *event, EAT *eat);

/**
 * @brief Actively Schedule the Eat thread.
 * @param worker EAT worker.
 * @param timeOutUs(relative time) Control how much time can be executed.
 * @param nextTimerUs Next Eat Execution Time.
 * @return bool Indicates whether the scheduling is successful.
 */
EAT_EXPORT bool EAT_RunSchedule(void *worker, uint64_t timeOutUs, uint64_t *nextTimerUs);

/**
 * @brief Actively obtains Timeout interval of a worker.
 * @param worker EAT Indicates the thread where the thread is located.
 * @return int64_t Timeout, which is a relative time not less than 0, indicates no worker or eat to process when return
 * negative.
 */
EAT_EXPORT int64_t EAT_GetTimeOutUs(void *worker);

/**
 * @brief The function enable EAT worker running.
 * @param worker EAT worker.
 */
EAT_EXPORT EAT_ErrorCode EAT_WorkerStart(EAT_Worker *worker);

/**
 * @brief The function synchronously disable EAT worker running.
 * @param worker EAT worker.
 */
EAT_EXPORT EAT_ErrorCode EAT_WorkerStop(EAT_Worker *worker);

#ifdef __cplusplus
}
#endif

#endif  // EAT_EAT_WORKER_H
