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

#ifndef DCP_RPC_THREADPOOL_H
#define DCP_RPC_THREADPOOL_H

#include "nstackx_util.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DCP_DATA_SEMWAIT_TIMEOUT 100000000

typedef struct {
    uint8_t valid;
    pthread_t *workTid;
    uint32_t coreThreadNum;
    uint32_t maxThreadNum;
    uint32_t timeOut;
    uint32_t taskNumPerThread;
    uint32_t curThreadNum;
} ThreadPoolContext;

typedef struct {
    uint32_t index;
    uint32_t isCore;
    void *arg;
} ThreadArgs;

int32_t InitThreadPool(uint32_t coreThreadNum, uint32_t maxThreadNum, uint32_t timeOut, uint32_t taskNumPerThread);
int32_t AddOneWorkThread(void *(*entry)(void *), void *arg, uint32_t isCore);
bool IsThreadPoolStart(void);
bool IsNeedNewThread(uint32_t taskCount);
ThreadPoolContext* GetThreadPoolContext(void);
void DestroyOneThread(uint32_t index, uint32_t spendTime, uint32_t timeOut);
void DeInitThreadPool(void);


#ifdef __cplusplus
}
#endif

#endif /* DCP_RPC_THREADPOOL_H */
