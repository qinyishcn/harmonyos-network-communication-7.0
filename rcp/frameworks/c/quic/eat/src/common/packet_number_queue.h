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

#ifndef EAT_PACKET_NUMBER_QUEUE_H
#define EAT_PACKET_NUMBER_QUEUE_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_PACKET_NUMBER_QUEUE_INITIAL_SIZE 1024
#define EAT_PACKET_NUMBER_QUEUE_MAX_SIZE     0x80000 // must be power of 2

typedef struct PacketNumberQueueNode {
    uint64_t packetNumber;
} PacketNumberQueueNode;

typedef struct PacketNumberQueue {
    PacketNumberQueueNode **nodes;

    uint64_t capacity;        // must be power of 2
    uint64_t capacityMask;
    uint64_t presentCount;

    uint64_t start;           // start packet number
    uint64_t end;             // end packet number
    uint64_t packetNumberMax; // packet number limit
} PacketNumberQueue;

void PacketNumberQueueInit(PacketNumberQueue *q, uint64_t capacity);
void PacketNumberQueueUninit(PacketNumberQueue *q);
void PacketNumberQueueSetPacketNumberMax(PacketNumberQueue *q, uint64_t packetNumberMax);

bool PacketNumberQueueCanInsert(PacketNumberQueue *q, const PacketNumberQueueNode *node);
bool PacketNumberQueueInsert(PacketNumberQueue *q, PacketNumberQueueNode *node);
void PacketNumberQueueRemove(PacketNumberQueue *q, uint64_t packetNumber);
void PacketNumberQueueReset(PacketNumberQueue *q);

/* iterate every packet number in queue from start to end */
#define PACKET_NUMBER_QUEUE_FOR_EACH(ITERATOR_, QUEUE_)                                                \
    for (uint64_t ITERATOR_ = (QUEUE_)->start, end_ = ((QUEUE_)->end + 1) & (QUEUE_)->packetNumberMax; \
         (ITERATOR_) != UINT64_MAX && (ITERATOR_) != end_;                                             \
         (ITERATOR_) = ((ITERATOR_) + 1) & (QUEUE_)->packetNumberMax)

static inline bool PacketNumberQueueIsEmpty(const PacketNumberQueue *q)
{
    return q->presentCount == 0;
}

static inline uint64_t PacketNumberQueueGetSize(PacketNumberQueue *q)
{
    return q->presentCount;
}

static inline uint64_t PacketNumberQueueGetLeast(PacketNumberQueue *q)
{
    return q->start;
}

static inline uint64_t PacketNumberQueueGetLargest(PacketNumberQueue *q)
{
    return q->end;
}

static inline PacketNumberQueueNode *PacketNumberQueueFind(PacketNumberQueue *q, uint64_t packetNumber)
{
    if (q->presentCount == 0 || q->nodes == NULL) {
        return NULL;
    }

    PacketNumberQueueNode *node = q->nodes[packetNumber & q->capacityMask];
    return (node == NULL || node->packetNumber != packetNumber) ? NULL : node;
}

#ifdef __cplusplus
}
#endif

#endif
