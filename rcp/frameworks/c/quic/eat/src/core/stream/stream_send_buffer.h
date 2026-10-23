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

#ifndef EAT_STREAM_SEND_BUFFER_H
#define EAT_STREAM_SEND_BUFFER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
#include <atomic>
#else
#include <stdatomic.h>
#endif

#include "cache.h"
#include "range.h"
#include "stream_data_queue.h"

#ifdef __cplusplus
using std::atomic_ullong;

extern "C" {
#endif

typedef struct EAT_StreamSendBuffer {
    uint64_t streamId;

    EAT_Cache *streamDataCache;
    EAT_StreamDataQueue streamDataQueue;
    // Rages of ACKed offsets
    EAT_Range offsetsAcked;
    // Ranges of offsets that need to be retransmitted
    EAT_Range offsetsPendingRetransmit;

    // Offset for next sending data
    uint64_t nextSendOffset;
    // Number of stream bytes that have been consumed for send
    uint64_t streamBytesConsumed;
    // Smallest offset of unacknowledged data
    uint64_t unAckedOffset;

    // Number of bytes buffered (this variable may be accessed in API thread to determine whether return EAGAIN)
    atomic_ullong dataBuffered;
    // Maximum number of bytes can be buffered. When this number is reached, no new data can be buffered before some
    // data get ACKed and freed
    uint64_t dataBufferedThreshold;
} EAT_StreamSendBuffer;

bool EAT_StreamSendBufferInitialize(
    EAT_StreamSendBuffer *sendBuffer, uint64_t dataBufferedThreshold, EAT_Cache *streamDataCache);

void EAT_StreamSendBufferFinalize(EAT_StreamSendBuffer *sendBuffer);

// Saves send |offset|, |length| and |buffer| to |streamDataList| and |buffer| will be managed by EAT_StreamSendBuffer
// if this function return true
bool EAT_StreamSendBufferSaveStreamData(EAT_StreamSendBuffer *sendBuffer, uint8_t *buffer, uint64_t length);

// Gets the start and end offset of next stream data block to send
void EAT_StreamSendBufferGetNextSendDataInfo(
    EAT_StreamSendBuffer *sendBuffer, uint64_t *startOffset, uint64_t *endOffset);

bool EAT_StreamSendBufferCopyStreamData(
    EAT_StreamSendBuffer *sendBuffer, uint8_t *buffer, uint64_t offset, uint64_t totalCopyLength);

void EAT_StreamSendBufferOnStreamDataConsumed(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length);

void EAT_StreamSendBufferOnStreamFrameAcked(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length);

bool EAT_StreamSendBufferOnStreamFrameLost(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length);

bool EAT_StreamSendBufferHasPendingData(EAT_StreamSendBuffer *sendBuffer);

// Indicates whether there is stream dato to send for the first time
bool EAT_StreamSendBufferHasPendingNewData(const EAT_StreamSendBuffer *sendBuffer);

// Indicates whether there is stream dato to retransmit
bool EAT_StreamSendBufferHasPendingRetransmission(EAT_StreamSendBuffer *sendBuffer);

#ifdef __cplusplus
}
#endif

#endif  // EAT_STREAM_SEND_BUFFER_H
