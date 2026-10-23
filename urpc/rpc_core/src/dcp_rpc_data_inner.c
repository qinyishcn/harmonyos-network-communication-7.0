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

#include "dcp_rpc_data_inner.h"

#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_timer.h"
#include "nstackx_error.h"
#include "dcp_rpc_time.h"

#define TAG "NSTACKX_RPC_DATA_INNER"

int32_t InitRpcDataNodeWithBuffer(RpcDataNode *node, int32_t serviceId, uint32_t funId,
    UrpcCallBuffer *callBuffer)
{
    struct timeval now;

    (void)GetTimeOfDay(&now, NULL);
    node->sec = (uint32_t)now.tv_sec;
    node->usec = (uint32_t)now.tv_usec;
    node->serviceId = serviceId;
    node->functionId = funId;

    node->totalSize = callBuffer->totalSize;
    node->offset = callBuffer->offset;
    node->workerId = callBuffer->workerId;
    node->tokenId = callBuffer->tokenId;
    node->priority = callBuffer->priority;

    node->dataType = callBuffer->dataType;
    node->streamIndex = callBuffer->streamIndex;
    if (callBuffer->len != 0) {
        if (memcpy_s(node->buffer, node->bufLen, callBuffer->buffer, callBuffer->len) != EOK) {
            LOGE(TAG, "memcpy_s failed");
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

void SemTimedWaitExcludeEintr(sem_t *sem, uint32_t waitTime)
{
    struct timespec startTime;
    struct timespec nowTime;
    struct timespec expire = {0};
    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    while (true) {
        ClockGetTime(CLOCK_MONOTONIC, &nowTime);
        uint32_t spendTime = GetTimeDiffMs(&nowTime, &startTime);
        uint32_t leftTime = 0;
        if (spendTime >= waitTime) {
            break;
        } else {
            leftTime = waitTime - spendTime;
        }
        expire.tv_sec = leftTime / NSTACKX_MILLI_TICKS;
        expire.tv_nsec = (leftTime % NSTACKX_MILLI_TICKS) * NSTACKX_MICRO_TICKS;
        if (SemTimedWait(sem, expire) == NSTACKX_EOK) {
            break;
        } else if (GetErrno() == ETIMEDOUT) {
            break;
        }
    }
}
