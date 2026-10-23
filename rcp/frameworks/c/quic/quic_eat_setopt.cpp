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

#include "quic_eat_setopt.h"
#include "quic_log.h"
#include "quic_utils.h"
#include "rcp.h"
#include "securec.h"

Rcp_QuicErrorCode HMS_Rcp_QuicConnSetOpt(Rcp_QuicConn *conn, Rcp_QuicConnOpt opt, const void *optVal, uint32_t optLen)
{
    if (conn == nullptr || optVal == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnSetOpt: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnSetOpt: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    Rcp_QuicErrorCode ret = SetDnsOptions(ctx.get(), opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = SetConnectionCallbackOptions(ctx.get(), opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = SetTlsCertificateOptions(ctx.get(), opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = SetConnectionTimeoutOptions(ctx.get(), opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = SetTransportParameterOptions(ctx.get(), opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }

    QUIC_LOGW("HMS_Rcp_QuicConnSetOpt: Unknown option type: %d", opt);
    return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
}

Rcp_QuicErrorCode SetStaticDnsRule(QuicConnectionContext *ctx, const void *optVal)
{
    Rcp_QuicIpAddress *ipAddr = static_cast<Rcp_QuicIpAddress *>(const_cast<void *>(optVal));
    if (ipAddr == nullptr) {
        QUIC_LOGE("SetStaticDnsRule: Invalid static DNS rule");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    size_t len = strnlen(ipAddr->ip, RCP_IP_MAX_LEN);
    if (len == 0 || len >= RCP_IP_MAX_LEN) {
        QUIC_LOGE("SetStaticDnsRule: Invalid static DNS rule");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    ctx->staticDnsIpAddresses = std::string(ipAddr->ip, len);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetIpResolve(QuicConnectionContext *ctx, const void *optVal, uint32_t optLen)
{
    if (optLen < sizeof(RCP_QuicIpResolve)) {
        QUIC_LOGE("SetIpResolve: Invalid optLen");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    RCP_QuicIpResolve value;
    errno_t err = memcpy_s(&value, sizeof(value), optVal, sizeof(RCP_QuicIpResolve));
    if (err != EOK) {
        QUIC_LOGE("SetIpResolve: memcpy_s failed, error: %d", err);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    ctx->ipResolve = value;
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetDnsOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal, uint32_t optLen)
{
    switch (opt) {
        case RCP_QUIC_CONN_IP_ADDRESS:
            return SetStaticDnsRule(ctx, optVal);
        case RCP_QUIC_CONN_DNS_FUNCTION:
            ctx->dnsFunction = reinterpret_cast<Rcp_QuicDynamicDnsRuleFunction>(const_cast<void *>(optVal));
            QUIC_LOGI("SetDnsOptions: RCP_QUIC_CONN_DNS_FUNCTION");
            break;
        case RCP_QUIC_CONN_IP_RESOLVE:
            return SetIpResolve(ctx, optVal, optLen);
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetConnectionCallbackOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                               uint32_t optLen)
{
    (void)optLen;
    switch (opt) {
        case RCP_QUIC_CONN_ON_CONNECTED_FUNCTION:
            ctx->connectedCallback = reinterpret_cast<Rcp_QuicConnectionOnConnected>(const_cast<void *>(optVal));
            QUIC_LOGI("SetConnectionCallbackOptions: RCP_QUIC_CONN_ON_CONNECTED_FUNCTION");
            break;
        case RCP_QUIC_CONN_ON_ERROR_FUNCTION:
            ctx->errorCallback = reinterpret_cast<Rcp_QuicConnectionOnError>(const_cast<void *>(optVal));
            QUIC_LOGI("SetConnectionCallbackOptions: RCP_QUIC_CONN_ON_ERROR_FUNCTION");
            break;
        case RCP_QUIC_CONN_ON_CLOSED_FUNCTION:
            ctx->closedCallback = reinterpret_cast<Rcp_QuicConnectionOnClosed>(const_cast<void *>(optVal));
            QUIC_LOGI("SetConnectionCallbackOptions: RCP_QUIC_CONN_ON_CLOSED_FUNCTION");
            break;
        case RCP_QUIC_CONN_STREAM_INBOUND_FUNCTION:
            ctx->streamInboundCallback =
                reinterpret_cast<Rcp_QuicConnectionOnStreamInbound>(const_cast<void *>(optVal));
            QUIC_LOGI("SetConnectionCallbackOptions: RCP_QUIC_CONN_STREAM_INBOUND_FUNCTION");
            break;
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetTlsCertificateOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                           uint32_t optLen)
{
    switch (opt) {
        case RCP_QUIC_TLS_CERT_AUTHORITY_FUNCTION: {
            ctx->certAuthorityCallback =
                reinterpret_cast<Rcp_QuicConnectionOnCertAuthority>(const_cast<void *>(optVal));
            ctx->certVerifyMethod = CERT_VERIFY_METHOD_CALLBACK;
            QUIC_LOGI("SetTlsCertificateOptions: RCP_QUIC_TLS_CERT_AUTHORITY_FUNCTION");
            break;
        }
        case RCP_QUIC_TLS_CERT_AUTHORITY_CONTENT: {
            ctx->certAuthorityContent = std::string(static_cast<const char *>(optVal), optLen);
            ctx->certVerifyMethod = CERT_VERIFY_METHOD_CUSTOM_CERT;
            QUIC_LOGI("SetTlsCertificateOptions: RCP_QUIC_TLS_CERT_AUTHORITY_CONTENT");
            break;
        }
        case RCP_QUIC_TLS_SESSION_TICKET_UPDATE_FUNCTION: {
            ctx->sessionTicketCallback =
                reinterpret_cast<Rcp_QuicConnectionOnSessionTicketUpdate>(const_cast<void *>(optVal));
            QUIC_LOGI("SetTlsCertificateOptions: RCP_QUIC_TLS_SESSION_TICKET_UPDATE_FUNCTION");
            break;
        }
        case RCP_QUIC_TLS_SESSION_TICKET_CONTENT: {
            ctx->sessionTicketContent = std::string(static_cast<const char *>(optVal), optLen);
            ctx->config.session = reinterpret_cast<uint8_t *>(const_cast<char *>(ctx->sessionTicketContent.c_str()));
            ctx->config.sessionLen = static_cast<uint32_t>(optLen);
            QUIC_LOGI("SetTlsCertificateOptions: RCP_QUIC_TLS_SESSION_TICKET_CONTENT");
            break;
        }
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetConnectionTimeoutOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                              uint32_t optLen)
{
    switch (opt) {
        case RCP_QUIC_CONN_CONNECT_TIMEOUT_MS: {
            if (optLen < sizeof(uint32_t)) {
                QUIC_LOGE("SetConnectionTimeoutOptions: Invalid optLen for CONNECT_TIMEOUT_MS");
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            ctx->config.handshakeTimeoutMs = *static_cast<const uint32_t *>(optVal);
            QUIC_LOGI("SetConnectionTimeoutOptions: RCP_QUIC_CONN_CONNECT_TIMEOUT_MS = %u",
                      ctx->config.handshakeTimeoutMs);
            break;
        }
        case RCP_QUIC_CONN_IDLE_TIMEOUT_MS: {
            if (optLen < sizeof(uint32_t)) {
                QUIC_LOGE("SetConnectionTimeoutOptions: Invalid optLen for IDLE_TIMEOUT_MS");
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            ctx->config.keepAliveTimeoutMs = *static_cast<const uint32_t *>(optVal);
            QUIC_LOGI("SetConnectionTimeoutOptions: RCP_QUIC_CONN_IDLE_TIMEOUT_MS = %u",
                      ctx->config.keepAliveTimeoutMs);
            break;
        }
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

template <typename T>
static Rcp_QuicErrorCode SetTransportParam(const void *optVal, uint32_t optLen, T *target, const char *paramName)
{
    if (optLen < sizeof(T)) {
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    *target = *static_cast<const T *>(optVal);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode SetTransportParameterOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                               uint32_t optLen)
{
    switch (opt) {
        case RCP_QUIC_TP_INITIAL_MAX_BIDIRECTIONAL_STREAMS:
            return SetTransportParam(optVal, optLen, &ctx->config.initialMaxStreamsBidi,
                                     "INITIAL_MAX_BIDIRECTIONAL_STREAMS");
        case RCP_QUIC_TP_INITIAL_MAX_DATA:
            return SetTransportParam(optVal, optLen, &ctx->config.initialReceiveWindow, "INITIAL_MAX_DATA");
        case RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_LOCAL:
            return SetTransportParam(optVal, optLen, &ctx->config.initialMaxStreamDataBidiLocal,
                                     "INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_LOCAL");
        case RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_REMOTE:
            return SetTransportParam(optVal, optLen, &ctx->config.initialMaxStreamDataBidiRemote,
                                     "INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_REMOTE");
        case RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_UNIDIRECTIONAL:
            return SetTransportParam(optVal, optLen, &ctx->config.initialMaxStreamDataUni,
                                     "INITIAL_MAX_STREAMDATA_UNIDIRECTIONAL");
        case RCP_QUIC_TP_INITIAL_MAX_UNIDIRECTIONAL_STREAMS:
            return SetTransportParam(optVal, optLen, &ctx->config.initialMaxStreamsUni,
                                     "INITIAL_MAX_UNIDIRECTIONAL_STREAMS");
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
}

Rcp_QuicErrorCode SetStreamCallbackOptions(const std::shared_ptr<QuicStreamContext> &streamCtx, Rcp_QuicStreamOpt opt,
                                           const void *optVal)
{
    switch (opt) {
        case RCP_QUIC_STREAM_EVENT_FUNCTION:
            streamCtx->eventCallback = reinterpret_cast<Rcp_QuicStreamOnEvent>(const_cast<void *>(optVal));
            QUIC_LOGI("SetStreamCallbackOptions: RCP_QUIC_STREAM_EVENT_FUNCTION");
            return RCP_QUIC_ERROR_CODE_SUCCESS;
        case RCP_QUIC_STREAM_DATA_FUNCTION:
            streamCtx->dataCallback = reinterpret_cast<Rcp_QuicStreamOnReceiveData>(const_cast<void *>(optVal));
            QUIC_LOGI("SetStreamCallbackOptions: RCP_QUIC_STREAM_DATA_FUNCTION");
            return RCP_QUIC_ERROR_CODE_SUCCESS;
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
}

Rcp_QuicErrorCode SetStreamBufferOptions(const std::shared_ptr<QuicStreamContext> &streamCtx, Rcp_QuicStreamOpt opt,
                                         const void *optVal, uint32_t optLen)
{
    switch (opt) {
        case RCP_QUIC_STREAM_SND_BUFFER_SIZE_KB: {
            if (optLen < sizeof(uint32_t)) {
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            streamCtx->sndBufferSizeKb = *static_cast<const uint32_t *>(optVal);
            const auto ctx = streamCtx->quicCtx.lock();
            if (ctx == nullptr) {
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            const auto eat = ctx->GetEat();
            const auto bufferSize = static_cast<uint64_t>(streamCtx->sndBufferSizeKb) * 1024;
            const auto eatErrCode = EAT_SetQuicStreamBufferedDataThreshold(eat, streamCtx->streamId, bufferSize);
            return ConvertEatErrorToQuicError(eatErrCode);
        }
        case RCP_QUIC_INBOUND_STREAM_USER_OBJECT: {
            streamCtx->userObject = const_cast<void *>(optVal);
            return RCP_QUIC_ERROR_CODE_SUCCESS;
        }
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
}

Rcp_QuicErrorCode HMS_Rcp_QuicStreamSetOpt(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamOpt opt,
                                           const void *optVal, uint32_t optLen)
{
    if (conn == nullptr || optVal == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicStreamSetOpt: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicStreamSetOpt: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    std::shared_ptr<QuicStreamContext> streamCtx;
    {
        std::lock_guard<std::mutex> lock(ctx->streamsMutex);
        auto it = ctx->streams.find(streamId);
        if (it == ctx->streams.end()) {
            QUIC_LOGE("HMS_Rcp_QuicStreamSetOpt: Stream %lu not found", streamId);
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
        }
        streamCtx = it->second;
    }
    Rcp_QuicErrorCode ret = SetStreamCallbackOptions(streamCtx, opt, optVal);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = SetStreamBufferOptions(streamCtx, opt, optVal, optLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    QUIC_LOGW("HMS_Rcp_QuicStreamSetOpt: Unknown option type: %d", opt);
    return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
}
