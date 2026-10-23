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

#include "packet_number_queue.h"

#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

#define DEFAULT_PACKET_NUMBER_MAX ((1ULL << 62) - 1) // ensure this value to be power of 2 minus 1

static inline bool WrapAroundLessThan(const PacketNumberQueue *q, uint64_t a, uint64_t b)
{
    uint64_t gap = (b + q->packetNumberMax + 1 - a) & q->packetNumberMax;
    return gap <= EAT_PACKET_NUMBER_QUEUE_MAX_SIZE;
}

void PacketNumberQueueInit(PacketNumberQueue *q, uint64_t capacity)
{
    if (q == NULL || capacity == 0) {
        EAT_LOG_ERR("parameter invalid, queue is NULL or capacity is 0");
        return;
    }

    uint64_t cap = EAT_Align64Pow2(capacity);
    if (cap > EAT_PACKET_NUMBER_QUEUE_MAX_SIZE) {
        cap = EAT_PACKET_NUMBER_QUEUE_MAX_SIZE;
        EAT_LOG_DTL("the input capacity %lu exceeds the max %lu, set capacity to %lu", capacity, cap, cap);
    }

    EAT_LOG_DTL("initializing packetNumberQueue with capacity %lu", cap);
    q->nodes = (PacketNumberQueueNode **)calloc(cap, sizeof(PacketNumberQueueNode *));
    if (q->nodes == NULL) {
        return;
    }
    q->capacity = cap;
    q->capacityMask = cap - 1;
    q->presentCount = 0;
    q->start = UINT64_MAX;
    q->end = UINT64_MAX;
    q->packetNumberMax = DEFAULT_PACKET_NUMBER_MAX;
}

void PacketNumberQueueUninit(PacketNumberQueue *q)
{
    if (q == NULL) {
        return;
    }

    EAT_LOG_DTL("packetNumberQueue was destroyed, capacity %lu, start %lu, end %lu", q->capacity, q->start, q->end);
    free(q->nodes);
    q->nodes = NULL;
    q->capacity = 0;
    q->capacityMask = 0;
    q->start = UINT64_MAX;
    q->end = UINT64_MAX;
    q->presentCount = 0;
}

void PacketNumberQueueSetPacketNumberMax(PacketNumberQueue *q, uint64_t packetNumberMax)
{
    if (q == NULL) {
        EAT_LOG_ERR("parameter invalid, queue is NULL");
        return;
    }
    if (packetNumberMax == 0 || packetNumberMax > DEFAULT_PACKET_NUMBER_MAX) {
        EAT_LOG_ERR("invalid packetNumberMax, should be (0, %llu]", DEFAULT_PACKET_NUMBER_MAX);
        return;
    }

    // ensure this value to be power of 2 minus 1
    q->packetNumberMax = EAT_Align64Pow2(packetNumberMax) - 1;
}

void PacketNumberQueueReset(PacketNumberQueue *q)
{
    if (q == NULL) {
        return;
    }

    EAT_LOG_DTL("packetNumberQueue was reset, capacity %lu, start %lu, end %lu", q->capacity, q->start, q->end);
    (void)memset_s(q->nodes, q->capacity * sizeof(PacketNumberQueueNode *), 0,
        q->capacity * sizeof(PacketNumberQueueNode *));
    q->start = UINT64_MAX;
    q->end = UINT64_MAX;
    q->presentCount = 0;
}

static bool PacketNumberQueueGrow(PacketNumberQueue *q, uint64_t desire)
{
    uint64_t newSize = q->capacity << 1;
    while (desire >= newSize) {
        newSize <<= 1;
    }
    if (newSize > EAT_PACKET_NUMBER_QUEUE_MAX_SIZE) {
        EAT_LOG_DTL("new size for queue reached the max %d, current capacity %lu",
            EAT_PACKET_NUMBER_QUEUE_MAX_SIZE, q->capacity);
        return false;
    }

    PacketNumberQueueNode **newNodes = (PacketNumberQueueNode **)calloc(newSize, sizeof(PacketNumberQueueNode *));
    if (newNodes == NULL) {
        EAT_LOG_ERR("failed to allocate memory for new nodes");
        return false;
    }

    PacketNumberQueueNode **nodes = q->nodes;
    for (uint64_t i = 0; i < q->capacity; i++) {
        if (nodes[i] == NULL) {
            continue;
        }

        uint64_t idx = nodes[i]->packetNumber & (newSize - 1);
        newNodes[idx] = nodes[i];
    }

    free(q->nodes);
    q->nodes = newNodes;
    q->capacity = newSize;
    q->capacityMask = newSize - 1;
    return true;
}

bool PacketNumberQueueCanInsert(PacketNumberQueue *q, const PacketNumberQueueNode *node)
{
    if (q->presentCount == 0) {
        return true;
    }

    uint64_t min = q->start;
    uint64_t gap = (node->packetNumber + q->packetNumberMax + 1 - min) & q->packetNumberMax;
    if (gap >= EAT_PACKET_NUMBER_QUEUE_MAX_SIZE) {
        EAT_LOG_DTL("offset %lu is out of range for packet number %lu, range max %d, start %lu, end %lu",
            gap, node->packetNumber, EAT_PACKET_NUMBER_QUEUE_MAX_SIZE, q->start, q->end);
        return false;
    }

    if (gap >= q->capacity) {
        if (!PacketNumberQueueGrow(q, gap)) {
            return false;
        }
    }

    uint64_t idx = node->packetNumber & q->capacityMask;
    if (q->nodes[idx] != NULL) {
        EAT_LOG_DTL("idx %lu already exists for packet number %lu, capacity %lu, start %lu, end %lu",
            idx, node->packetNumber, q->capacity, q->start, q->end);
        return false;
    }

    return true;
}

bool PacketNumberQueueInsert(PacketNumberQueue *q, PacketNumberQueueNode *node)
{
    if (!PacketNumberQueueCanInsert(q, node)) {
        return false;
    }

    if (q->presentCount == 0) {
        uint64_t start = node->packetNumber & q->capacityMask;
        q->start = node->packetNumber;
        q->end = q->start;
        q->nodes[start] = node;
        q->presentCount++;
        EAT_LOG_DTL("can insert node %lu at idx %lu, start %lu, end %lu", node->packetNumber, start, q->start, q->end);
        return true;
    }

    uint64_t idx = node->packetNumber & q->capacityMask;
    if (q->end < node->packetNumber ||
        (q->start > node->packetNumber && WrapAroundLessThan(q, q->end, node->packetNumber))) {
        q->end = node->packetNumber;
    }
    q->nodes[idx] = node;
    q->presentCount++;
    EAT_LOG_DTL("insert node %lu at idx %lu, start %lu, end %lu, present %lu",
        node->packetNumber, idx, q->start, q->end, q->presentCount);
    return true;
}

void PacketNumberQueueRemove(PacketNumberQueue *q, uint64_t packetNumber)
{
    if (q->presentCount == 0) {
        return;
    }

    uint64_t idx = packetNumber & q->capacityMask;
    if (q->nodes[idx] == NULL) {
        return;
    }

    EAT_LOG_DTL("removing packet number %lu at idx %lu, start %lu, end %lu, present %lu",
        packetNumber, idx, q->start, q->end, q->presentCount);
    q->nodes[idx] = NULL;
    --q->presentCount;

    if (q->presentCount == 0) {
        q->start = UINT64_MAX;
        q->end = UINT64_MAX;
        EAT_LOG_DTL("queue is empty after removing packet number %lu at idx %lu", packetNumber, idx);
        return;
    }

    if (q->start == packetNumber) {
        while (q->nodes[q->start & q->capacityMask] == NULL) {
            q->start = (q->start  + 1) & q->packetNumberMax;
        }
    }
    if (q->end == packetNumber) {
        while (q->nodes[q->end & q->capacityMask] == NULL) {
            q->end = (q->end - 1) & q->packetNumberMax;
        }
    }

    EAT_LOG_DTL("packet number %lu at idx %lu was removed, start %lu, end %lu, present %lu",
        packetNumber, idx, q->start, q->end, q->presentCount);
}
