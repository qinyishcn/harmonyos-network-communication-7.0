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

#ifndef EAT_STREAM_RECEIVE_BUFFER_H
#define EAT_STREAM_RECEIVE_BUFFER_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/uio.h>

#include "cache.h"
#include "range.h"
#include "eat.h"
#include "defines.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_STREAM_BUFFER_BLK_SIZE 8192U
#define EAT_STREAM_BUFFER_BLK_SIZE_SHIFT 13
#define EAT_STREAM_BUFFER_BLK_SIZE_MASK (EAT_STREAM_BUFFER_BLK_SIZE - 1)
#define EAT_MAX_STREAM_LENGTH ((UINT64_C(1) << 62) - 1)
#define EAT_STREAM_MAX_CLOSE_OFFSET (UINT64_C(1) << 62)

typedef struct EAT_StreamBufferBlock {
    uint8_t buffer[EAT_STREAM_BUFFER_BLK_SIZE];
} EAT_StreamBufferBlock;

typedef struct EAT_StreamReceiveBuffer {
    uint64_t streamId;
    uint64_t windowOffset;  // The receive window offered to peer.
    uint64_t maxCapacityBytes;  // The maximum total capacity of this buffer.

    uint64_t closeOffset;    // The offset, if any, we got a stream termination for.
    uint64_t highestOffset;  // The highest offset that is received so far.
    uint64_t writeOffset;    // The offset that next expectation write offset, also the first missing byte's offset.
    uint64_t readOffset;     // The offset of next read, also the number of bytes read out of buffer.
    bool isClosed;

    uint64_t blockStartOffset;  // indicate start byte offset of the first block which is readable
    uint64_t blockStartIndex;   // the index of array |blocks|, indicate the first block which is readable
    uint64_t blockCount;
    EAT_StreamBufferBlock **blocks;  // ring array, store the data block address
    EAT_Cache *blockCache;
    EAT_Range bytesReceived;
} EAT_StreamReceiveBuffer;

bool EAT_StreamReceiveBufferInit(EAT_StreamReceiveBuffer *recvBuffer, uint64_t initWindow, EAT_Cache *blockCache);
void EAT_StreamReceiveBufferFinalize(EAT_StreamReceiveBuffer *recvBuffer);

EAT_StreamErrorCode EAT_StreamReceiveBufferOnStreamFrame(
    EAT_StreamReceiveBuffer *recvBuffer, uint64_t offset, uint16_t length, const uint8_t *data, bool fin);

// Get the readable region of valid data in iovec format.
// Returns bytes read and the number of iovec entries in |iov| which were populated.
uint64_t EAT_StreamReceiveBufferGetReadableRegions(
    EAT_StreamReceiveBuffer *recvBuffer, EAT_IoVec *iov, uint32_t *iovLen, bool *fin, uint64_t bytesDesired);
void EAT_StreamReceiveBufferMarkRead(EAT_StreamReceiveBuffer *recvBuffer, uint64_t bytesRead);
uint64_t EAT_StreamReceiveBufferMaybeUpdateWindow(EAT_StreamReceiveBuffer *recvBuffer, uint64_t flowControlWindow);
void EAT_StreamReceiveBufferReleaseAllBlocks(EAT_StreamReceiveBuffer *recvBuffer);

static inline bool EAT_StreamReceiveBufferIsDataAvailable(const EAT_StreamReceiveBuffer *recvBuffer)
{
    // 1.still has readable bytes (writeOffset > readOffset), or
    // 2.all data read (readOffset == closeOffset) but fin not read (!isClosed).
    if ((recvBuffer->writeOffset > recvBuffer->readOffset) ||
        ((recvBuffer->readOffset == recvBuffer->closeOffset) && !recvBuffer->isClosed)) {
        return true;
    }
    return false;
}

static inline void EAT_StreamReceiveBufferUpdateWindowOffset(EAT_StreamReceiveBuffer *recvBuffer, uint64_t windowOffset)
{
    recvBuffer->windowOffset = windowOffset;
}

static inline uint64_t EAT_StreamReceiveBufferReadableBytes(EAT_StreamReceiveBuffer *recvBuffer)
{
    return recvBuffer->writeOffset - recvBuffer->readOffset;
}

static inline bool EAT_StreamReceiveBufferIsClosed(EAT_StreamReceiveBuffer *recvBuffer)
{
    return recvBuffer->isClosed;
}

#ifdef __cplusplus
}
#endif
#endif  // EAT_STREAM_RECEIVE_BUFFER_H