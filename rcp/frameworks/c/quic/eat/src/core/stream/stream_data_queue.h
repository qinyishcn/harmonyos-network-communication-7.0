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

#ifndef EAT_STREAM_DATA_QUEUE_H
#define EAT_STREAM_DATA_QUEUE_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#ifdef __cplusplus
using std::atomic_ullong;

extern "C" {
#endif

struct EAT_StreamSendBuffer;

typedef struct EAT_StreamDataNode {
    uint64_t startOffset;
    uint64_t length;
    uint8_t *buffer;
} EAT_StreamDataNode;

typedef struct EAT_StreamDataQueue {
    uint64_t capacity;
    uint64_t begin;
    uint64_t end;
    uint64_t cacheIndex;
    EAT_StreamDataNode **nodes;
} EAT_StreamDataQueue;

typedef void (*ReleaseStreamDataNodeFunc)(EAT_StreamDataNode *node, struct EAT_StreamSendBuffer *sendBuffer);

bool EAT_StreamDataQueueInit(EAT_StreamDataQueue *queue);
void EAT_StreamDataQueueUnInit(EAT_StreamDataQueue *queue);
bool EAT_StreamDataQueuePushBack(EAT_StreamDataQueue *queue, EAT_StreamDataNode *node);
void EAT_StreamDataQueuePopFront(EAT_StreamDataQueue *queue);
EAT_StreamDataNode *EAT_StreamDataQueueDataAt(EAT_StreamDataQueue *queue, uint64_t offset);
void EAT_StreamDataQueueReleaseTo(EAT_StreamDataQueue *queue, uint64_t offset, struct EAT_StreamSendBuffer *sendBuffer,
    ReleaseStreamDataNodeFunc releaseNodeFunc);

static inline uint64_t EAT_StreamDataQueueSize(EAT_StreamDataQueue *queue)
{
    // since stream offset is less than UIN64_MAX, so |end| and |begin| will not wind.
    return queue->end - queue->begin;
}

static inline EAT_StreamDataNode *EAT_StreamDataQueueFront(EAT_StreamDataQueue *queue)
{
    if (queue->begin == queue->end) {
        return NULL;
    }

    uint64_t beginIndex = queue->begin % queue->capacity;
    return queue->nodes[beginIndex];
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_STREAM_DATA_QUEUE_H
