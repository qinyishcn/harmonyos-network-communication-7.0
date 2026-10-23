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

#ifndef REMOTE_COMMUNICATION_SETOPT_H
#define REMOTE_COMMUNICATION_SETOPT_H

#include "rcp_quic.h"
#include "quic_eat_getinfo.h"

#include "eat.h"
#include "eat_worker.h"

#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <unordered_map>
#include <memory>

inline constexpr uint32_t QUIC_DEFAULT_SEND_BUFFER_SIZE_KB = 5 * 1024;

typedef enum QuicCertVerifyMethod {
    CERT_VERIFY_METHOD_NONE = 0,
    CERT_VERIFY_METHOD_CALLBACK,
    CERT_VERIFY_METHOD_CUSTOM_CERT
} QuicCertVerifyMethod;

struct QuicConnectionContext;

typedef struct QuicStreamContext {
    uint64_t streamId;
    void *userObject;
    Rcp_QuicStreamOnEvent eventCallback;
    Rcp_QuicStreamOnReceiveData dataCallback;
    uint32_t sndBufferSizeKb;
    std::weak_ptr<QuicConnectionContext> quicCtx;
    std::weak_ptr<QuicStreamContext> *weakStreamCtxPtr;

    explicit QuicStreamContext(std::weak_ptr<QuicConnectionContext> conn)
        : streamId(0),
          userObject(nullptr),
          eventCallback(nullptr),
          dataCallback(nullptr),
          sndBufferSizeKb(QUIC_DEFAULT_SEND_BUFFER_SIZE_KB),
          quicCtx(std::move(conn)),
          weakStreamCtxPtr(nullptr)
    {
    }
} QuicStreamContext;

typedef struct QuicConnectionContext {
    EAT *eat{};
    std::string sessionTicketContent;
    EAT_Config config{};
    mutable std::mutex eatMutex;
    void *userObject{};
    Rcp_QuicConn *handle{};
    std::string serverName;
    std::string alpn;
    Rcp_QuicDynamicDnsRuleFunction dnsFunction{};
    Rcp_QuicConnectionOnConnected connectedCallback{};
    Rcp_QuicConnectionOnError errorCallback{};
    Rcp_QuicConnectionOnClosed closedCallback{};
    Rcp_QuicConnectionOnStreamInbound streamInboundCallback{};
    Rcp_QuicConnectionOnCertAuthority certAuthorityCallback{};
    Rcp_QuicConnectionOnSessionTicketUpdate sessionTicketCallback{};
    QuicCertVerifyMethod certVerifyMethod = CERT_VERIFY_METHOD_NONE;
    std::string certAuthorityContent;
    QuicStats stats;
    std::unordered_map<uint64_t, std::shared_ptr<QuicStreamContext>> streams;
    std::mutex streamsMutex;
    std::string staticDnsIpAddresses;
    RCP_QuicIpResolve ipResolve = RCP_QUIC_IP_RESOLVE_WHATEVER;

    EAT *GetEat() const
    {
        std::lock_guard<std::mutex> lock(eatMutex);
        return eat;
    }
    void SetEat(EAT *newEat)
    {
        std::lock_guard<std::mutex> lock(eatMutex);
        eat = newEat;
    }
    QuicConnectionContext()
    {
        EAT_ConfigGetDefault(&config);
        config.protocol = EAT_PROTOCOL_QUIC;
        config.enableUpdateStats = true;
        config.processStatsPeriodMs = 5000;
        config.alpn = "h3";
        config.ccAlgorithm = EAT_CONGESTION_CONTROL_BBR;
    }
    ~QuicConnectionContext()
    {
        std::lock_guard<std::mutex> lock(eatMutex);
        if (eat) {
            EAT_Destroy(eat);
            eat = nullptr;
        }
    }
} QuicConnectionContext;

typedef struct Rcp_QuicConnHandleInner {
    std::shared_ptr<QuicConnectionContext> context;

    explicit Rcp_QuicConnHandleInner(const std::shared_ptr<QuicConnectionContext> &sp) noexcept : context(sp) {}
    ~Rcp_QuicConnHandleInner() = default;
    Rcp_QuicConnHandleInner(const Rcp_QuicConnHandleInner &) = delete;
    Rcp_QuicConnHandleInner &operator=(const Rcp_QuicConnHandleInner &) = delete;
    Rcp_QuicConnHandleInner(Rcp_QuicConnHandleInner &&) = delete;
    Rcp_QuicConnHandleInner &operator=(Rcp_QuicConnHandleInner &&) = delete;
} Rcp_QuicConnHandleInner;

typedef std::shared_ptr<Rcp_QuicConnHandleInner> Rcp_QuicConnHandle;

Rcp_QuicErrorCode SetStaticDnsRule(QuicConnectionContext *ctx, const void *optVal);
Rcp_QuicErrorCode SetIpResolve(QuicConnectionContext *ctx, const void *optVal, uint32_t optLen);
Rcp_QuicErrorCode SetDnsOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal, uint32_t optLen);
Rcp_QuicErrorCode SetConnectionCallbackOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                               uint32_t optLen);
Rcp_QuicErrorCode SetTlsCertificateOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                           uint32_t optLen);
Rcp_QuicErrorCode SetConnectionTimeoutOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                              uint32_t optLen);
Rcp_QuicErrorCode SetTransportParameterOptions(QuicConnectionContext *ctx, Rcp_QuicConnOpt opt, const void *optVal,
                                               uint32_t optLen);
Rcp_QuicErrorCode SetStreamCallbackOptions(const std::shared_ptr<QuicStreamContext> &streamCtx, Rcp_QuicStreamOpt opt,
                                           const void *optVal);
Rcp_QuicErrorCode SetStreamBufferOptions(const std::shared_ptr<QuicStreamContext> &streamCtx, Rcp_QuicStreamOpt opt,
                                         const void *optVal, uint32_t optLen);

#endif  // REMOTE_COMMUNICATION_SETOPT_H
