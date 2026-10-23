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

#include "quic_eat_getinfo.h"
#include "quic_eat_setopt.h"
#include "quic_log.h"
#include "securec.h"
#include "quic_utils.h"

Rcp_QuicErrorCode GetStatisticsInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal, uint32_t *infoLen)
{
    switch (info) {
        case RCP_INFO_CONN_DNS_TIME_MS: {
            if (*infoLen < sizeof(uint64_t)) {
                QUIC_LOGE("GetStatisticsInfo: Insufficient buffer for DNS_TIME_MS");
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            *static_cast<uint64_t *>(infoVal) = ctx->stats.dnsTimeMs;
            *infoLen = sizeof(uint64_t);
            break;
        }
        case RCP_INFO_CONN_CONNECT_TIME_MS: {
            if (*infoLen < sizeof(uint64_t)) {
                QUIC_LOGE("GetStatisticsInfo: Insufficient buffer for CONNECT_TIME_MS");
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            *static_cast<uint64_t *>(infoVal) = ctx->stats.connectTimeMs;
            *infoLen = sizeof(uint64_t);
            break;
        }
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode GetAddressInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal, uint32_t *infoLen)
{
    const EAT_Route *route = EAT_GetRoute(ctx->GetEat());
    if (route == nullptr) {
        QUIC_LOGE("GetAddressInfo: Failed to get route");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    std::string addrStr;
    const char *infoName = nullptr;

    switch (info) {
        case RCP_INFO_CONN_GET_LOCALADDR:
            addrStr = EatAddrToString(&route->localAddress);
            infoName = "LOCALADDR";
            break;
        case RCP_INFO_CONN_GET_PEERADDR:
            addrStr = EatAddrToString(&route->remoteAddress);
            infoName = "PEERADDR";
            break;
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    if (addrStr.empty()) {
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    if (*infoLen < sizeof(Rcp_QuicIpAddress)) {
        QUIC_LOGE("GetAddressInfo: Insufficient buffer for %s", infoName);
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    auto *addrInfo = static_cast<Rcp_QuicIpAddress *>(infoVal);
    errno_t err = strncpy_s(addrInfo->ip, RCP_QUIC_IP_MAX_LEN, addrStr.c_str(), addrStr.size());
    if (err != 0) {
        QUIC_LOGE("GetAddressInfo: strncpy_s failed, error: %d", err);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    *infoLen = sizeof(Rcp_QuicIpAddress);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode GetConnectionIdInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal,
                                      uint32_t *infoLen)

{
    EAT_NetWorkStats stats;
    EAT_ErrorCode ret = EAT_GetNetWorkStats(ctx->GetEat(), &stats);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("GetConnectionIdInfo: Failed to get network stats, error: %d", ret);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    std::string cidStr;
    switch (info) {
        case RCP_INFO_CONN_SCID:
            cidStr = BytesToHex(stats.srcCid, sizeof(stats.srcCid));
            break;
        case RCP_INFO_CONN_DCID:
            cidStr = BytesToHex(stats.dstCid, sizeof(stats.dstCid));
            break;
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    if (cidStr.empty()) {
        QUIC_LOGE("GetConnectionIdInfo: Failed to convert CID to string");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    Rcp_QuicSlist *list = static_cast<Rcp_QuicSlist *>(malloc(sizeof(Rcp_QuicSlist)));
    if (list == nullptr) {
        QUIC_LOGE("GetConnectionIdInfo: Failed to allocate memory for Rcp_QuicSlist");
        return RCP_QUIC_ERROR_CODE_OUT_OF_MEM;
    }
    list->data = static_cast<char *>(malloc(cidStr.size() + 1));
    if (list->data == nullptr) {
        QUIC_LOGE("GetConnectionIdInfo: Failed to allocate memory for CID string");
        free(list);
        return RCP_QUIC_ERROR_CODE_OUT_OF_MEM;
    }
    errno_t err = strcpy_s(list->data, cidStr.size() + 1, cidStr.c_str());
    if (err != 0) {
        QUIC_LOGE("GetConnectionIdInfo: strcpy_s failed, error: %d", err);
        free(list->data);
        free(list);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    list->next = nullptr;
    *static_cast<Rcp_QuicSlist **>(infoVal) = list;
    *infoLen = sizeof(Rcp_QuicSlist *);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnGetInfo(Rcp_QuicConn *conn, Rcp_QuicConnInfo info, void *infoVal, uint32_t *infoLen)
{
    if (conn == nullptr || infoVal == nullptr || infoLen == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnGetInfo: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    auto *handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnGetInfo: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }
    Rcp_QuicErrorCode ret = GetStatisticsInfo(ctx.get(), info, infoVal, infoLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = GetAddressInfo(ctx.get(), info, infoVal, infoLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }
    ret = GetConnectionIdInfo(ctx.get(), info, infoVal, infoLen);
    if (ret != RCP_QUIC_ERROR_CODE_INVALID_PARAM) {
        return ret;
    }

    QUIC_LOGW("HMS_Rcp_QuicConnGetInfo: Unknown info type: %d", info);
    return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
}

Rcp_QuicErrorCode HMS_Rcp_QuicStreamGetInfo(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamInfo info,
                                            void *infoVal, uint32_t *infoLen)
{
    if (conn == nullptr || infoVal == nullptr || infoLen == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicStreamGetInfo: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicStreamGetInfo: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }

    std::shared_ptr<QuicStreamContext> streamCtx;
    {
        std::lock_guard<std::mutex> lock(ctx->streamsMutex);
        auto it = ctx->streams.find(streamId);
        if (it == ctx->streams.end()) {
            QUIC_LOGE("HMS_Rcp_QuicStreamGetInfo: Stream %lu not found", streamId);
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
        }
        streamCtx = it->second;
    }

    QUIC_LOGI("HMS_Rcp_QuicStreamGetInfo: Getting info for stream %lu", streamId);

    switch (info) {
        case RCP_INFO_STREAM_SND_BUFFER_SIZE_KB: {
            if (*infoLen < sizeof(uint32_t)) {
                QUIC_LOGE("HMS_Rcp_QuicStreamGetInfo: infoLen too small for SND_BUFFER_SIZE_KB");
                return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
            }
            *(uint32_t *)infoVal = streamCtx->sndBufferSizeKb;
            *infoLen = sizeof(uint32_t);
            break;
        }
        default:
            return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}