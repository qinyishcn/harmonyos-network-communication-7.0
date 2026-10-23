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

#include "stream_data_queue.h"
#include "securec.h"

#define EAT_STREAM_DAT_QUEUE_GROWTH 16

bool EAT_StreamDataQueueInit(EAT_StreamDataQueue *queue)
{
    queue->nodes = (EAT_StreamDataNode **)calloc(EAT_STREAM_DAT_QUEUE_GROWTH, sizeof(EAT_StreamDataNode *));
    if (queue->nodes == NULL) {
        return false;
    }
    queue->capacity = EAT_STREAM_DAT_QUEUE_GROWTH;
    queue->begin = 0;
    queue->end = 0;
    queue->cacheIndex = 0;
    return true;
}

void EAT_StreamDataQueueUnInit(EAT_StreamDataQueue *queue)
{
    if (queue->nodes != NULL) {
        free(queue->nodes);
        queue->nodes = NULL;
    }
}

static bool EAT_StreamDataQueueGrow(EAT_StreamDataQueue *queue)
{
    if (queue->capacity > UINT64_MAX - EAT_STREAM_DAT_QUEUE_GROWTH) {
        return false;
    }
    uint64_t capacity = queue->capacity + EAT_STREAM_DAT_QUEUE_GROWTH;
    EAT_StreamDataNode **nodes = (EAT_StreamDataNode **)calloc(capacity, sizeof(EAT_StreamDataNode *));
    if (nodes == NULL) {
        return false;
    }

    uint64_t beginIndex = queue->begin % queue->capacity;
    uint64_t cnt = queue->capacity - beginIndex;
    errno_t err = memcpy_s(
        nodes, sizeof(EAT_StreamDataNode *) * capacity, &queue->nodes[beginIndex], sizeof(EAT_StreamDataNode *) * cnt);
    if (err != EOK) {
        free(nodes);
        return false;
    }
    if (beginIndex != 0) {
        err = memcpy_s(&nodes[cnt], sizeof(EAT_StreamDataNode *) * (capacity - cnt), queue->nodes,
            sizeof(EAT_StreamDataNode *) * (queue->capacity - cnt));
        if (err != EOK) {
            free(nodes);
            return false;
        }
    }

    queue->cacheIndex = queue->cacheIndex - queue->begin;
    queue->begin = 0;
    queue->end = queue->capacity;
    queue->capacity = capacity;
    free(queue->nodes);
    queue->nodes = nodes;
    return true;
}

bool EAT_StreamDataQueuePushBack(EAT_StreamDataQueue *queue, EAT_StreamDataNode *node)
{
    if ((EAT_StreamDataQueueSize(queue) == queue->capacity) && !EAT_StreamDataQueueGrow(queue)) {
        return false;
    }

    uint64_t endIndex = queue->end % queue->capacity;
    queue->nodes[endIndex] = node;
    ++queue->end;
    return true;
}

void EAT_StreamDataQueuePopFront(EAT_StreamDataQueue *queue)
{
    if (queue->begin == queue->end) {
        return;
    }

    uint64_t beginIndex = queue->begin % queue->capacity;
    queue->nodes[beginIndex] = NULL;
    if (queue->cacheIndex == queue->begin) {
        ++queue->cacheIndex;
    }
    ++queue->begin;
    return;
}

void EAT_StreamDataQueueReleaseTo(EAT_StreamDataQueue *queue, uint64_t offset, struct EAT_StreamSendBuffer *sendBuffer,
    ReleaseStreamDataNodeFunc releaseNodeFunc)
{
    uint64_t index = queue->begin % queue->capacity;
    while (queue->begin != queue->end) {
        EAT_StreamDataNode *node = queue->nodes[index];
        if ((node->startOffset + node->length) > offset) {
            break;
        }

        releaseNodeFunc(node, sendBuffer);
        queue->nodes[index] = NULL;
        ++index;
        if (index == queue->capacity) {
            index = 0;
        }

        if (queue->cacheIndex == queue->begin) {
            ++queue->cacheIndex;
        }
        ++queue->begin;
    }
}

static bool EAT_StreamDataContains(EAT_StreamDataNode *node, uint64_t offset)
{
    return (node->startOffset) <= offset && (offset < (node->startOffset + node->length));
}

EAT_StreamDataNode *EAT_StreamDataQueueDataAt(EAT_StreamDataQueue *queue, uint64_t offset)
{
    if (queue->begin == queue->end) {
        return NULL;
    }

    uint64_t cacheIndex = queue->cacheIndex % queue->capacity;
    // Does cache index point directly to what we want?
    if (EAT_StreamDataContains(queue->nodes[cacheIndex], offset)) {
        return queue->nodes[cacheIndex];
    }

    // Does off-by-one is what we want?
    uint64_t nextIndex = queue->cacheIndex + 1;
    if (nextIndex < queue->end) {
        nextIndex = nextIndex % queue->capacity;
        if (EAT_StreamDataContains(queue->nodes[nextIndex], offset)) {
            ++queue->cacheIndex;
            return queue->nodes[nextIndex];
        }
    }

    // Determine if we should binary-search above or below the cached interval.
    uint64_t left;
    uint64_t right;
    if (offset < queue->nodes[cacheIndex]->startOffset) {
        left = queue->begin;
        right = queue->cacheIndex;
    } else {
        left = queue->cacheIndex + 1;
        right = queue->end;
    }

    EAT_StreamDataNode *node = NULL;
    while (left < right) {
        uint64_t middle = left + ((right - left) / 2);
        uint64_t middleIndex = middle % queue->capacity;
        if (EAT_StreamDataContains(queue->nodes[middleIndex], offset)) {
            queue->cacheIndex = middle;
            node = queue->nodes[middleIndex];
            break;
        }

        if (offset < queue->nodes[middleIndex]->startOffset) {
            right = middle;
        } else {
            left = middle + 1;
        }
    }
    return node;
}
