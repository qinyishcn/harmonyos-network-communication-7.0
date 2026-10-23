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

#include <string>
#include "rcp_quic.h"
#include "quic_log.h"
#include "quic_dns.h"
#include "quic_certificate.h"
#include "quic_utils.h"

struct Rcp_QuicSessionInner {
    std::string id;
};

Rcp_QuicSession *HMS_Rcp_QuicCreateSession()
{
    return new Rcp_QuicSessionInner;
}

void HMS_Rcp_QuicDestroySession(Rcp_QuicSession *session)
{
    delete static_cast<Rcp_QuicSessionInner *>(session);
}

Rcp_QuicConn *HMS_Rcp_QuicConnCreate(char *alpn, void *userObject)
{
    auto quicConnectionContext = std::make_shared<QuicConnectionContext>();
    quicConnectionContext->userObject = userObject;
    if (alpn != nullptr) {
        quicConnectionContext->alpn = std::string(alpn);
        quicConnectionContext->config.alpn = quicConnectionContext->alpn.c_str();
    }

    auto connHandle = std::make_shared<Rcp_QuicConnHandleInner>(quicConnectionContext);
    quicConnectionContext->handle = connHandle.get();
    auto result = new Rcp_QuicConnHandle;
    *(result) = connHandle;
    return result;
}

void StartConnectTimer(QuicConnectionContext *conn)
{
    if (conn != nullptr) {
        conn->stats.connectStartTimeTicks =
            static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    }
}

void EndConnectTimer(QuicConnectionContext *conn)
{
    if (conn != nullptr) {
        auto startDuration = std::chrono::steady_clock::duration(conn->stats.connectStartTimeTicks);
        auto startTime = std::chrono::steady_clock::time_point(startDuration);
        auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - startTime);
        conn->stats.connectTimeMs = std::max(UINT64_C(1), static_cast<uint64_t>(durationMs.count()));
    }
}

void SetupConnectedCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onConnected = [](EAT *eat, void *user) -> void {
        (void)eat;
        if (!user) {
            QUIC_LOGE("EAT onConnected callback: user object is null");
            return;
        }
        auto handle = static_cast<Rcp_QuicConnHandle *>(user);
        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        if (!ctx) {
            QUIC_LOGW("EAT onConnected callback: Connection already destroyed");
            return;
        }
        EndConnectTimer(ctx.get());
        if (ctx->connectedCallback != nullptr) {
            ctx->connectedCallback((Rcp_QuicConn *)handle, ctx->userObject);
        }
    };
}

void SetupErrorCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onError = [](EAT *eat, void *user, EAT_ErrorCode errCode, const char *errDetail) -> void {
        (void)eat;
        if (!user) {
            QUIC_LOGE("EAT onConnected callback: user object is null");
            return;
        }
        auto handle = (Rcp_QuicConnHandle *)user;
        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        if (!ctx) {
            QUIC_LOGW("EAT onConnected callback: Connection already destroyed");
            return;
        }
        QUIC_LOGE("EAT onError callback: %d - %s", errCode, errDetail ? errDetail : "unknown");
        if (ctx->errorCallback != nullptr) {
            ctx->errorCallback((Rcp_QuicConn *)handle, ctx->userObject, ConvertEatErrorToQuicError(errCode), errDetail);
        }
    };
}

void SetupClosedCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onClosed = [](EAT *eat, void *user) -> void {
        if (!user) {
            QUIC_LOGE("EAT onClosed callback: user object is null");
            return;
        }
        auto handle = (Rcp_QuicConnHandle *)user;
        EAT_Worker *worker = QuicConnectionWorker::GetInstance().GetWorker();
        if (worker != nullptr) {
            EAT_WorkerDeleteEat(worker, eat);
            QUIC_LOGI("EAT onClosed callback: EAT instance removed from worker");
        }

        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        {
            std::lock_guard<std::mutex> lock(ctx->streamsMutex);
            for (auto &pair : ctx->streams) {
                std::shared_ptr<QuicStreamContext> streamCtx = pair.second;
                if (streamCtx && streamCtx->weakStreamCtxPtr != nullptr) {
                    QUIC_LOGW("EAT onClosed callback: clear stream id:  %lu", streamCtx->streamId);
                    delete streamCtx->weakStreamCtxPtr;
                    streamCtx->weakStreamCtxPtr = nullptr;
                }
            }
            ctx->streams.clear();
        }
        if (ctx->closedCallback != nullptr) {
            ctx->closedCallback((Rcp_QuicConn *)handle, ctx->userObject);
        }
        delete handle;
    };
}

void SetupStreamCreatedCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onQuicStreamCreated = [](EAT *eat, void *user, uint64_t streamId) -> void {
        (void)eat;
        if (!user) {
            QUIC_LOGE("EAT onQuicStreamCreated callback: user object is null");
            return;
        }
        auto handle = (Rcp_QuicConnHandle *)user;
        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        if (!ctx) {
            QUIC_LOGW("EAT onQuicStreamCreated callback: Connection already destroyed, streamId=%lu", streamId);
            return;
        }
        QUIC_LOGI("EAT onQuicStreamCreated callback: streamId=%lu", streamId);
        auto streamCtx = std::make_shared<QuicStreamContext>(ctx);
        streamCtx->streamId = streamId;
        streamCtx->userObject = nullptr;
        auto weakStreamCtx = new std::weak_ptr<QuicStreamContext>(streamCtx);
        streamCtx->weakStreamCtxPtr = weakStreamCtx;
        EAT_SetQuicStreamUserData(ctx->GetEat(), streamId, weakStreamCtx);
        {
            std::lock_guard<std::mutex> lock(ctx->streamsMutex);
            ctx->streams[streamId] = streamCtx;
        }
        if (ctx->streamInboundCallback != nullptr) {
            ctx->streamInboundCallback((Rcp_QuicConn *)handle, ctx->userObject, streamId);
        }
    };
}

EAT_ErrorCode VerifyCertificateWithCallback(QuicConnectionContext *ctx, Rcp_QuicConnHandle *handle,
                                            const unsigned char **certs, size_t *certLens, uint32_t certChainCnt)
{
    if (ctx->certAuthorityCallback != nullptr) {
        QUIC_LOGI("VerifyCertificateWithCallback: Using custom certificate verification callback");
        Rcp_QuicErrorCode ret =
            ctx->certAuthorityCallback((Rcp_QuicConn *)handle, ctx->userObject, certs, certLens, certChainCnt);
        return (ret == RCP_QUIC_ERROR_CODE_SUCCESS) ? EAT_ERROR_CODE_SUCCESS : EAT_ERROR_CODE_FAILED;
    } else {
        QUIC_LOGE("VerifyCertificateWithCallback: Certificate verify method is CALLBACK but callback is nullptr");
        return EAT_ERROR_CODE_FAILED;
    }
}

EAT_ErrorCode VerifyCertificateWithCustomCert(QuicConnectionContext *ctx, const unsigned char **certs, size_t *certLens,
                                              uint32_t certChainCnt)
{
    QUIC_LOGI("VerifyCertificateWithCustomCert: Using custom CA certificate for OpenSSL verification");
    CertVerifyResult verifyResult = PerformCertificateVerification(ctx, certs, certLens, certChainCnt);
    return (verifyResult == CERT_VERIFY_SUCCESS) ? EAT_ERROR_CODE_SUCCESS : EAT_ERROR_CODE_FAILED;
}

/**
 * @brief 使用系统默认CA证书进行OpenSSL验证
 */
EAT_ErrorCode VerifyCertificateWithSystemDefault(QuicConnectionContext *ctx, const unsigned char **certs,
                                                 size_t *certLens, uint32_t certChainCnt)
{
    QUIC_LOGI("VerifyCertificateWithSystemDefault: Using system default CA certificate for OpenSSL verification");
    CertVerifyResult verifyResult = PerformCertificateVerification(ctx, certs, certLens, certChainCnt);
    return (verifyResult == CERT_VERIFY_SUCCESS) ? EAT_ERROR_CODE_SUCCESS : EAT_ERROR_CODE_FAILED;
}

void SetupCertificateVerifyCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onCertificateVerify = [](EAT *eat, void *user, const CertificateChain *certChain,
                                          uint32_t certChainCnt) -> EAT_ErrorCode {
        (void)eat;
        if (!user) {
            QUIC_LOGE("EAT onCertificateVerify callback: user object is null");
            return EAT_ERROR_CODE_FAILED;
        }
        auto handle = (Rcp_QuicConnHandle *)user;
        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        if (!ctx) {
            QUIC_LOGW("EAT onCertificateVerify callback: Connection already destroyed");
            return EAT_ERROR_CODE_FAILED;
        }

        QUIC_LOGI("EAT onCertificateVerify callback");
        const unsigned char **certs = nullptr;
        size_t *certLens = nullptr;
        if (!ConvertCertificateChain(certChain, certChainCnt, &certs, &certLens)) {
            return EAT_ERROR_CODE_OUT_OF_MEM;
        }
        EAT_ErrorCode result;
        switch (ctx->certVerifyMethod) {
            case CERT_VERIFY_METHOD_CALLBACK:
                result = VerifyCertificateWithCallback(ctx.get(), handle, certs, certLens, certChainCnt);
                break;
            case CERT_VERIFY_METHOD_CUSTOM_CERT:
                result = VerifyCertificateWithCustomCert(ctx.get(), certs, certLens, certChainCnt);
                break;
            case CERT_VERIFY_METHOD_NONE:
            default:
                result = VerifyCertificateWithSystemDefault(ctx.get(), certs, certLens, certChainCnt);
                break;
        }
        FreeConvertedCertificateChain(certs, certLens);
        return result;
    };
}

void SetupNewSessionCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onNewSessionWithUserObj = [](EAT *eat, void *user, uint8_t *session, int sessionLen) -> bool {
        (void)eat;
        if (!user) {
            QUIC_LOGE("EAT onNewSessionWithUserObj callback: user object is null");
            return false;
        }
        auto handle = (Rcp_QuicConnHandle *)user;
        std::shared_ptr<QuicConnectionContext> ctx = (*handle)->context;
        if (!ctx) {
            QUIC_LOGW("EAT onNewSessionWithUserObj callback: Connection already destroyed");
            return false;
        }
        QUIC_LOGI("EAT onNewSessionWithUserObj callback: sessionLen=%d", sessionLen);
        if (ctx->sessionTicketCallback != nullptr) {
            ctx->sessionTicketCallback((Rcp_QuicConn *)handle, ctx->userObject, (const char *)session,
                                       (size_t)sessionLen);
        }
        return true;
    };
}

void SetupStreamEventCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onQuicStreamEvent = [](EAT *eat, void *user, uint64_t streamId, EAT_ErrorCode errCode,
                                        const char *errDetail) -> void {
        (void)eat;
        if (user == nullptr) {
            QUIC_LOGE("EAT onQuicStreamEvent callback: user parameter is null, streamId=%lu", streamId);
            return;
        }
        auto weakStreamCtx = (std::weak_ptr<QuicStreamContext> *)user;
        std::shared_ptr<QuicStreamContext> streamCtx = weakStreamCtx->lock();
        if (!streamCtx) {
            QUIC_LOGW("EAT onQuicStreamEvent callback: streamCtx already destroy.");
            return;
        }
        QUIC_LOGI("EAT onQuicStreamEvent callback: streamId=%u, errCode=%d", streamId, errCode);
        auto ctx = streamCtx->quicCtx.lock();
        if (streamCtx->eventCallback != nullptr && ctx && ctx->handle != nullptr) {
            streamCtx->eventCallback(ctx->handle, streamCtx->userObject, streamId, ConvertEatErrorToQuicError(errCode),
                                     errDetail);
        }
        if (errCode == EAT_ERROR_CODE_STREAM_CLOSED) {
            if (ctx) {
                std::lock_guard<std::mutex> lock(ctx->streamsMutex);
                ctx->streams.erase(streamId);
            }
            delete weakStreamCtx;
        }
        QUIC_LOGI("EAT onQuicStreamEvent callback: Stream %lu context removed after event notification",
            streamId);
    };
}

void SetupReceiveStreamDataCallback(EAT_ApiEventHandler &eventHandler)
{
    eventHandler.onReceiveQuicStreamData = [](EAT *eat, void *user, uint64_t streamId,
                                              const EAT_StreamData *streamData) -> uint64_t {
        (void)eat;
        if (user == nullptr) {
            QUIC_LOGE("EAT onReceiveQuicStreamData callback: user parameter is null, streamId=%lu", streamId);
            return 0;
        }
        auto weakStreamCtx = (std::weak_ptr<QuicStreamContext> *)user;
        std::shared_ptr<QuicStreamContext> streamCtx = weakStreamCtx->lock();
        if (!streamCtx) {
            QUIC_LOGW("EAT onReceiveQuicStreamData callback: streamCtx already destroyed.");
            return 0;
        }
        auto ctx = streamCtx->quicCtx.lock();
        Rcp_QuicStreamData quicStreamData{};
        quicStreamData.iov = (Rcp_QuicIoVec *)streamData->iov;
        quicStreamData.iovLen = streamData->iovLen;
        quicStreamData.fin = streamData->fin;
        if (streamCtx->dataCallback != nullptr && ctx && ctx->handle != nullptr) {
            return streamCtx->dataCallback(ctx->handle, streamCtx->userObject, streamId, &quicStreamData);
        }
        return 0;
    };
}

void SetupEventHandlers(EAT_ApiEventHandler &eventHandler, void *conn)
{
    SetupConnectedCallback(eventHandler);
    SetupErrorCallback(eventHandler);
    SetupClosedCallback(eventHandler);
    SetupStreamCreatedCallback(eventHandler);
    SetupCertificateVerifyCallback(eventHandler);
    SetupNewSessionCallback(eventHandler);
    SetupStreamEventCallback(eventHandler);
    SetupReceiveStreamDataCallback(eventHandler);
    auto handle = (Rcp_QuicConnHandle *)conn;
    auto newHandle = new Rcp_QuicConnHandle;
    *newHandle = *handle;
    eventHandler.user = newHandle;
}

Rcp_QuicErrorCode GetEatResources(EAT_IoOps **ioOps, EAT_Worker **worker, QuicConnectionContext *ctx)
{
    *ioOps = QuicConnectionWorker::GetInstance().GetIoOps();
    if (*ioOps == nullptr) {
        QUIC_LOGE("GetEatResources: Failed to get IO ops, EAT may not be initialized");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    *worker = QuicConnectionWorker::GetInstance().GetWorker();
    if (*worker == nullptr) {
        QUIC_LOGE("GetEatResources: Failed to get worker, EAT may not be initialized");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode InitializeEatConnection(QuicConnectionContext *ctx, Rcp_QuicConnHandle *handle,
                                          const EAT_ApiEventHandler &eventHandler)
{
    EAT_IoOps *ioOps;
    EAT_Worker *worker;
    Rcp_QuicErrorCode ret = GetEatResources(&ioOps, &worker, ctx);
    if (ret != RCP_QUIC_ERROR_CODE_SUCCESS) {
        return ret;
    }
    EAT_EventWakeHandler wakeHandler = {};
    wakeHandler.event = static_cast<void *>(worker);
    wakeHandler.eventWakeHandler = EAT_WorkerProcessEat;

    EAT *eatPtr = ctx->GetEat();
    EAT_ErrorCode eatRet = EAT_Initialize(eatPtr, &eventHandler, ioOps, &wakeHandler, &ctx->config);
    if (eatRet != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("InitializeEatConnection: EAT_Initialize failed, error: %d", eatRet);
        return ConvertEatErrorToQuicError(eatRet);
    }
    EAT_WorkerQueueEat(worker, ctx->GetEat());
    QUIC_LOGI("InitializeEatConnection: EAT initialized successfully");
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnConnect(Rcp_QuicSession *session, Rcp_QuicConn *conn, const char *serverName,
                                          uint16_t port)
{
    if (!HasInternetPermission()) {
        return RCP_QUIC_PERMISSION_DENIED;
    }
    if (conn == nullptr || serverName == nullptr || session == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnOpen: Invalid parameters");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    if (ctx == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnOpen: Connection already destroyed");
        return RCP_QUIC_ERROR_CODE_INVALID_STATE;
    }

    ctx->SetEat(EAT_Create(EAT_CLIENT));
    if (ctx->GetEat() == nullptr) {
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    ctx->config.sni = serverName;
    ctx->serverName = std::string(serverName);

    Rcp_QuicErrorCode ret = QuicDnsPerformDnsAndSetAddress(ctx.get(), serverName, port);
    if (ret != RCP_QUIC_ERROR_CODE_SUCCESS) {
        return ret;
    }
    StartConnectTimer(ctx.get());
    EAT_ApiEventHandler eventHandler{};
    SetupEventHandlers(eventHandler, conn);
    Rcp_QuicErrorCode initRet = InitializeEatConnection(ctx.get(), handle, eventHandler);
    if (initRet != RCP_QUIC_ERROR_CODE_SUCCESS) {
        delete static_cast<Rcp_QuicConnHandle *>(eventHandler.user);
        return initRet;
    }
    QUIC_LOGI("HMS_Rcp_QuicConnOpen: Connection started successfully");
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode HMS_Rcp_QuicConnDestroy(Rcp_QuicConn *conn)
{
    if (conn == nullptr) {
        QUIC_LOGE("HMS_Rcp_QuicConnDestroy: Invalid parameter");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    auto handle = static_cast<Rcp_QuicConnHandle *>(conn);
    auto ctx = (*handle)->context;
    delete handle;
    if (ctx == nullptr) {
        QUIC_LOGD("HMS_Rcp_QuicConnDestroy: Connection already destroyed, deleting handle");
        return RCP_QUIC_ERROR_CODE_SUCCESS;
    }

    EAT *eatPtr = ctx->GetEat();
    EAT_ErrorCode ret = EAT_Finalize(eatPtr, nullptr);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("HMS_Rcp_QuicConnClose: EAT_Finalize failed, error: %d", ret);
        return ConvertEatErrorToQuicError(ret);
    }
    QUIC_LOGI("HMS_Rcp_QuicConnDestroy: Connection destroy processed");
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}