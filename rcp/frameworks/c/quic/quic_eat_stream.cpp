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

#include "quic_eat_stream.h"
#include "quic_eat_setopt.h"
#include "quic_log.h"
#include "quic_utils.h"

Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamOpen(Rcp_QuicConn *conn, Rcp_QuicStreamDirection direction, uint64_t *streamId,
                                             void *userObject)
{
    if (!HasInternetPermission()) {
        return RCP_QUIC_PERMISSION_DENIED;
    }
    if (conn == nullptr || streamId == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamOpen: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamOpen: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamOpen: Opening stream, direction: %d", direction);
    EAT_StreamConfig streamConfig{};
    if (direction == RCP_QUIC_STREAM_BIDI) {
        streamConfig.streamType = EAT_STREAM_TYPE_BIDIRECTIONAL;
    } else if (direction == RCP_QUIC_STREAM_UNI) {
        streamConfig.streamType = EAT_STREAM_TYPE_UNIDIRECTIONAL;
    } else {
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    uint64_t sid = 0;
    auto streamCtx = std::make_shared<QuicStreamContext>(ctx);
    auto weakStreamCtx = new std::weak_ptr<QuicStreamContext>(streamCtx);
    EAT_ErrorCode ret = EAT_CreateQuicStream(ctx->GetEat(), &streamConfig, &sid, weakStreamCtx);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamOpen: EAT_CreateQuicStream failed, error: %d", ret);
        delete weakStreamCtx;
        weakStreamCtx = nullptr;
        return ConvertEatErrorToQuicError(ret);
    }
    streamCtx->streamId = sid;
    streamCtx->userObject = userObject;
    streamCtx->weakStreamCtxPtr = weakStreamCtx;
    {
        std::lock_guard<std::mutex> lock(ctx->streamsMutex);
        ctx->streams[sid] = streamCtx;
    }
    *streamId = sid;
    QUIC_LOGI("HMS_Rcp_QuicConnStreamOpen: Stream opened successfully, streamId: %lu", sid);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamSend(Rcp_QuicConn *conn, uint64_t streamId, const Rcp_QuicIoVec *ioVec,
                                             uint32_t ioVecCount, bool fin)
{
    if (!HasInternetPermission()) {
        return RCP_QUIC_PERMISSION_DENIED;
    }
    if (conn == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamSend: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    if (ioVecCount > 0 && ioVec == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamSend: ioVec is null but ioVecCount > 0");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamSend: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamSend: Sending data on stream %lu, ioVecCount: %u,"
        "fin: %d", streamId, ioVecCount, fin);
    if (ioVecCount > MAX_IOVEC_COUNT) {
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    EAT_IoVec eatIoVec[MAX_IOVEC_COUNT]{};
    for (uint32_t i = 0; i < ioVecCount; i++) {
        eatIoVec[i].data = ioVec[i].data;
        eatIoVec[i].length = ioVec[i].length;
    }
    EAT_ErrorCode ret = EAT_SendQuicStreamData(ctx->GetEat(), streamId, eatIoVec, ioVecCount, fin);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamSend: EAT_SendQuicStreamData failed, error: %d", ret);
        return ConvertEatErrorToQuicError(ret);
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamSend: Sent data on stream %lu successfully", streamId);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamWantRead(Rcp_QuicConn *conn, uint64_t streamId)
{
    if (conn == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamWantRead: Invalid parameter");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamWantRead: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamWantRead: Want to read from stream %lu", streamId);
    EAT_ErrorCode ret = EAT_QuicStreamCanRead(ctx->GetEat(), streamId);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamWantRead: EAT_QuicStreamCanRead failed, error: %d", ret);
        return ConvertEatErrorToQuicError(ret);
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamWantRead: Want read successful for stream %lu", streamId);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamReset(Rcp_QuicConn *conn, uint64_t streamId, uint64_t appErr)
{
    if (!HasInternetPermission()) {
        return RCP_QUIC_PERMISSION_DENIED;
    }
    if (conn == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamReset: Invalid parameter");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamReset: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamReset: Resetting stream %lu", streamId);
    EAT_ErrorCode ret = EAT_ResetQuicStream(ctx->GetEat(), streamId, appErr);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamReset: EAT_ResetQuicStream failed, error: %d", ret);
        return ConvertEatErrorToQuicError(ret);
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamReset: Stream %lu reset successfully, waiting for onQuicStreamEvent",
        streamId);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamShutdown(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamShutdown flag,
                                                 uint64_t appErr)
{
    if (!HasInternetPermission()) {
        return RCP_QUIC_PERMISSION_DENIED;
    }
    if (conn == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamShutdown: Invalid parameter");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamShutdown: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamShutdown: Shutting down stream %lu, flag: %d", streamId, flag);
    auto shutdown = (EAT_QuicStreamShutdown)flag;
    EAT_ErrorCode ret = EAT_ShutdownQuicStream(ctx->GetEat(), streamId, shutdown, appErr);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnStreamShutdown: EAT_ShutdownQuicStream failed, error: %d", ret);
        return ConvertEatErrorToQuicError(ret);
    }
    QUIC_LOGI("HMS_Rcp_QuicConnStreamShutdown: Stream %lu shutdown successfully, waiting for onQuicStreamEvent",
              streamId);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicStreamDirection HMS_Rcp_QuicStreamGetDirection(uint64_t streamId)
{
    EAT_StreamDirection eatDirection = EAT_GetQuicStreamDirection(streamId);
    auto direction = (Rcp_QuicStreamDirection)eatDirection;
    QUIC_LOGI("HMS_Rcp_QuicStreamGetDirection: Stream %lu direction: %d", streamId, direction);
    return direction;
}
