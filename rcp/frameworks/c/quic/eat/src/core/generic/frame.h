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

#ifndef EAT_FRAME_H
#define EAT_FRAME_H

#include <stdint.h>
#include <stdbool.h>

#include "utils.h"
#include "range.h"
#include "hlist.h"
#include "defines.h"
#include "cache.h"
#include "eat.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EAT_FrameType {
    EAT_FRAME_PADDING = 0x00ULL,
    EAT_FRAME_PING = 0x01ULL,
    EAT_FRAME_ACK = 0x02ULL,  // 0x02 -- 0x3
    EAT_FRAME_ACK_WITH_ECN = 0x03ULL,
    EAT_FRAME_RESET_STREAM = 0x04ULL,
    EAT_FRAME_STOP_SENDING = 0x05ULL,
    EAT_FRAME_CRYPTO = 0x06ULL,
    EAT_FRAME_NEW_TOKEN = 0x07ULL,
    EAT_FRAME_STREAM = 0x08ULL,  // 0x08 -- 0xf
    EAT_FRAME_STREAM_FIN = 0x09ULL,
    EAT_FRAME_STREAM_LEN = 0x0AULL,
    EAT_FRAME_STREAM_LEN_FIN = 0x0BULL,
    EAT_FRAME_STREAM_OFF = 0x0CULL,
    EAT_FRAME_STREAM_OFF_FIN = 0x0DULL,
    EAT_FRAME_STREAM_OFF_LEN = 0x0EULL,
    EAT_FRAME_STREAM_OFF_LEN_FIN = 0x0FULL,
    EAT_FRAME_MAX_DATA = 0x10ULL,
    EAT_FRAME_MAX_STREAM_DATA = 0x11ULL,
    EAT_FRAME_MAX_STREAMS = 0x12ULL,  // 0x12 -- 0x13
    EAT_FRAME_MAX_STREAMS_UNID = 0x13ULL,
    EAT_FRAME_DATA_BLOCKED = 0x14ULL,
    EAT_FRAME_STREAM_DATA_BLOCKED = 0x15ULL,
    EAT_FRAME_STREAMS_BLOCKED = 0x16ULL,  // 0x16 -- 0x17
    EAT_FRAME_STREAMS_BLOCKED_UNID = 0x17ULL,
    EAT_FRAME_NEW_CONNECTION_ID = 0x18ULL,
    EAT_FRAME_RETIRE_CONNECTION_ID = 0x19ULL,
    EAT_FRAME_PATH_CHALLENGE = 0x1AULL,
    EAT_FRAME_PATH_RESPONSE = 0x1BULL,
    EAT_FRAME_CONNECTION_CLOSE = 0x1CULL,  // 0x1c -- 0x1d
    EAT_FRAME_CONNECTION_CLOSE_BY_APP = 0x1DULL,
    EAT_FRAME_HANDSHAKE_DONE = 0x1EULL,
    EAT_FRAME_DATAGRAM = 0x30ULL,
    EAT_FRAME_DATAGRAM_WITH_LEN = 0x31ULL,
    /* 0x32 to 0xad are unused currently */
    EAT_FRAME_ACK_FREQUENCY = 0xAFULL,

    EAT_FRAME_MAX_NUMBER
} EAT_FrameType;

#define MIN_FRAME_SIZE 1U
#define MAX_DATA_FRAME_SIZE 2

#define STREAM_FRAME_LENGTH_FIELD_SIZE 2
// Mask that indicates that the frame type is STREAM frame
#define STREAM_FRAME_TYPE_MASK 0xfffffffffffffff8

typedef struct EAT_Frame {
    EAT_FrameType frameType;
    HlistNode node;
} EAT_Frame;

typedef struct EAT_CryptoFrame {
    EAT_Frame frame;
    EAT_EncryptionLevel level;
    uint64_t offset;
    uint64_t length;
    const uint8_t *cryptoData;
} EAT_CryptoFrame;

static inline EAT_CryptoFrame *EAT_CryptoFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_CryptoFrame, frame);
}

static inline uint16_t EAT_GetMinCryptoFrameSize(uint64_t offset, uint64_t dataLength)
{
    return MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(offset) + (uint16_t)EAT_VariableIntSize(dataLength);
}

typedef struct EAT_NewTokenFrame {
    EAT_Frame frame;

    uint64_t length;
    const uint8_t *token;
} EAT_NewTokenFrame;

static inline EAT_NewTokenFrame *EAT_NewTokenFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_NewTokenFrame, frame);
}

typedef struct EAT_NewConnectionIdFrame {
    EAT_Frame frame;

    uint64_t sequenceNumber;
    uint64_t retirePriorTo;
    uint8_t length;
    const uint8_t *connectionId;
    const uint8_t *statelessResetToken;
} EAT_NewConnectionIdFrame;

static inline EAT_NewConnectionIdFrame *EAT_NewConnectionIdFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_NewConnectionIdFrame, frame);
}

typedef struct EAT_RetireConnectionIdFrame {
    EAT_Frame frame;

    uint64_t sequenceNumber;
} EAT_RetireConnectionIdFrame;

static inline EAT_RetireConnectionIdFrame *EAT_RetireConnectionIdFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_RetireConnectionIdFrame, frame);
}

typedef struct EAT_PathChallengeFrame {
    EAT_Frame frame;

    const uint8_t *data;
} EAT_PathChallengeFrame;

static inline EAT_PathChallengeFrame *EAT_PathChallengeFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_PathChallengeFrame, frame);
}

typedef struct EAT_PathResponseFrame {
    EAT_Frame frame;

    const uint8_t *data;
} EAT_PathResponseFrame;

static inline EAT_PathResponseFrame *EAT_PathResponseFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_PathResponseFrame, frame);
}

typedef struct EAT_StreamFrame {
    EAT_Frame frame;

    uint64_t streamId;
    uint64_t offset;
    uint64_t length;
    bool fin;
    const uint8_t *streamData;
    // Used to adjust the LEN bit (0x02) bit of the stream frame type for send
    bool isLastFrame;
} EAT_StreamFrame;

static inline EAT_StreamFrame *EAT_StreamFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_StreamFrame, frame);
}

static inline uint16_t EAT_GetMinStreamFrameSize(uint64_t streamId, uint64_t offset, bool isLastFrame)
{
    uint16_t frameSize = MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(streamId);
    frameSize += (offset != 0) ? (uint16_t)EAT_VariableIntSize(offset) : 0;
    // For simplicity, always uses two bytes for length field
    frameSize += (!isLastFrame) ? STREAM_FRAME_LENGTH_FIELD_SIZE : 0;
    return frameSize;
}

typedef struct EAT_ResetStreamFrame {
    EAT_Frame frame;
    uint64_t streamId;
    uint64_t errorCode;  // Application error code
    uint64_t finalSize;  // Final Size
} EAT_ResetStreamFrame;

static inline EAT_ResetStreamFrame *EAT_ResetStreamFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_ResetStreamFrame, frame);
}

static inline uint16_t EAT_ResetStreamFrameSize(uint64_t streamId, uint64_t errorCode, uint64_t finalSize)
{
    uint16_t frameSize = MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(streamId) +
                         (uint16_t)EAT_VariableIntSize(errorCode) + (uint16_t)EAT_VariableIntSize(finalSize);
    return frameSize;
}

typedef struct EAT_MaxStreamDataFrame {
    EAT_Frame frame;
    uint64_t streamId;
    uint64_t maxData;
} EAT_MaxStreamDataFrame;

static inline EAT_MaxStreamDataFrame *EAT_MaxStreamDataFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_MaxStreamDataFrame, frame);
}

static inline uint16_t EAT_MaxStreamDataFrameSize(uint64_t streamId, uint64_t maxData)
{
    return MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(streamId) + (uint16_t)EAT_VariableIntSize(maxData);
}

typedef struct EAT_StreamDataBlockedFrame {
    EAT_Frame frame;
    uint64_t streamId;
    uint64_t maxData;
} EAT_StreamDataBlockedFrame;

static inline EAT_StreamDataBlockedFrame *EAT_StreamDataBlockedFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_StreamDataBlockedFrame, frame);
}

static inline uint16_t EAT_StreamDataBlockedFrameSize(uint64_t streamId, uint64_t maxData)
{
    return MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(streamId) + (uint16_t)EAT_VariableIntSize(maxData);
}

typedef struct EAT_StopSendingFrame {
    EAT_Frame frame;
    uint64_t streamId;
    uint64_t errorCode;  // Application error code
} EAT_StopSendingFrame;

static inline EAT_StopSendingFrame *EAT_StopSendingFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_StopSendingFrame, frame);
}

static inline uint16_t EAT_StopSendingFrameSize(uint64_t streamId, uint64_t errorCode)
{
    uint16_t frameSize =
        MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(streamId) + (uint16_t)EAT_VariableIntSize(errorCode);
    return frameSize;
}

typedef struct EAT_MaxStreamsFrame {
    EAT_Frame frame;
    uint64_t maxStreamCount;
} EAT_MaxStreamsFrame;

static inline EAT_MaxStreamsFrame *EAT_MaxStreamsFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_MaxStreamsFrame, frame);
}

static inline uint16_t EAT_MaxStreamsFrameSize(uint64_t maxStreamCount)
{
    return MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(maxStreamCount);
}

typedef struct EAT_StreamsBlockedFrame {
    EAT_Frame frame;
    uint64_t maxStreamCount;
} EAT_StreamsBlockedFrame;

static inline EAT_StreamsBlockedFrame *EAT_StreamsBlockedFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_StreamsBlockedFrame, frame);
}

static inline uint16_t EAT_StreamsBlockedFrameSize(uint64_t maxStreamCount)
{
    return MIN_FRAME_SIZE + (uint16_t)EAT_VariableIntSize(maxStreamCount);
}

typedef struct EAT_AckECN {
    uint64_t ect0Bytes;
    uint64_t ect1Bytes;
    uint64_t ceBytes;
} EAT_AckECN;

typedef struct EAT_AckRange {
    // the number of contiguous unacknowledged packets preceding the packet number one lower than
    // the smallest in the preceding ACK Range
    uint64_t gap;
    // the number of contiguous acknowledged packets preceding the largest packet number
    uint64_t length;
} EAT_AckRange;

typedef struct EAT_AckFrame {
    EAT_Frame frame;

    uint64_t largestAcked;
    uint64_t ackDelay;
    uint64_t ackRangeCount;
    // the number of contiguous packets before the largest acknowledged
    uint64_t firstAckRange;
    // additional ranges of packets in descending order, the first range is not included
    EAT_AckRange *ranges;
    EAT_AckECN ackECN;
} EAT_AckFrame;

static inline EAT_AckFrame *EAT_AckFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_AckFrame, frame);
}

typedef struct EAT_DatagramFrame {
    EAT_Frame frame;
    uint64_t payloadLen;
    uint8_t *payload;
} EAT_DatagramFrame;

static inline EAT_DatagramFrame *EAT_DatagramFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_DatagramFrame, frame);
}

static inline uint16_t EAT_DatagramFrameSize(uint16_t payloadLen)
{
    return MIN_FRAME_SIZE + payloadLen + EAT_VariableIntSize(payloadLen);
}

typedef struct EAT_ConnectionCloseFrame {
    EAT_Frame frame;

    uint64_t errorCode;
    uint64_t frameType;
    uint64_t reasonPhraseLength;
    const char *reasonPhrase;  // UTF-8 string.
} EAT_ConnectionCloseFrame;

static inline EAT_ConnectionCloseFrame *EAT_ConnectionCloseFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_ConnectionCloseFrame, frame);
}

static inline uint16_t EAT_ConnectionCloseFrameSize(
    EAT_FrameType frameType, uint64_t errorCode, uint16_t closeDetailLen, EAT_FrameType abnormalFrame)
{
    uint16_t length = (uint16_t)MIN_FRAME_SIZE + EAT_VariableIntSize(errorCode) + EAT_VariableIntSize(closeDetailLen) +
                      closeDetailLen;
    if (frameType == EAT_FRAME_CONNECTION_CLOSE) {
        length += EAT_VariableIntSize((uint64_t)abnormalFrame);
    }
    return length;
}

typedef struct EAT_MaxDataFrame {
    EAT_Frame frame;

    uint64_t maxDataSize;
} EAT_MaxDataFrame;

static inline EAT_MaxDataFrame *EAT_MaxDataFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_MaxDataFrame, frame);
}

static inline uint16_t EAT_MaxDataFrameSize(uint64_t maxDataSize)
{
    return (uint16_t)MIN_FRAME_SIZE + EAT_VariableIntSize(maxDataSize);
}

typedef struct EAT_DataBlockedFrame {
    EAT_Frame frame;
    uint64_t maxDataSize;
} EAT_DataBlockedFrame;

static inline EAT_DataBlockedFrame *EAT_DataBlockedFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_DataBlockedFrame, frame);
}

static inline uint16_t EAT_DataBlockedFrameSize(uint64_t maxDataSize)
{
    return (uint16_t)MIN_FRAME_SIZE + EAT_VariableIntSize(maxDataSize);
}

typedef struct EAT_PaddingFrame {
    EAT_Frame frame;
} EAT_PaddingFrame;

static inline EAT_PaddingFrame *EAT_PaddingFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_PaddingFrame, frame);
}

typedef struct EAT_PingFrame {
    EAT_Frame frame;
} EAT_PingFrame;

static inline EAT_PingFrame *EAT_PingFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_PingFrame, frame);
}

static inline uint16_t EAT_PingFrameSize(void)
{
    return (uint16_t)MIN_FRAME_SIZE;
}

typedef struct EAT_HandshakeDoneFrame {
    EAT_Frame frame;
} EAT_HandshakeDoneFrame;

static inline EAT_HandshakeDoneFrame *EAT_HandshakeDoneFrameCast(const EAT_Frame *f)
{
    return EAT_CONTAINER_OF(f, EAT_HandshakeDoneFrame, frame);
}

static inline uint16_t EAT_HandshakeDoneFrameSize(void)
{
    return (uint16_t)MIN_FRAME_SIZE;
}

static inline bool EAT_IsRetransmittableFrame(EAT_FrameType type)
{
    switch (type) {
        case EAT_FRAME_PADDING:
        case EAT_FRAME_ACK:
        case EAT_FRAME_ACK_WITH_ECN:
        case EAT_FRAME_PATH_CHALLENGE:
        case EAT_FRAME_PATH_RESPONSE:
        case EAT_FRAME_DATAGRAM:
        case EAT_FRAME_DATAGRAM_WITH_LEN:
            return false;
        default:
            return true;
    }
}

static inline bool EAT_IsAckElicitingFrame(EAT_FrameType type)
{
    switch (type) {
        case EAT_FRAME_PADDING:
        case EAT_FRAME_ACK:
        case EAT_FRAME_ACK_WITH_ECN:
            return false;
        default:
            return true;
    }
}

static inline bool EAT_IsRetransmitableControlFrame(EAT_FrameType type)
{
    switch (type) {
        case EAT_FRAME_NEW_TOKEN:
            // fallthrough
        case EAT_FRAME_MAX_DATA:
            // fallthrough
        case EAT_FRAME_MAX_STREAMS:
            // fallthrough
        case EAT_FRAME_MAX_STREAMS_UNID:
            // fallthrough
        case EAT_FRAME_DATA_BLOCKED:
            // fallthrough
        case EAT_FRAME_STREAMS_BLOCKED:
            // fallthrough
        case EAT_FRAME_STREAMS_BLOCKED_UNID:
            // fallthrough
        case EAT_FRAME_NEW_CONNECTION_ID:
            // fallthrough
        case EAT_FRAME_RETIRE_CONNECTION_ID:
            // fallthrough
        case EAT_FRAME_PATH_CHALLENGE:
            // fallthrough
        case EAT_FRAME_PATH_RESPONSE:
            // fallthrough
        case EAT_FRAME_CONNECTION_CLOSE:
            // fallthrough
        case EAT_FRAME_CONNECTION_CLOSE_BY_APP:
            // fallthrough
        case EAT_FRAME_HANDSHAKE_DONE:
            return true;
        default:
            return false;
    }
}

static inline bool EAT_IsStreamControlFrame(EAT_FrameType type)
{
    if ((type == EAT_FRAME_RESET_STREAM) || (type == EAT_FRAME_MAX_STREAM_DATA) ||
        (type == EAT_FRAME_STREAM_DATA_BLOCKED) || (type == EAT_FRAME_STOP_SENDING)) {
        return true;
    }

    return false;
}

static inline bool EAT_IsAckFrame(EAT_FrameType type)
{
    return type == EAT_FRAME_ACK || type == EAT_FRAME_ACK_WITH_ECN;
}

static inline bool EAT_IsStreamFrame(EAT_FrameType type)
{
    uint64_t frameType = (uint64_t)type;
    return ((frameType & STREAM_FRAME_TYPE_MASK) == 0x08);
}

void EAT_FrameInitialize(void);
bool EAT_FrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer);
bool EAT_FrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame);
const char *EAT_FrameDebugString(const EAT_Frame *frame);
EAT_Frame *EAT_FrameNew(EAT_FrameType frameType, EAT_Cache *frameCache);
void EAT_FrameDelete(EAT_Frame *frame, EAT_Cache *frameCache);
uint16_t EAT_FrameGetSize(const EAT_Frame *frame);
size_t EAT_FrameAllocSize(void);

#ifdef __cplusplus
}
#endif
#endif
