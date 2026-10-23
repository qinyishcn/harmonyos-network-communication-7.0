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

#ifndef EAT_LOCK_FREE_QUEUE_H
#define EAT_LOCK_FREE_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t capacity;
    uint32_t capacityMask;

    struct {
        volatile uint32_t begin;
        volatile uint32_t end;
    } write;  // [begin, end) is writing

    struct {
        volatile uint32_t begin;
        volatile uint32_t end;
    } read;  // [begin, end) is reading

    void *data[0];  // Should be last element of the structure. don't reorder or change
} EAT_LockFreeQueue;

// capacity will be aligned to pow of 2
EAT_LockFreeQueue *EAT_LockFreeQueueCreate(uint32_t capacity);
void EAT_LockFreeQueueDestroy(EAT_LockFreeQueue *queue);
uint32_t EAT_LockFreeQueueEnqueue(EAT_LockFreeQueue *queue, void *items[], uint32_t itemCnt);
uint32_t EAT_LockFreeQueueDequeue(EAT_LockFreeQueue *queue, void *items[], uint32_t itemCnt);

static inline bool EAT_LockFreeQueueEmpty(const EAT_LockFreeQueue *queue)
{
    // inner module, no need to check the parameters, caller ensures that they are correct.
    return (queue->write.begin == queue->read.end);
}

static inline uint32_t EAT_LockFreeQueueFrees(EAT_LockFreeQueue *queue)
{
    // inner module, no need to check the parameters, caller ensures that they are correct.
    return queue->capacity + queue->read.begin - queue->write.end;
}

static inline uint32_t EAT_LockFreeQueueSize(EAT_LockFreeQueue *queue)
{
    // inner module, no need to check the parameters, caller ensures that they are correct.
    return queue->write.begin - queue->read.end;
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_LOCK_FREE_QUEUE_H
