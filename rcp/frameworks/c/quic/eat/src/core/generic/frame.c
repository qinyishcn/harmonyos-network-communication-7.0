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

#include "frame.h"
#include <stdbool.h>
#include "log.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_FRAME
#define EAT_FRAME_STRING_LENGTH 1024UL
_Thread_local char g_frameString[EAT_FRAME_STRING_LENGTH];

#define EAT_STREAM_FRAME_FIN_BIT 0x01
#define EAT_STREAM_FRAME_LEN_BIT 0x02
#define EAT_STREAM_FRAME_OFF_BIT 0x04

#define EAT_MAX_CONNECTION_ID_LENGTH 20

typedef struct {
    EAT_FrameType frameType;

    bool (*encode)(const EAT_Frame *frame, EAT_PacketBuffer *buffer);
    bool (*decode)(EAT_PacketBuffer *buffer, EAT_Frame *frame);
    const char *(*string)(const EAT_Frame *frame);
} EAT_FrameClass;

/* crypto frame functions */
static bool EAT_CryptoFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_CryptoFrame *cryptoFrame = EAT_CryptoFrameCast(frame);
    if (EAT_EncodeVariableInt(cryptoFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("cryptoFrame frame frameType:%d", (int)cryptoFrame->frame.frameType);
        return false;
    }
    if (EAT_EncodeVariableInt(cryptoFrame->offset, buffer) == 0) {
        EAT_LOG_ERR("cryptoFrame offset:%lu", cryptoFrame->offset);
        return false;
    }
    if (EAT_EncodeVariableInt(cryptoFrame->length, buffer) == 0) {
        EAT_LOG_ERR("cryptoFrame length:%lu", cryptoFrame->length);
        return false;
    }

    if (EAT_PacketBufferLeft(buffer) < cryptoFrame->length) {
        EAT_LOG_ERR("cryptoFrame cryptoData %lu > buffer left %hu", cryptoFrame->length, EAT_PacketBufferLeft(buffer));
        return false;
    }
    // crypto data was already written by |EAT_SenderConsumeCryptoData|
    buffer->offset += (uint16_t)cryptoFrame->length;
    return true;
}

static bool EAT_CryptoFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_CryptoFrame *cryptoFrame = EAT_CryptoFrameCast(frame);

    if (EAT_DecodeVariableInt(&(cryptoFrame->offset), buffer) == 0) {
        EAT_LOG_ERR("get cryptoFrame offset error");
        return false;
    }
    if (EAT_DecodeVariableInt(&(cryptoFrame->length), buffer) == 0) {
        EAT_LOG_ERR("get cryptoFrame length error");
        return false;
    }
    // 加密帧的长度不会超过剩余报文的长度
    if (cryptoFrame->length > EAT_PacketBufferLeft(buffer)) {
        EAT_LOG_ERR(
            "error length for crypto data, frame len:%lu, left:%u", cryptoFrame->length, EAT_PacketBufferLeft(buffer));
        return false;
    }
    cryptoFrame->cryptoData = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)cryptoFrame->length;
    return true;
}

static const char *EAT_CryptoFrameDebugString(const EAT_Frame *frame)
{
    EAT_CryptoFrame *cryptoFrame = EAT_CryptoFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{crypto frame, offset:%lu, length:%lu}",
        cryptoFrame->offset, cryptoFrame->length);
    if (ret < 0) {
        return "EAT_CryptoFrameDebugString error";
    }
    return g_frameString;
}

/* NEW_TOKEN frame functions */
static bool EAT_NewTokenFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    return true;
}

static bool EAT_NewTokenFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_NewTokenFrame *newTokenFrame = EAT_NewTokenFrameCast(frame);
    if (EAT_DecodeVariableInt(&newTokenFrame->length, buffer) == 0) {
        EAT_LOG_ERR("Failed to decode NEW_TOKEN frame length");
        return false;
    }
    if (newTokenFrame->length == 0 || newTokenFrame->length > EAT_PacketBufferLeft(buffer)) {
        EAT_LOG_ERR("NEW_TOKEN frame length is invalid, frame len: %lu, left: %u", newTokenFrame->length,
            EAT_PacketBufferLeft(buffer));
        return false;
    }
    newTokenFrame->token = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)newTokenFrame->length;
    return true;
}

static const char *EAT_NewTokenFrameDebugString(const EAT_Frame *frame)
{
    EAT_NewTokenFrame *newTokenFrame = EAT_NewTokenFrameCast(frame);
    int ret =
        sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{NEW_TOKEN frame, length: %lu}", newTokenFrame->length);
    if (ret < 0) {
        return "EAT_NewTokenDebugString error";
    }
    return g_frameString;
}

/* NEW_CONNECTION_ID frame functions */
static bool EAT_NewConnectionIdFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    return true;
}

static bool EAT_NewConnectionIdFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_NewConnectionIdFrame *newConnectionIdFrame = EAT_NewConnectionIdFrameCast(frame);
    if (EAT_DecodeVariableInt(&newConnectionIdFrame->sequenceNumber, buffer) == 0) {
        EAT_LOG_ERR("Failed to decode NEW_CONNECTION_ID frame sequence number");
        return false;
    }

    if (EAT_DecodeVariableInt(&newConnectionIdFrame->retirePriorTo, buffer) == 0) {
        EAT_LOG_ERR("Failed to decode NEW_CONNECTION_ID frame retirePriorTo");
        return false;
    }

    if (newConnectionIdFrame->retirePriorTo > newConnectionIdFrame->sequenceNumber) {
        EAT_LOG_ERR("NEW_CONNECTION_ID frame retirePriorTo is invalid, retirePriorTo: %lu, sequenceNumber: %lu",
            newConnectionIdFrame->retirePriorTo, newConnectionIdFrame->sequenceNumber);
        return false;
    }

    if (!EAT_PacketBufferPopU8(buffer, &newConnectionIdFrame->length)) {
        EAT_LOG_ERR("Failed to decode NEW_CONNECTION_ID frame length");
        return false;
    }

    if (newConnectionIdFrame->length == 0 || newConnectionIdFrame->length > EAT_MAX_CONNECTION_ID_LENGTH ||
        newConnectionIdFrame->length > EAT_PacketBufferLeft(buffer)) {
        EAT_LOG_ERR("NEW_CONNECTION_ID frame length is invalid, frame len: %hhu, left: %u",
            newConnectionIdFrame->length, EAT_PacketBufferLeft(buffer));
        return false;
    }

    newConnectionIdFrame->connectionId = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)newConnectionIdFrame->length;

    if (EAT_PacketBufferLeft(buffer) < EAT_STATELESS_RESET_TOKEN_LEN) {
        EAT_LOG_ERR("NEW_CONNECTION_ID frame statelessResetToken is invalid");
        return false;
    }

    newConnectionIdFrame->statelessResetToken = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)EAT_STATELESS_RESET_TOKEN_LEN;
    return true;
}

static const char *EAT_NewConnectionIdFrameDebugString(const EAT_Frame *frame)
{
    EAT_NewConnectionIdFrame *newConnectionIdFrame = EAT_NewConnectionIdFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH,
        "{NEW_CONNECTION_ID frame, sequenceNumber: %lu, retirePriorTo: %lu, length: %hhu}",
        newConnectionIdFrame->sequenceNumber, newConnectionIdFrame->retirePriorTo, newConnectionIdFrame->length);
    if (ret < 0) {
        return "EAT_NewConnectionIdFrameDebugString error";
    }
    return g_frameString;
}

/* RETIRE_CONNECTION_ID frame functions */
static bool EAT_RetireConnectionIdFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    return true;
}

static bool EAT_RetireConnectionIdFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_RetireConnectionIdFrame *retireConnectionIdFrame = EAT_RetireConnectionIdFrameCast(frame);
    if (EAT_DecodeVariableInt(&retireConnectionIdFrame->sequenceNumber, buffer) == 0) {
        EAT_LOG_ERR("Failed to decode RETIRE_CONNECTION_ID frame sequence number");
        return false;
    }

    return true;
}

static const char *EAT_RetireConnectionIdFrameDebugString(const EAT_Frame *frame)
{
    EAT_RetireConnectionIdFrame *retireConnectionIdFrame = EAT_RetireConnectionIdFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{RETIRE_CONNECTION_ID frame, sequenceNumber: %lu}",
        retireConnectionIdFrame->sequenceNumber);
    if (ret < 0) {
        return "EAT_RetireConnectionIdFrameDebugString error";
    }
    return g_frameString;
}

/* PATH_CHALLENGE frame functions */
static bool EAT_PathChallengeFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    return true;
}

static bool EAT_PathChallengeFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_PathChallengeFrame *pathChallengeFrame = EAT_PathChallengeFrameCast(frame);
    if (EAT_PacketBufferLeft(buffer) < EAT_PATH_CHALLENGE_DATA_SIZE) {
        EAT_LOG_ERR("PATH_CHALLENGE frame is invalid");
        return false;
    }

    pathChallengeFrame->data = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)EAT_PATH_CHALLENGE_DATA_SIZE;

    return true;
}

static const char *EAT_PathChallengeFrameDebugString(const EAT_Frame *frame)
{
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{PATH_CHALLENGE frame}");
    if (ret < 0) {
        return "EAT_PathChallengeFrameDebugString error";
    }
    return g_frameString;
}

/* PATH_RESPONSE frame functions */
static bool EAT_PathResponseFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    return true;
}

static bool EAT_PathResponseFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_PathResponseFrame *pathResponseFrame = EAT_PathResponseFrameCast(frame);
    if (EAT_PacketBufferLeft(buffer) < EAT_PATH_CHALLENGE_DATA_SIZE) {
        EAT_LOG_ERR("PATH_RESPONSE frame is invalid");
        return false;
    }

    pathResponseFrame->data = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)EAT_PATH_CHALLENGE_DATA_SIZE;

    return true;
}

static const char *EAT_PathResponseFrameDebugString(const EAT_Frame *frame)
{
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{PATH_RESPONSE frame}");
    if (ret < 0) {
        return "EAT_PathResponseFrameDebugString error";
    }
    return g_frameString;
}

/* stream frame functions */
static bool EAT_StreamFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);

    uint8_t typeByte = (uint8_t)EAT_FRAME_STREAM;
    typeByte |= (streamFrame->fin) ? EAT_STREAM_FRAME_FIN_BIT : 0;
    typeByte |= (!streamFrame->isLastFrame) ? EAT_STREAM_FRAME_LEN_BIT : 0;
    typeByte |= (streamFrame->offset != 0) ? EAT_STREAM_FRAME_OFF_BIT : 0;
    streamFrame->frame.frameType = (EAT_FrameType)typeByte;

    if (EAT_EncodeVariableInt(typeByte, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode stream frame type, type: %hhu", typeByte);
        return false;
    }
    if (EAT_EncodeVariableInt(streamFrame->streamId, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode stream ID, stream ID: %lu", streamFrame->streamId);
        return false;
    }
    if (streamFrame->offset != 0) {
        if (EAT_EncodeVariableInt(streamFrame->offset, buffer) == 0) {
            EAT_LOG_ERR("Failed to encode stream offset, offset: %lu", streamFrame->offset);
            return false;
        }
    }
    if (!streamFrame->isLastFrame) {
        if (streamFrame->length >= VAR_INT_2_BYTES_UPPER_LIMIT) {
            EAT_LOG_ERR("Stream frame's length surpass fixed two bytes limit, length: %lu", streamFrame->length);
            return false;
        }

        if (!EAT_PacketBufferPutU16(buffer, (uint16_t)streamFrame->length | HEAD_2_BYTES)) {
            EAT_LOG_ERR("Failed to encode stream length with fixed two bytes, length: %lu", streamFrame->length);
            return false;
        }
    }

    if (EAT_PacketBufferLeft(buffer) < streamFrame->length) {
        EAT_LOG_ERR("stream data length %lu > buffer left %hu", streamFrame->length, EAT_PacketBufferLeft(buffer));
        return false;
    }
    // Payload of stream frame is already written in EAT_StreamSendBufferCopyStreamData()
    buffer->offset += (uint16_t)streamFrame->length;

    return true;
}

static bool EAT_StreamFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);

    uint64_t streamId;
    if (EAT_DecodeVariableInt(&streamId, buffer) == 0) {
        EAT_LOG_DTL("get StreamFrame streamId error");
        return false;
    }
    streamFrame->streamId = (uint32_t)streamId;

    uint8_t typeByte = (uint8_t)frame->frameType;
    if ((typeByte & EAT_STREAM_FRAME_OFF_BIT) == EAT_STREAM_FRAME_OFF_BIT) {
        if (EAT_DecodeVariableInt(&streamFrame->offset, buffer) == 0) {
            EAT_LOG_DTL("get StreamFrame offset error");
            return false;
        }
    } else {
        streamFrame->offset = 0;
    }

    if ((typeByte & EAT_STREAM_FRAME_LEN_BIT) == EAT_STREAM_FRAME_LEN_BIT) {
        if (EAT_DecodeVariableInt(&streamFrame->length, buffer) == 0 ||
            streamFrame->length > EAT_PacketBufferLeft(buffer)) {
            EAT_LOG_DTL("get StreamFrame length error");
            return false;
        }
    } else {
        streamFrame->length = EAT_PacketBufferLeft(buffer);
    }

    if ((typeByte & EAT_STREAM_FRAME_FIN_BIT) == EAT_STREAM_FRAME_FIN_BIT) {
        streamFrame->fin = true;
    } else {
        streamFrame->fin = false;
    }

    streamFrame->streamData = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)streamFrame->length;
    return true;
}

static const char *EAT_StreamFrameDebugString(const EAT_Frame *frame)
{
    EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH,
        "{stream frame, stream ID:%u, offset:%lu, length:%lu, fin:%d}", streamFrame->streamId, streamFrame->offset,
        streamFrame->length, (int)streamFrame->fin);
    if (ret < 0) {
        return "EAT_StreamFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_MaxStreamDataFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_MaxStreamDataFrame *maxStreamDataFrame = EAT_MaxStreamDataFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)maxStreamDataFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode max stream data frame type %d", (int)maxStreamDataFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(maxStreamDataFrame->streamId, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode MaxStreamDataFrame stream ID: %lu", maxStreamDataFrame->streamId);
        return false;
    }

    if (EAT_EncodeVariableInt(maxStreamDataFrame->maxData, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode MaxStreamDataFrame maxData: %lu", maxStreamDataFrame->maxData);
        return false;
    }

    return true;
}

static bool EAT_MaxStreamDataFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_MaxStreamDataFrame *maxStreamDataFrame = EAT_MaxStreamDataFrameCast(frame);
    uint64_t streamId;
    if (EAT_DecodeVariableInt(&streamId, buffer) == 0) {
        EAT_LOG_DTL("get MaxStreamDataFrame streamId error");
        return false;
    }
    maxStreamDataFrame->streamId = (uint32_t)streamId;

    if (EAT_DecodeVariableInt(&maxStreamDataFrame->maxData, buffer) == 0) {
        EAT_LOG_DTL("get MaxStreamDataFrame maxData error");
        return false;
    }
    return true;
}

static const char *EAT_MaxStreamDataFrameDebugString(const EAT_Frame *frame)
{
    EAT_MaxStreamDataFrame *maxStreamDataFrame = EAT_MaxStreamDataFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{max stream data frame, stream ID: %lu, maxData: %lu}",
        maxStreamDataFrame->streamId, maxStreamDataFrame->maxData);
    if (ret < 0) {
        return "EAT_MaxStreamDataFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_StreamDataBlockedFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_StreamDataBlockedFrame *streamDataBlockedFrame = EAT_StreamDataBlockedFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)streamDataBlockedFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode max stream data frame type %d", (int)streamDataBlockedFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(streamDataBlockedFrame->streamId, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode StreamDataBlockedFrame stream ID: %lu", streamDataBlockedFrame->streamId);
        return false;
    }

    if (EAT_EncodeVariableInt(streamDataBlockedFrame->maxData, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode StreamDataBlockedFrame maxData: %lu", streamDataBlockedFrame->maxData);
        return false;
    }

    return true;
}

static bool EAT_StreamDataBlockedFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_StreamDataBlockedFrame *streamDataBlockedFrame = EAT_StreamDataBlockedFrameCast(frame);
    uint64_t streamId;
    if (EAT_DecodeVariableInt(&streamId, buffer) == 0) {
        EAT_LOG_DTL("get StreamDataBlockedFrame streamId error");
        return false;
    }
    streamDataBlockedFrame->streamId = streamId;

    if (EAT_DecodeVariableInt(&streamDataBlockedFrame->maxData, buffer) == 0) {
        EAT_LOG_DTL("get StreamDataBlockedFrame maxData error");
        return false;
    }
    return true;
}

static const char *EAT_StreamDataBlockedFrameDebugString(const EAT_Frame *frame)
{
    EAT_StreamDataBlockedFrame *streamDataBlockedFrame = EAT_StreamDataBlockedFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{stream data blocked frame, stream:%u, maxData:%lu}",
        streamDataBlockedFrame->streamId, streamDataBlockedFrame->maxData);
    if (ret < 0) {
        return "EAT_StreamDataBlockedFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_ResetStreamFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_ResetStreamFrame *restStreamFrame = EAT_ResetStreamFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)restStreamFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode reset stream frame type %d", (int)restStreamFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(restStreamFrame->streamId, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode ResetStreamFrame stream ID: %lu", restStreamFrame->streamId);
        return false;
    }

    if (EAT_EncodeVariableInt(restStreamFrame->errorCode, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode ResetStreamFrame errorCode: %lu", restStreamFrame->errorCode);
        return false;
    }

    if (EAT_EncodeVariableInt(restStreamFrame->finalSize, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode ResetStreamFrame finalSize: %lu", restStreamFrame->finalSize);
        return false;
    }
    return true;
}

static bool EAT_ResetStreamFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_ResetStreamFrame *restStreamFrame = EAT_ResetStreamFrameCast(frame);
    uint64_t streamId;
    if (EAT_DecodeVariableInt(&streamId, buffer) == 0) {
        EAT_LOG_DTL("get ResetStreamFrame streamId error");
        return false;
    }
    restStreamFrame->streamId = (uint32_t)streamId;

    if (EAT_DecodeVariableInt(&restStreamFrame->errorCode, buffer) == 0) {
        EAT_LOG_DTL("get ResetStreamFrame errorCode error");
        return false;
    }

    if (EAT_DecodeVariableInt(&restStreamFrame->finalSize, buffer) == 0) {
        EAT_LOG_DTL("get ResetStreamFrame finalSize error");
        return false;
    }
    return true;
}

static const char *EAT_ResetStreamFrameDebugString(const EAT_Frame *frame)
{
    EAT_ResetStreamFrame *restStreamFrame = EAT_ResetStreamFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH,
        "{reset stream frame, stream ID: %lu, errorCode:%lu, finalSize:%lu}", restStreamFrame->streamId,
        restStreamFrame->errorCode, restStreamFrame->finalSize);
    if (ret < 0) {
        return "EAT_ResetStreamFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_StopSendingFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_StopSendingFrame *stopSendingFrame = EAT_StopSendingFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)stopSendingFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode stop sending frame type %d", (int)stopSendingFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(stopSendingFrame->streamId, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode stop sending frame stream ID: %lu", stopSendingFrame->streamId);
        return false;
    }

    if (EAT_EncodeVariableInt(stopSendingFrame->errorCode, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode stop sending frame errorCode: %lu", stopSendingFrame->errorCode);
        return false;
    }

    return true;
}

static bool EAT_StopSendingFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_StopSendingFrame *stopSendingFrame = EAT_StopSendingFrameCast(frame);
    uint64_t streamId;
    if (EAT_DecodeVariableInt(&streamId, buffer) == 0) {
        EAT_LOG_DTL("get stop sending frame streamId error");
        return false;
    }
    stopSendingFrame->streamId = (uint32_t)streamId;

    if (EAT_DecodeVariableInt(&stopSendingFrame->errorCode, buffer) == 0) {
        EAT_LOG_DTL("get stop sending frame errorCode error");
        return false;
    }

    return true;
}

static const char *EAT_StopSendingFrameDebugString(const EAT_Frame *frame)
{
    EAT_StopSendingFrame *stopSendingFrame = EAT_StopSendingFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{stop sending frame, stream ID: %lu, errorCode:%lu}",
        stopSendingFrame->streamId, stopSendingFrame->errorCode);
    if (ret < 0) {
        return "EAT_StopSendingFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_MaxStreamsFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_MaxStreamsFrame *maxStreamsFrame = EAT_MaxStreamsFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)frame->frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode max streams frame type %d", (int)frame->frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(maxStreamsFrame->maxStreamCount, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode MaxStreamsFrame maxStreamCount: %lu", maxStreamsFrame->maxStreamCount);
        return false;
    }

    return true;
}

static bool EAT_MaxStreamsFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_MaxStreamsFrame *maxStreamsFrame = EAT_MaxStreamsFrameCast(frame);
    if (EAT_DecodeVariableInt(&maxStreamsFrame->maxStreamCount, buffer) == 0) {
        EAT_LOG_DTL("get MaxStreamsFrame maxStreamCount error");
        return false;
    }
    return true;
}

static const char *EAT_MaxStreamsFrameDebugString(const EAT_Frame *frame)
{
    EAT_MaxStreamsFrame *maxStreamsFrame = EAT_MaxStreamsFrameCast(frame);
    int ret =
        sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{max streams frame, bidirectional:%d maxStreamCount:%lu}",
            (maxStreamsFrame->frame.frameType == EAT_FRAME_MAX_STREAMS) ? 1 : 0, maxStreamsFrame->maxStreamCount);
    if (ret < 0) {
        return "EAT_MaxStreamFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_StreamsBlockedFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_StreamsBlockedFrame *streamsBlockedFrame = EAT_StreamsBlockedFrameCast(frame);
    if (EAT_EncodeVariableInt((uint64_t)frame->frameType, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode streams blocked frame type %d", (int)frame->frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(streamsBlockedFrame->maxStreamCount, buffer) == 0) {
        EAT_LOG_ERR("Failed to encode StreamsBlockedFrame maxStreamCount: %lu", streamsBlockedFrame->maxStreamCount);
        return false;
    }

    return true;
}

static bool EAT_StreamsBlockedFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_StreamsBlockedFrame *streamsBlockedFrame = EAT_StreamsBlockedFrameCast(frame);
    if (EAT_DecodeVariableInt(&streamsBlockedFrame->maxStreamCount, buffer) == 0) {
        EAT_LOG_DTL("get maxStreamCount error");
        return false;
    }
    return true;
}

static const char *EAT_StreamsBlockedFrameDebugString(const EAT_Frame *frame)
{
    EAT_StreamsBlockedFrame *streamsBlockedFrame = EAT_StreamsBlockedFrameCast(frame);
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH,
        "{streams blocked frame, bidirectional:%d maxStreamCount:%lu}",
        (streamsBlockedFrame->frame.frameType == EAT_FRAME_STREAMS_BLOCKED) ? 1 : 0,
        streamsBlockedFrame->maxStreamCount);
    if (ret < 0) {
        return "EAT_StreamsBlockedFrameDebugString error";
    }
    return g_frameString;
}

/* datagram frame functions */
static bool EAT_DatagramFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_DatagramFrame *datagramFrame = EAT_DatagramFrameCast(frame);
    if (datagramFrame->payload == NULL) {
        EAT_LOG_ERR("datagramFrame payload in null");
        return false;
    }

    if (EAT_EncodeVariableInt(datagramFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("datagramFrame frame frameType:%d", (int)(datagramFrame->frame.frameType));
        return false;
    }
    if (datagramFrame->frame.frameType == EAT_FRAME_DATAGRAM_WITH_LEN) {
        if (EAT_EncodeVariableInt(datagramFrame->payloadLen, buffer) == 0) {
            EAT_LOG_ERR("datagramFrame payloadLen:%lu", datagramFrame->payloadLen);
            return false;
        }
    }
    return EAT_PacketBufferPut(buffer, datagramFrame->payload, (uint16_t)datagramFrame->payloadLen);
}

static bool EAT_DatagramFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_DatagramFrame *datagramFrame = EAT_DatagramFrameCast(frame);
    if (datagramFrame->frame.frameType == EAT_FRAME_DATAGRAM_WITH_LEN) {
        if (EAT_DecodeVariableInt(&(datagramFrame->payloadLen), buffer) == 0) {
            EAT_LOG_ERR("get datagramFrame payloadLen error");
            return false;
        }
        // 报文帧的长度不会超过剩余报文的长度
        if (datagramFrame->payloadLen > EAT_PacketBufferLeft(buffer)) {
            EAT_LOG_ERR("error length for datagram data");
            return false;
        }
    } else {
        datagramFrame->payloadLen = EAT_PacketBufferLeft(buffer);
    }

    datagramFrame->payload = EAT_PacketBufferTail(buffer);
    buffer->offset += (uint16_t)datagramFrame->payloadLen;
    return true;
}

static const char *EAT_DatagramFrameDebugString(const EAT_Frame *frame)
{
    EAT_DatagramFrame *datagramFrame = EAT_DatagramFrameCast(frame);
    int ret = sprintf_s(
        g_frameString, EAT_FRAME_STRING_LENGTH, "{datagram frame, payloadLen:%lu}", datagramFrame->payloadLen);
    if (ret < 0) {
        return "EAT_DatagramFrameDebugString error";
    }
    return g_frameString;
}

/* connection close frame functions */
static bool EAT_ConnCloseFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_ConnectionCloseFrame *ccFrame = EAT_ConnectionCloseFrameCast(frame);

    if (EAT_EncodeVariableInt(ccFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("ConnCloseFrame frame frameType:%d", (int)(ccFrame->frame.frameType));
        return false;
    }

    if (EAT_EncodeVariableInt(ccFrame->errorCode, buffer) == 0) {
        EAT_LOG_ERR("ConnCloseFrame frame errorCode:%lu", (ccFrame->errorCode));
        return false;
    }
    if (ccFrame->frame.frameType == EAT_FRAME_CONNECTION_CLOSE) {
        if (EAT_EncodeVariableInt((uint64_t)ccFrame->frameType, buffer) == 0) {
            EAT_LOG_ERR("ConnCloseFrame frameType:%d", (int)(ccFrame->frameType));
            return false;
        }
    }

    if (EAT_EncodeVariableInt(ccFrame->reasonPhraseLength, buffer) == 0) {
        EAT_LOG_ERR("ConnCloseFrame reasonPhraseLength:%lu", ccFrame->reasonPhraseLength);
        return false;
    }

    if (ccFrame->reasonPhraseLength > 0) {
        return EAT_PacketBufferPut(buffer, (uint8_t *)ccFrame->reasonPhrase, (uint16_t)ccFrame->reasonPhraseLength);
    }
    return true;
}

static bool EAT_ConnCloseFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_ConnectionCloseFrame *ccFrame = EAT_ConnectionCloseFrameCast(frame);

    if (EAT_DecodeVariableInt(&ccFrame->errorCode, buffer) == 0) {
        EAT_LOG_ERR("ConnCloseFrame errorCode error");
        return false;
    }

    if (ccFrame->frame.frameType == EAT_FRAME_CONNECTION_CLOSE) {
        if (EAT_DecodeVariableInt(&ccFrame->frameType, buffer) == 0) {
            EAT_LOG_ERR("ConnCloseFrame frameType error");
            return false;
        }
    }

    if (EAT_DecodeVariableInt(&ccFrame->reasonPhraseLength, buffer) == 0) {
        EAT_LOG_ERR("ConnCloseFrame reasonPhraseLength error");
        return false;
    }
    if (ccFrame->reasonPhraseLength > EAT_PacketBufferLeft(buffer)) {
        EAT_LOG_ERR("ConnCloseFrame not enough space for reason phrase error");
        return false;
    }
    if (ccFrame->reasonPhraseLength != 0) {
        ccFrame->reasonPhrase = (char *)EAT_PacketBufferTail(buffer);
    } else {
        ccFrame->reasonPhrase = NULL;
    }
    buffer->offset += (uint16_t)ccFrame->reasonPhraseLength;
    return true;
}

static const char *EAT_ConnCloseFrameDebugString(const EAT_Frame *frame)
{
    EAT_ConnectionCloseFrame *ccFrame = EAT_ConnectionCloseFrameCast(frame);
    uint16_t offset = 0;
    int ret =
        sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{conn close frame, error code:%lu, ", ccFrame->errorCode);
    if (ret < 0) {
        return "EAT_ConnCloseFrameDebugString errorCode error";
    }
    offset += (uint16_t)ret;
    if (ccFrame->frame.frameType == EAT_FRAME_CONNECTION_CLOSE) {
        if (offset > EAT_FRAME_STRING_LENGTH) {
            return "EAT_ConnCloseFrameDebugString not enough space";
        }
        ret = sprintf_s(
            g_frameString + offset, EAT_FRAME_STRING_LENGTH - offset, "frameType:%d, ", (int)ccFrame->frameType);
        if (ret < 0) {
            return "EAT_ConnCloseFrameDebugString frameType error";
        }
        offset += (uint16_t)ret;
    }
    if (offset > EAT_FRAME_STRING_LENGTH) {
        return "EAT_ConnCloseFrameDebugString not enough space";
    }
    ret = sprintf_s(g_frameString + offset, EAT_FRAME_STRING_LENGTH - offset,
        "reason phrase length:%lu, reason:", ccFrame->reasonPhraseLength);
    if (ret < 0) {
        return "EAT_ConnCloseFrameDebugString reasonPhraseLength error";
    }
    offset += (uint16_t)ret;
    if ((offset + ccFrame->reasonPhraseLength + 1) > EAT_FRAME_STRING_LENGTH) {
        return "EAT_ConnCloseFrameDebugString not enough space";
    }

    if (ccFrame->reasonPhrase) {
        ret = strncpy_s(g_frameString + offset, EAT_FRAME_STRING_LENGTH - offset, ccFrame->reasonPhrase,
            ccFrame->reasonPhraseLength);
        if (ret != EOK) {
            return "EAT_DataBlockedFrameDebugString reasonPhrase error";
        }
        g_frameString[offset + ccFrame->reasonPhraseLength] = '\0';
    }
    return g_frameString;
}

static bool EAT_AckBlockEncode(uint64_t count, EAT_AckRange *ranges, EAT_PacketBuffer *buffer)
{
    for (uint64_t i = 0; i < count; i++) {
        if (EAT_EncodeVariableInt(ranges[i].gap, buffer) == 0) {
            return false;
        }
        if (EAT_EncodeVariableInt(ranges[i].length, buffer) == 0) {
            return false;
        }
    }
    return true;
}

static bool EAT_AckECNEncode(EAT_AckECN ecn, EAT_PacketBuffer *buffer)
{
    if (EAT_EncodeVariableInt(ecn.ect0Bytes, buffer) == 0) {
        return false;
    }
    if (EAT_EncodeVariableInt(ecn.ect1Bytes, buffer) == 0) {
        return false;
    }
    if (EAT_EncodeVariableInt(ecn.ceBytes, buffer) == 0) {
        return false;
    }
    return true;
}

static bool EAT_AckBlockDecode(EAT_AckFrame *f, EAT_PacketBuffer *buffer)
{
    if (f->ackRangeCount >= EAT_MAX_NUMBER_ACK_RANGES) {
        EAT_LOG_ERR("number of additional ack range %lu is bigger than limit %llu", f->ackRangeCount,
            EAT_MAX_NUMBER_ACK_RANGES);
        return false;
    }

    f->ranges = (EAT_AckRange *)malloc(sizeof(EAT_AckRange) * f->ackRangeCount);
    if (f->ranges == NULL) {
        EAT_LOG_ERR("failed to allocate memory for ack additional ranges");
        return false;
    }

    uint64_t previousStart = f->largestAcked - f->firstAckRange;
    for (uint64_t i = 0; i < f->ackRangeCount; i++) {
        if (EAT_DecodeVariableInt(&f->ranges[i].gap, buffer) == 0) {
            EAT_LOG_ERR("failed to decode gap for ack additional range %lu", i);
            free(f->ranges);
            f->ranges = NULL;
            return false;
        }

        if (EAT_DecodeVariableInt(&f->ranges[i].length, buffer) == 0) {
            EAT_LOG_ERR("failed to decode length for ack additional range %lu", i);
            free(f->ranges);
            f->ranges = NULL;
            return false;
        }

        if (f->ranges[i].length + 1 + f->ranges[i].gap + 1 > previousStart) {
            EAT_LOG_ERR("invalid additional range %lu, gap %lu, length %lu, previousStart %lu", i, f->ranges[i].gap,
                f->ranges[i].length, previousStart);
            free(f->ranges);
            f->ranges = NULL;
            return false;
        }
        previousStart -= (f->ranges[i].length + 1 + f->ranges[i].gap + 1);
    }
    return true;
}

static bool EAT_AckECNDecode(EAT_AckECN *ecn, EAT_PacketBuffer *buffer)
{
    if (EAT_DecodeVariableInt(&ecn->ect0Bytes, buffer) == 0) {
        return false;
    }
    if (EAT_DecodeVariableInt(&ecn->ect1Bytes, buffer) == 0) {
        return false;
    }
    if (EAT_DecodeVariableInt(&ecn->ceBytes, buffer) == 0) {
        return false;
    }
    return true;
}

/* ack frame functions */
static bool EAT_AckFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_AckFrame *ackFrame = EAT_AckFrameCast(frame);

    if (EAT_EncodeVariableInt((uint64_t)ackFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("AckFrame frameType:%d", (int)(ackFrame->frame.frameType));
        return false;
    }

    if (EAT_EncodeVariableInt(ackFrame->largestAcked, buffer) == 0) {
        EAT_LOG_ERR("AckFrame largestAcked:%lu", ackFrame->largestAcked);
        return false;
    }
    if (EAT_EncodeVariableInt(ackFrame->ackDelay, buffer) == 0) {
        EAT_LOG_ERR("AckFrame ackDelay:%ld", ackFrame->ackDelay);
        return false;
    }
    if (EAT_EncodeVariableInt(ackFrame->ackRangeCount, buffer) == 0) {
        EAT_LOG_ERR("AckFrame ackRangeCount:%lu", ackFrame->ackRangeCount);
        return false;
    }
    if (EAT_EncodeVariableInt(ackFrame->firstAckRange, buffer) == 0) {
        EAT_LOG_ERR("AckFrame firstAckRange:%lu", ackFrame->firstAckRange);
        return false;
    }
    if (!EAT_AckBlockEncode(ackFrame->ackRangeCount, ackFrame->ranges, buffer)) {
        EAT_LOG_ERR("error in AckFrame AckBlock");
        return false;
    }

    if (ackFrame->frame.frameType == EAT_FRAME_ACK_WITH_ECN) {
        if (!EAT_AckECNEncode(ackFrame->ackECN, buffer)) {
            EAT_LOG_ERR("error in AckFrame AckECNE");
            return false;
        }
    }
    return true;
}

static bool EAT_AckFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_AckFrame *ackFrame = EAT_AckFrameCast(frame);
    ackFrame->ranges = NULL;

    if (EAT_DecodeVariableInt(&ackFrame->largestAcked, buffer) == 0) {
        EAT_LOG_ERR("get AckFrame largestAcked error");
        return false;
    }
    if (EAT_DecodeVariableInt(&ackFrame->ackDelay, buffer) == 0) {  // scaled ackDelay, will be unscale in upper layer.
        EAT_LOG_ERR("get AckFrame ackDelay error");
        return false;
    }
    if (EAT_DecodeVariableInt(&ackFrame->ackRangeCount, buffer) == 0) {
        EAT_LOG_ERR("get AckFrame ackRangeCount error");
        return false;
    }
    if (EAT_DecodeVariableInt(&ackFrame->firstAckRange, buffer) == 0) {
        EAT_LOG_ERR("get AckFrame firstAckRange error");
        return false;
    }
    if (ackFrame->firstAckRange > ackFrame->largestAcked) {
        EAT_LOG_ERR("first range is invalid, firstAckRange %lu, largestAcked %lu", ackFrame->firstAckRange,
            ackFrame->largestAcked);
        return false;
    }

    if (ackFrame->ackRangeCount > 0) {
        if (!EAT_AckBlockDecode(ackFrame, buffer)) {
            EAT_LOG_ERR("get AckFrame AckBlock error");
            return false;
        }
    }

    if (ackFrame->frame.frameType == EAT_FRAME_ACK_WITH_ECN) {
        if (!EAT_AckECNDecode(&ackFrame->ackECN, buffer)) {
            if (ackFrame->ranges) {
                free(ackFrame->ranges);
                ackFrame->ranges = NULL;
            }
            EAT_LOG_ERR("get AckFrame ackECN error");
            return false;
        }
    }

    return true;
}

static const char *EAT_AckFrameDebugString(const EAT_Frame *frame)
{
    EAT_AckFrame *f = EAT_AckFrameCast(frame);
    uint16_t offset = 0;
    int ret = sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH,
        "{ack frame, largestAcked:%lu, firstAckRange:%lu, ackDelay:%lu, ackRangeCount:%lu}\n", f->largestAcked,
        f->firstAckRange, f->ackDelay, f->ackRangeCount);
    if (ret < 0) {
        return "EAT_AckFrameDebugString error";
    }
    offset += (uint16_t)ret;
    for (uint64_t i = 0; i < f->ackRangeCount; i++) {
        if (offset > EAT_FRAME_STRING_LENGTH) {
            return "EAT_AckFrameDebugString not enough space";
        }
        ret = sprintf_s(g_frameString + offset, EAT_FRAME_STRING_LENGTH - offset, " i:%lu {gap:%lu, length:%lu}\n", i,
            f->ranges[i].gap, f->ranges[i].length);
        if (ret < 0) {
            return "EAT_AckFrameDebugString error";
        }
        offset += (uint16_t)ret;
    }
    if (f->frame.frameType == EAT_FRAME_ACK_WITH_ECN) {
        if (offset > EAT_FRAME_STRING_LENGTH) {
            return "EAT_AckFrameDebugString not enough space";
        }
        ret = sprintf_s(g_frameString + offset, EAT_FRAME_STRING_LENGTH - offset,
            " ect0Bytes:%lu, ect1Bytes:%lu, ceBytes:%lu\n", f->ackECN.ect0Bytes, f->ackECN.ect1Bytes,
            f->ackECN.ceBytes);
        if (ret < 0) {
            return "EAT_AckFrameDebugString error";
        }
    }
    return g_frameString;
}

static uint16_t EAT_AckFrameGetSize(const EAT_Frame *frame)
{
    EAT_AckFrame *f = EAT_AckFrameCast(frame);
    uint16_t ret = (uint16_t)EAT_VariableIntSize((uint64_t)f->frame.frameType) + EAT_VariableIntSize(f->largestAcked) +
                   EAT_VariableIntSize(f->ackDelay) + EAT_VariableIntSize(f->ackRangeCount) +
                   EAT_VariableIntSize(f->firstAckRange);
    for (uint64_t i = 0; i < f->ackRangeCount; i++) {
        ret = ret + EAT_VariableIntSize(f->ranges[i].gap) + EAT_VariableIntSize(f->ranges[i].length);
    }
    if (f->frame.frameType == EAT_FRAME_ACK_WITH_ECN) {
        ret = ret + EAT_VariableIntSize(f->ackECN.ect0Bytes) + EAT_VariableIntSize(f->ackECN.ect1Bytes) +
              EAT_VariableIntSize(f->ackECN.ceBytes);
    }

    return ret;
}

/* max data frame functions */
static bool EAT_MaxDataFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_MaxDataFrame *mFrame = EAT_MaxDataFrameCast(frame);

    if (EAT_EncodeVariableInt((uint64_t)mFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_ERR("MaxDataFrame frame frameType :%d", (int)mFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(mFrame->maxDataSize, buffer) == 0) {
        EAT_LOG_ERR("MaxDataFrame maxDataSize :%lu", mFrame->maxDataSize);
        return false;
    }
    return true;
}

static bool EAT_MaxDataFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_MaxDataFrame *mFrame = EAT_MaxDataFrameCast(frame);
    if (EAT_DecodeVariableInt(&mFrame->maxDataSize, buffer) == 0) {
        EAT_LOG_ERR("get MaxDataFrame maxDataSize error");
        return false;
    }

    return true;
}

static const char *EAT_MaxDataFrameDebugString(const EAT_Frame *frame)
{
    EAT_MaxDataFrame *mFrame = EAT_MaxDataFrameCast(frame);
    int ret =
        sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{maxdata frame, maxDataSize:%lu}", mFrame->maxDataSize);
    if (ret < 0) {
        return "EAT_MaxDataFrameDebugString error";
    }
    return g_frameString;
}

/* data blocked frame functions */
static bool EAT_DataBlockedFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    EAT_DataBlockedFrame *dbFrame = EAT_DataBlockedFrameCast(frame);

    if (EAT_EncodeVariableInt((uint64_t)dbFrame->frame.frameType, buffer) == 0) {
        EAT_LOG_DTL("DataBlockedFrame frameType: %d", (int)dbFrame->frame.frameType);
        return false;
    }

    if (EAT_EncodeVariableInt(dbFrame->maxDataSize, buffer) == 0) {
        EAT_LOG_DTL("DataBlockedFrame maxDataSize: %lu", dbFrame->maxDataSize);
        return false;
    }
    return true;
}

static bool EAT_DataBlockedFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    EAT_DataBlockedFrame *dbFrame = EAT_DataBlockedFrameCast(frame);

    if (EAT_DecodeVariableInt(&dbFrame->maxDataSize, buffer) == 0) {
        EAT_LOG_DTL("get maxDataSize error");
        return false;
    }

    return true;
}

static const char *EAT_DataBlockedFrameDebugString(const EAT_Frame *frame)
{
    EAT_DataBlockedFrame *dbFrame = EAT_DataBlockedFrameCast(frame);
    int ret =
        sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{datablock frame, maxDataSize:%lu}", dbFrame->maxDataSize);
    if (ret < 0) {
        return "EAT_DataBlockedFrameDebugString error";
    }
    return g_frameString;
}

static bool EAT_EmptyFrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    uint16_t offset = buffer->offset;
    buffer->base[offset] = (uint8_t)(frame->frameType);
    offset += 1;
    buffer->offset = offset;
    return true;
}

static bool EAT_EmptyFrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    if (frame->frameType == EAT_FRAME_PADDING) {
        // padding frame is the last frame of packet
        buffer->offset = buffer->length;
    }
    return true;
}

static const char *EAT_EmptyFrameDebugString(const EAT_Frame *frame)
{
    if (frame->frameType == EAT_FRAME_PADDING) {
        return NULL;
    }
    if (sprintf_s(g_frameString, EAT_FRAME_STRING_LENGTH, "{frame type:%d}", (int)frame->frameType) < 0) {
        return "EAT_EmptyFrameDebugString error";
    }
    return g_frameString;
}

/* all supported functions for frame */
static const EAT_FrameClass EAT_SUPPORTED_FRAME_CLASSES[] = {
    {EAT_FRAME_PADDING, EAT_EmptyFrameEncode, EAT_EmptyFrameDecode, EAT_EmptyFrameDebugString},
    {EAT_FRAME_PING, EAT_EmptyFrameEncode, EAT_EmptyFrameDecode, EAT_EmptyFrameDebugString},
    {EAT_FRAME_ACK, EAT_AckFrameEncode, EAT_AckFrameDecode, EAT_AckFrameDebugString},
    {EAT_FRAME_ACK_WITH_ECN, EAT_AckFrameEncode, EAT_AckFrameDecode, EAT_AckFrameDebugString},
    {EAT_FRAME_RESET_STREAM, EAT_ResetStreamFrameEncode, EAT_ResetStreamFrameDecode, EAT_ResetStreamFrameDebugString},
    {EAT_FRAME_STOP_SENDING, EAT_StopSendingFrameEncode, EAT_StopSendingFrameDecode, EAT_StopSendingFrameDebugString},
    {EAT_FRAME_CRYPTO, EAT_CryptoFrameEncode, EAT_CryptoFrameDecode, EAT_CryptoFrameDebugString},
    {EAT_FRAME_NEW_TOKEN, EAT_NewTokenFrameEncode, EAT_NewTokenFrameDecode, EAT_NewTokenFrameDebugString},
    {EAT_FRAME_STREAM, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_FIN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_LEN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_LEN_FIN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_OFF, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_OFF_FIN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_OFF_LEN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_STREAM_OFF_LEN_FIN, EAT_StreamFrameEncode, EAT_StreamFrameDecode, EAT_StreamFrameDebugString},
    {EAT_FRAME_MAX_DATA, EAT_MaxDataFrameEncode, EAT_MaxDataFrameDecode, EAT_MaxDataFrameDebugString},
    {EAT_FRAME_MAX_STREAM_DATA, EAT_MaxStreamDataFrameEncode, EAT_MaxStreamDataFrameDecode,
        EAT_MaxStreamDataFrameDebugString},
    {EAT_FRAME_MAX_STREAMS, EAT_MaxStreamsFrameEncode, EAT_MaxStreamsFrameDecode, EAT_MaxStreamsFrameDebugString},
    {EAT_FRAME_MAX_STREAMS_UNID, EAT_MaxStreamsFrameEncode, EAT_MaxStreamsFrameDecode, EAT_MaxStreamsFrameDebugString},
    {EAT_FRAME_DATA_BLOCKED, EAT_DataBlockedFrameEncode, EAT_DataBlockedFrameDecode, EAT_DataBlockedFrameDebugString},
    {EAT_FRAME_STREAM_DATA_BLOCKED, EAT_StreamDataBlockedFrameEncode, EAT_StreamDataBlockedFrameDecode,
        EAT_StreamDataBlockedFrameDebugString},
    {EAT_FRAME_STREAMS_BLOCKED, EAT_StreamsBlockedFrameEncode, EAT_StreamsBlockedFrameDecode,
        EAT_StreamsBlockedFrameDebugString},
    {EAT_FRAME_STREAMS_BLOCKED_UNID, EAT_StreamsBlockedFrameEncode, EAT_StreamsBlockedFrameDecode,
        EAT_StreamsBlockedFrameDebugString},
    {EAT_FRAME_NEW_CONNECTION_ID, EAT_NewConnectionIdFrameEncode, EAT_NewConnectionIdFrameDecode,
        EAT_NewConnectionIdFrameDebugString},
    {EAT_FRAME_RETIRE_CONNECTION_ID, EAT_RetireConnectionIdFrameEncode, EAT_RetireConnectionIdFrameDecode,
        EAT_RetireConnectionIdFrameDebugString},
    {EAT_FRAME_PATH_CHALLENGE, EAT_PathChallengeFrameEncode, EAT_PathChallengeFrameDecode,
        EAT_PathChallengeFrameDebugString},
    {EAT_FRAME_PATH_RESPONSE, EAT_PathResponseFrameEncode, EAT_PathResponseFrameDecode,
        EAT_PathResponseFrameDebugString},
    {EAT_FRAME_CONNECTION_CLOSE, EAT_ConnCloseFrameEncode, EAT_ConnCloseFrameDecode, EAT_ConnCloseFrameDebugString},
    {EAT_FRAME_CONNECTION_CLOSE_BY_APP, EAT_ConnCloseFrameEncode, EAT_ConnCloseFrameDecode,
        EAT_ConnCloseFrameDebugString},
    {EAT_FRAME_HANDSHAKE_DONE, EAT_EmptyFrameEncode, EAT_EmptyFrameDecode, EAT_EmptyFrameDebugString},
    {EAT_FRAME_DATAGRAM, EAT_DatagramFrameEncode, EAT_DatagramFrameDecode, EAT_DatagramFrameDebugString},
    {EAT_FRAME_DATAGRAM_WITH_LEN, EAT_DatagramFrameEncode, EAT_DatagramFrameDecode, EAT_DatagramFrameDebugString},
};

/* this table is used for lookup frame function as fast as possible */
static const EAT_FrameClass *g_frameLookupTable[EAT_FRAME_MAX_NUMBER];

/* frame common functions */
void EAT_FrameInitialize(void)
{
    if (g_frameLookupTable[0] != NULL) {
        return;
    }

    uint64_t size = sizeof(EAT_SUPPORTED_FRAME_CLASSES) / sizeof(EAT_FrameClass);
    for (uint64_t i = 0; i < size; i++) {
        EAT_FrameType t = EAT_SUPPORTED_FRAME_CLASSES[i].frameType;
        if (t >= EAT_FRAME_MAX_NUMBER) {
            continue;
        }
        g_frameLookupTable[t] = &EAT_SUPPORTED_FRAME_CLASSES[i];
    }
}

bool EAT_FrameEncode(const EAT_Frame *frame, EAT_PacketBuffer *buffer)
{
    if (frame == NULL || buffer == NULL || buffer->base == NULL || buffer->length < buffer->offset) {
        return false;
    }

    if (frame->frameType >= EAT_FRAME_MAX_NUMBER) {
        return false;
    }

    const EAT_FrameClass *class = g_frameLookupTable[frame->frameType];
    if (class == NULL || class->encode == NULL) {
        return false;
    }

    return class->encode(frame, buffer);
}

bool EAT_FrameDecode(EAT_PacketBuffer *buffer, EAT_Frame *frame)
{
    if (frame == NULL || buffer == NULL || buffer->base == NULL || buffer->length < buffer->offset) {
        return false;
    }

    // 在EAT_NewFrame中已经填充frameType
    EAT_FrameType frameType = frame->frameType;
    if (frameType >= EAT_FRAME_MAX_NUMBER) {
        return false;
    }

    const EAT_FrameClass *class = g_frameLookupTable[frameType];
    if (class == NULL || class->decode == NULL) {
        return false;
    }

    return class->decode(buffer, frame);
}

const char *EAT_FrameDebugString(const EAT_Frame *frame)
{
    static char *emptyString = "";
    if (frame == NULL) {
        return emptyString;
    }

    // 在EAT_NewFrame中已经填充frameType
    EAT_FrameType frameType = frame->frameType;
    if (frameType >= EAT_FRAME_MAX_NUMBER) {
        return emptyString;
    }

    const EAT_FrameClass *class = g_frameLookupTable[frameType];
    if (class == NULL || class->string == NULL) {
        return emptyString;
    }

    return class->string(frame);
}

EAT_Frame *EAT_FrameNew(EAT_FrameType frameType, EAT_Cache *frameCache)
{
    if (frameType >= EAT_FRAME_MAX_NUMBER) {
        return NULL;
    }

    EAT_Frame *frame;
    if (frameCache != NULL) {
        frame = EAT_CacheAlloc(frameCache);
    } else {
        frame = malloc(EAT_FrameAllocSize());
    }
    if (frame == NULL) {
        EAT_LOG_ERR("failed to allocate memory for frame type %d", (int)frameType);
        return NULL;
    }

    frame->frameType = frameType;
    HLIST_INIT_NODE(&frame->node);
    return frame;
}

void EAT_FrameDelete(EAT_Frame *frame, EAT_Cache *frameCache)
{
    if (frame == NULL) {
        return;
    }

    if (EAT_IsAckFrame(frame->frameType)) {
        EAT_AckFrame *ackFrame = EAT_AckFrameCast(frame);
        if (ackFrame->ranges) {
            free(ackFrame->ranges);
            ackFrame->ranges = NULL;
        }
        ackFrame->ackRangeCount = 0;
    }
    if (frameCache != NULL) {
        EAT_CacheFree(frameCache, frame);
    } else {
        free(frame);
    }
}

uint16_t EAT_FrameGetSize(const EAT_Frame *frame)
{
    if (frame == NULL) {
        return 0;
    }

    if (EAT_IsAckFrame(frame->frameType)) {
        return EAT_AckFrameGetSize(frame);
    }
    return 0;
}

size_t EAT_FrameAllocSize(void)
{
    size_t maxSize = sizeof(EAT_Frame);
    maxSize = EAT_MAX(maxSize, sizeof(EAT_PaddingFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_PingFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_AckFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_CryptoFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_StreamFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_ResetStreamFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_StopSendingFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_MaxStreamDataFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_StreamDataBlockedFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_MaxStreamsFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_StreamsBlockedFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_MaxDataFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_DataBlockedFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_ConnectionCloseFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_HandshakeDoneFrame));
    maxSize = EAT_MAX(maxSize, sizeof(EAT_DatagramFrame));
    return maxSize;
}
