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

#include "lock_free_queue.h"

#include <stdlib.h>

#include "platform_posix.h"
#include "platform_mutex.h"

static size_t EAT_LockFreeQueueCalMemSize(uint32_t capacity)
{
    size_t size = sizeof(void *) * capacity;
    if ((size == 0) || (size / sizeof(void *) != capacity)) {
        return 0;
    }

    size += sizeof(EAT_LockFreeQueue);
    if (size < sizeof(EAT_LockFreeQueue)) {
        return 0;
    }
    return size;
}

EAT_LockFreeQueue *EAT_LockFreeQueueCreate(uint32_t capacity)
{
    uint32_t capacityToPow2 = EAT_Align32Pow2(capacity);
    size_t size = EAT_LockFreeQueueCalMemSize(capacityToPow2);
    if (size == 0) {
        return NULL;
    }

    EAT_LockFreeQueue *queue = (EAT_LockFreeQueue *)calloc(1, size);
    if (queue == NULL) {
        return NULL;
    }

    queue->capacity = capacityToPow2;
    queue->capacityMask = capacityToPow2 - 1;
    queue->write.begin = 0;
    queue->write.end = 0;
    queue->read.begin = 0;
    queue->read.end = 0;
    return queue;
}

void EAT_LockFreeQueueDestroy(EAT_LockFreeQueue *queue)
{
    if (queue != NULL) {
        free(queue);
    }
}

uint32_t EAT_LockFreeQueueEnqueue(EAT_LockFreeQueue *queue, void *items[], uint32_t itemCnt)
{
    if ((queue == NULL) || (items == NULL) || (itemCnt == 0)) {
        return 0;
    }

    uint32_t write;
    uint32_t newWrite;
    uint32_t ret;
    do {
        write = queue->write.end;
        uint32_t read = queue->read.begin;

        // The subtraction is done between two unsigned 32bits value (the result is always modulo 32 bits even if we
        // have write > read). So 'freeEntries' is always between 0 and queue's capacity.
        uint32_t freeEntries = queue->capacity + read - write;
        if (freeEntries == 0) {  // check that we have enough room in queue
            return 0;
        }
        ret = (freeEntries > itemCnt) ? itemCnt : freeEntries;
        newWrite = write + ret;
    } while (unlikely(!EAT_CasU32(&queue->write.end, write, newWrite)));

    for (uint32_t i = 0, j = write; i < ret; i++, ++j) {
        queue->data[j & queue->capacityMask] = items[i];
    }

    memory_barrier();

    while (unlikely(!EAT_CasU32(&queue->write.begin, write, newWrite))) {
        (void)EAT_SCHED_YIELD();
    }

    return ret;
}

uint32_t EAT_LockFreeQueueDequeue(EAT_LockFreeQueue *queue, void *items[], uint32_t itemCnt)
{
    if ((queue == NULL) || (items == NULL) || (itemCnt == 0)) {
        return 0;
    }

    uint32_t ret;
    uint32_t read;
    uint32_t newRead;
    do {
        read = queue->read.end;
        uint32_t write = queue->write.begin;
        // The subtraction is done between two unsigned 32bits value (the result is always modulo 32 bits even if we
        // have read > write). So 'entries' is always between 0 and size(queue) - 1.
        uint32_t entries = write - read;
        if (entries == 0) {  // the actual entries for dequeue
            return 0;
        }
        ret = (entries > itemCnt) ? itemCnt : entries;
        newRead = read + ret;
    } while (unlikely(!EAT_CasU32(&queue->read.end, read, newRead)));

    for (uint32_t i = 0, j = read; i < ret; i++, ++j) {
        items[i] = queue->data[j & queue->capacityMask];
    }

    memory_barrier();

    while (unlikely(!EAT_CasU32(&queue->read.begin, read, newRead))) {
        (void)EAT_SCHED_YIELD();
    }

    return ret;
}
