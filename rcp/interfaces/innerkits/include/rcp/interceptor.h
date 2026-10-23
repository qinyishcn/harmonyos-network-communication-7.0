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

#ifndef REMOTE_COMMUNICATION_INTERCEPTOR_H
#define REMOTE_COMMUNICATION_INTERCEPTOR_H

#include <functional>
#include <list>
#include <memory>
#include <utility>
#include <set>

#include "net_all_capabilities.h"
#include "error.h"
#include "nlohmann/json.hpp"
#include "rcp/http_options.h"

namespace OHOS::NetStackExt::Rcp {
/*
 * export interface HttpRequestContext {
 *     request: Request;
 *     messageHandling: HttpMessageHandling;
 *     verbose: boolean;
 *     session: Session;
 * }
 * */

class Request;
class Session;
class Response;
class RequestProxy;
using ResponseCallback = std::function<void(const std::shared_ptr<Response> &response, uint32_t errCode)>;
using GetCookiesCallback = std::function<void(std::list<ResponseCookies> &&responseCookies, Error errCode)>;
using SetCookiesCallback = std::function<void(Error errCode)>;
enum HttpPhase : uint32_t {
    DNS_STARTED = 1 << 5,
    TCP_STARTED = 1 << 4,
    TLS_STARTED = 1 << 3,
    SND_STARTED = 1 << 2,
    RCV_STARTED = 1 << 1,
    BDY_STARTED = 1
};

enum class NetCapability : uint32_t {
    NET_PROBE_FAILED,
    NET_PROBE_PORTAL,
    NET_PROBE_OK,
    NET_PROBE_INITIAL_STATE,
};

static constexpr size_t MAX_BIT_NUM = 6;
static constexpr int MSEC_BOUNDARY = 1000;
static constexpr int32_t NO_DEFAULT_NETWORK = 0;

struct NetworkInfo {
    int32_t netId = NO_DEFAULT_NETWORK;
    NetManagerStandard::NetBearType type = NetManagerStandard::BEARER_DEFAULT;
    std::set<std::string> ip;
    std::set<std::string> route;
    std::set<std::string> dns;
    std::string ifaceName;
    std::string ident;
    NetCapability cap = NetCapability::NET_PROBE_INITIAL_STATE;
};

struct NetworkInfoAndClockTimeS {
    std::optional<NetworkInfo> info;
    uint64_t clockTimeS = 0;
};

struct NetworkInfoWrapper {
    NetworkInfoWrapper(const NetworkInfoWrapper &) = delete;
    NetworkInfoWrapper(NetworkInfoWrapper &&) = delete;
    NetworkInfoWrapper &operator=(const NetworkInfoWrapper &) = delete;
    NetworkInfoWrapper &operator=(NetworkInfoWrapper &&) = delete;
    NetworkInfoWrapper() = default;
    ~NetworkInfoWrapper() = default;
    std::optional<NetworkInfo> networkInfoOnStreamCreated;
    std::optional<NetworkInfo> networkInfoOnRequest;
    std::optional<NetworkInfo> networkInfoOnResponse;
    std::string rawSrcAddr;
};

struct ExtendInfoWrapper {
    ExtendInfoWrapper(const ExtendInfoWrapper &) = delete;
    ExtendInfoWrapper(ExtendInfoWrapper &&) = delete;
    ExtendInfoWrapper &operator=(const ExtendInfoWrapper &) = delete;
    ExtendInfoWrapper &operator=(ExtendInfoWrapper &&) = delete;
    ExtendInfoWrapper() = default;
    ~ExtendInfoWrapper() = default;
    int osErr = 0;
    std::string peer;
    int dnsSockErr = 0;
    int dnsCloseErr = 0;
    int dnsConnErr = 0;
    int dnsRecvErr = 0;
    int dnsSendErr = 0;
    std::vector<std::string> dnsRuleValidate;
    std::vector<std::string> tryConnectDnsServers;
    std::vector<std::string> connectedDnsServers;
    std::vector<std::string> receivedDnsServers;
    long dnsStatus = 0;
    long isDnsFromNetsysCache = 0;
    long dlSpeed = -1;
    long ulSpeed = -1;
    long dlSize = -1;
    long ulSize = -1;
    long minTlsVersion = -1;
    long maxTlsVersion = -1;
    std::string sslErr;
    std::vector<std::string> ciphers;
    std::string srcAddr;
    std::string dstAddr;
    uint16_t srcPort = 0;
    uint16_t dstPort = 0;
    int sock = 0;
    int sockType = -1;
    bool reused = true;
    int64_t cfgConnectMs = 0;
    int64_t cfgTransferMs = 0;
    std::vector<std::string> requestContentLength;
    std::vector<std::string> responseContentLength;
    bool trustGlobalUsr = true;
    bool trustCurrentUsr = true;
    bool selfDefinedRemoteVerify = false;
    bool selfDefinedCaPath = false;
    bool selfDefinedCaFile = false;
    bool selfDefinedCaBlob = false;
    long lastPollinTimeUs = 0;
    long lastOsPollinTimeUs = 0;
    long lastPolloutTimeUs = 0;
    long lastOsPolloutTimeUs = 0;
    long lastSslRecvSize = -1;
    long lastSslSendSize = -1;
    long totalSslRecvSize = -1;
    long totalSslSendSize = -1;
    std::string lastSslRecvErr;
    std::string lastSslRendErr;
    long lastRecvErrno = 0;
    long lastSendErrno = 0;
    long lastEpollAction = 0;
    size_t headerOutSize = 0;
    size_t headerInSize = 0;
    uint32_t httpPhase = 0;
    long sslConnectErrno = 0;
    long tcpConnectErrno = 0;
    bool tryConnectIpv4 = false;
    bool tryConnectIpv6 = false;
    std::vector<std::string> certIssuerNames;
    double dnsDur = 0.0;
    double connectDur = 0.0;
    double tlsDur = 0.0;
    double sendDur = 0.0;
    double startTransDur = 0.0;
    double totalDur = 0.0;
    double redirectDur = 0.0;
    std::string proxyType = "none";
    int proxyError = 0;
    bool supportIPv6 = true;
    int errorCode = 0;
    uint64_t proxyUpdateTimeMs = 0;
    NetworkInfoWrapper networkInfo;
    uint64_t clockTimeSecondOnStreamCreate = 0;
    long proxyStatusCode = 0;
    std::vector<std::string> tryConnectIp;
    std::vector<std::string> tryConnectPort;
    int preferCellularTypeExtend = 0;
    bool throwCellularError = false;
    std::string securityLayerType = "ssl-tls";
    std::string certificateDecompress;
};

// This class is designed to be copyable.
// Actually it should be noncopyable, but the external users already copy it.
// Use shared_ptr to avoid large data copying.
class ExtendResponseInfo {
private:
    std::shared_ptr<ExtendInfoWrapper> info_ = std::make_shared<ExtendInfoWrapper>();
    bool plain_ = false;

public:
    void SetPlain(bool plain);
    [[nodiscard]] bool IsPlain() const;
    void ToAnonymous();
    std::shared_ptr<ExtendInfoWrapper> operator->() const;
    [[nodiscard]] std::string ToStringForErrLog();
    [[nodiscard]] std::string ToStringForSucLog();
    [[nodiscard]] std::string ToString();
    [[nodiscard]] std::string ToJsonString();
};

class ExtResInfoParser {
public:
    static inline const int GEN_All_ERROR_INFO = 9999;
    static inline const int GEN_TIME_DUR_INFO = 9998;
    void TraverseErrInfo(ExtendResponseInfo &extResInfo, int errorCode);
    virtual void SetErrorInfo(const std::string &key, const std::string &value) = 0;
    virtual ~ExtResInfoParser() = default;

private:
    static std::string GetEpollTimeInfo(long timeStamp);
    void AddPeerInfo(ExtendResponseInfo &extResInfo);
    void AddSslCertificateFailInfo(ExtendResponseInfo &extResInfo);
    void AddSslConnectFailInfo(ExtendResponseInfo &extResInfo);
    void AddTimeOutInfo(ExtendResponseInfo &extResInfo);
    void AddDnsErrorInfo(ExtendResponseInfo &extResInfo);
    void AddContentLenInfo(ExtendResponseInfo &extResInfo);
    void AddEpollInfo(ExtendResponseInfo &extResInfo);
    void AddHttpProcessInfo(ExtendResponseInfo &extResInfo);
    void AddLastReqErrno(ExtendResponseInfo &extResInfo);
    void AddLastSendErrno(ExtendResponseInfo &extResInfo);
    void AddLastRecvErrno(ExtendResponseInfo &extResInfo);
    void AddSpeedAndSizeInfo(ExtendResponseInfo &extResInfo);
    void AddTcpInfo(ExtendResponseInfo &extResInfo);
    void AddSrcAndDstInfo(ExtendResponseInfo &extResInfo);
    void AddTcpConnInfo(ExtendResponseInfo &extResInfo);
    void AddSslConnErrno(ExtendResponseInfo &extResInfo);
    void AddTlsInfo(ExtendResponseInfo &extResInfo);
    void AddBasicInfo(ExtendResponseInfo &extResInfo);
    void AddTimeConsumingInfo(ExtendResponseInfo &extResInfo);
    void AddSslErrorInfo(ExtendResponseInfo &extResInfo);
    void AddAllErrInfo(ExtendResponseInfo &extResInfo);
protected:
    bool plain_ = false;
};

class ExtResInfoInnerParser : public ExtResInfoParser {
public:
    explicit ExtResInfoInnerParser(std::string &str) : extResInfoStr_(str) {}
    std::string &extResInfoStr_;

private:
    void SetErrorInfo(const std::string &key, const std::string &value) override;
};

class ExtResInfoJsonParser : public ExtResInfoParser {
public:
    explicit ExtResInfoJsonParser(nlohmann::json &jsonContents) : extResInfoJson_(jsonContents) {}
    nlohmann::json &extResInfoJson_;

private:
    void SetErrorInfo(const std::string &key, const std::string &value) override;
};

using ResponseCallbackWithInfo = std::function<void(const std::shared_ptr<Response> &response, uint32_t errCode,
                                                    std::optional<ExtendResponseInfo> info)>;

/*
 * export interface HttpInterceptor {
 *   intercept(context: HttpRequestContext, next: HttpHandler): Promise<Response>;
 * }
 * export interface HttpHandler {
 *   handle(context: HttpRequestContext): Promise<Response>;
 * }
 * */

class HttpHandler {
public:
    virtual void Handle(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) = 0;
    virtual ~HttpHandler() = default;
};

class HttpInterceptor {
public:
    virtual void Intercept(const std::shared_ptr<Request> &request, const std::shared_ptr<HttpHandler> &nextHandler,
                           const ResponseCallback &responseCallback) = 0;
    virtual ~HttpInterceptor() = default;
};

class HttpInterceptorBasedHandler : public HttpHandler {
public:
    HttpInterceptorBasedHandler() = delete;

    HttpInterceptorBasedHandler(std::shared_ptr<HttpInterceptor> interceptor, std::shared_ptr<HttpHandler> handler)
        : interceptor_(std::move(interceptor)), handler_(std::move(handler))
    {
    }
    ~HttpInterceptorBasedHandler() override = default;

    void Handle(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) override
    {
        if (interceptor_) {
            interceptor_->Intercept(request, handler_, responseCallback);
        }
    }

private:
    std::shared_ptr<HttpInterceptor> interceptor_;
    std::shared_ptr<HttpHandler> handler_;
};

class SyncHttpHandler {
public:
    [[nodiscard]] virtual std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request,
                                                           uint32_t &errCode) = 0;
    [[nodiscard]] virtual std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                           std::optional<ExtendResponseInfo> &info) = 0;
    virtual ~SyncHttpHandler() = default;
};

class SyncHttpInterceptor {
public:
    [[nodiscard]] virtual std::shared_ptr<Response> Intercept(const std::shared_ptr<Request> &request,
                                                              const std::shared_ptr<SyncHttpHandler> &nextHandler,
                                                              uint32_t &errCode) = 0;
    [[nodiscard]] virtual std::shared_ptr<Response> Intercept(const std::shared_ptr<Request> &request,
                                                              const std::shared_ptr<SyncHttpHandler> &nextHandler,
                                                              uint32_t &errCode,
                                                              std::optional<ExtendResponseInfo> &info) = 0;
    virtual ~SyncHttpInterceptor() = default;
};

class SyncHttpInterceptorBasedHandler : public SyncHttpHandler {
public:
    SyncHttpInterceptorBasedHandler() = delete;

    SyncHttpInterceptorBasedHandler(std::shared_ptr<SyncHttpInterceptor> interceptor,
                                    std::shared_ptr<SyncHttpHandler> handler)
        : interceptor_(std::move(interceptor)), handler_(std::move(handler))
    {
    }
    ~SyncHttpInterceptorBasedHandler() override = default;

    [[nodiscard]] std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request, uint32_t &errCode) override
    {
        if (interceptor_) {
            return interceptor_->Intercept(request, handler_, errCode);
        }
        return nullptr;
    }

    [[nodiscard]] std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                   std::optional<ExtendResponseInfo> &info) override
    {
        if (interceptor_) {
            return interceptor_->Intercept(request, handler_, errCode, info);
        }
        return nullptr;
    }

private:
    std::shared_ptr<SyncHttpInterceptor> interceptor_;
    std::shared_ptr<SyncHttpHandler> handler_;
};

/*
 * Here is some example class for Interceptor
 * */

class [[maybe_unused]] ExampleInterceptor : public HttpInterceptor {
public:
    void FetchFromCache(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback)
    {
        (void)request;
        (void)this;
        responseCallback(nullptr, 0);
    }

    void Intercept(const std::shared_ptr<Request> &request, const std::shared_ptr<HttpHandler> &nextHandler,
                   const ResponseCallback &responseCallback) override
    {
        auto callback = [request, nextHandler, responseCallback](const std::shared_ptr<Response> &response,
                                                                 uint32_t errCode) {
            if (response) {
                responseCallback(response, errCode);
                return;
            }
            nextHandler->Handle(request, responseCallback);
        };
        FetchFromCache(request, callback);
    }
};

class [[maybe_unused]] SyncExampleInterceptor : public SyncHttpInterceptor {
public:
    [[nodiscard]] std::shared_ptr<Response> FetchFromCache(const std::shared_ptr<Request> &request, uint32_t &errCode)
    {
        (void)request;
        (void)this;
        errCode = 0;
        return nullptr;
    }

    [[nodiscard]] std::shared_ptr<Response> FetchFromCache(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                           std::optional<ExtendResponseInfo> &info)
    {
        (void)request;
        (void)this;
        errCode = 0;
        info = std::nullopt;
        return nullptr;
    }

    [[nodiscard]] std::shared_ptr<Response> Intercept(const std::shared_ptr<Request> &request,
                                                      const std::shared_ptr<SyncHttpHandler> &nextHandler,
                                                      uint32_t &errCode) override
    {
        auto resp = FetchFromCache(request, errCode);
        if (resp) {
            return resp;
        }
        if (nextHandler) {
            return nextHandler->Handle(request, errCode);
        }
        return nullptr;
    }

    [[nodiscard]] std::shared_ptr<Response> Intercept(const std::shared_ptr<Request> &request,
                                                      const std::shared_ptr<SyncHttpHandler> &nextHandler,
                                                      uint32_t &errCode,
                                                      std::optional<ExtendResponseInfo> &info) override
    {
        auto resp = FetchFromCache(request, errCode, info);
        if (resp) {
            return resp;
        }
        if (nextHandler) {
            return nextHandler->Handle(request, errCode, info);
        }
        return nullptr;
    }
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_INTERCEPTOR_H
