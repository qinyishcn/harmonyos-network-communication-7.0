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

#ifndef REMOTE_COMMUNICATION_RESPONSE_H
#define REMOTE_COMMUNICATION_RESPONSE_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <unordered_map>
#include <utility>

#include "cellular_connection_callback.h"
#include "http_options.h"
#include "interceptor.h"
#include "url.h"
#include "network_profiler_utils.h"
#include "request.h"
#include "spinlock_mutex.h"

namespace OHOS::NetStackExt::Synchronization {
struct TimeoutTimer;
}

namespace OHOS::NetStackExt::Rcp {
class Request;

/*
 * export interface TimeInfo {
 *     // How long time it took to find IP address of a remote server
 *     nameLookupTime: number;
 *     // How long time it took to connect to a remote server
 *     connectTime: number;
 *     // How long time it took to get response from a remote server
 *     totalTime: number;
 * }
 */

// export type DebugEvent =
//  'text' | 'headerIn' | 'headerOut' | 'dataIn' | 'dataOut' | 'sslDataIn' | 'sslDataOut' | 'srcAddr' | 'dstAddr';
enum class DebugEvent {
    TEXT,
    HEADER_IN,
    HEADER_OUT,
    DATA_IN,
    DATA_OUT,
    SSL_DATA_IN,
    SSL_DATA_OUT,
    SRC_ADDR,
    DST_ADDR,
    REDIRECT_COUNT,
};

struct DebugInfo {
    DebugEvent type = DebugEvent::TEXT;
    std::string data;
};

/*
 * export interface Response {
 *     // The request initiated this response
 *     request: Request;
 *     // HTTP Response headers
 *     headers: Map<string, string>;
 *     // HTTP response body
 *     body: Buffer;
 *     // HTTP response status code
 *     statusCode: number;
 *     // Debug/network events collected during related HTTP request processing
 *     debugInfo: { type: DebugEvent; data: Buffer }[];
 *     // Time parameters of related HTTP request processing
 *     timeInfo: TimeInfo;
 * }
 */

enum class StatusCode : int64_t {
    NONE = 0,
    OK = 200,
    CREATED,
    ACCEPTED,
    NOT_AUTHORITATIVE,
    NO_CONTENT,
    RESET,
    PARTIAL,
    MULT_CHOICE = 300,
    MOVED_PERM,
    MOVED_TEMP,
    SEE_OTHER,
    NOT_MODIFIED,
    USE_PROXY,
    BAD_REQUEST = 400,
    UNAUTHORIZED,
    PAYMENT_REQUIRED,
    FORBIDDEN,
    NOT_FOUND,
    BAD_METHOD,
    NOT_ACCEPTABLE,
    PROXY_AUTH,
    CLIENT_TIMEOUT,
    CONFLICT,
    GONE,
    LENGTH_REQUIRED,
    PRECON_FAILED,
    ENTITY_TOO_LARGE,
    REQ_TOO_LONG,
    UNSUPPORTED_TYPE,
    INTERNAL_ERROR = 500,
    NOT_IMPLEMENTED,
    BAD_GATEWAY,
    UNAVAILABLE,
    GATEWAY_TIMEOUT,
    VERSION,
};

struct ResponseBody {
    std::string data;
};

class CurlResponseParser;
class CurlRequestParser;
class CurlRequestProxy;
struct ResponseNapiParser;
class HttpSession;
class CurlRequestParser;
class NetworkProfilerUtils;
struct CurlMultipartFormContent;
struct CurlGetDataCallbackContent;
class EpollRequestHandler;
class FromCallbackRequestBodyProvider;
class ResponseBodyRecorder;
class ToMemoryResponseBodyRecorder;
class ProgressReporter;
class ResponseHeadersHandler;

class Response : public std::enable_shared_from_this<Response> {
public:
    friend class CurlResponseParser;
    friend class CurlRequestParser;
    friend struct CurlMultipartFormContent;
    friend struct CurlGetDataCallbackContent;
    friend class FromCallbackRequestBodyProvider;
    friend class ToMemoryResponseBodyRecorder;
    friend class ToCallbackResponseBodyRecorder;
    friend class ToSimpleCallbackResponseBodyRecorder;
    friend class CurlRequestProxy;
    friend struct ResponseNapiParser;
    friend class HttpSession;
    friend class CurlRequestParser;
    friend class EpollMultiDriver;
    friend class EpollRequestHandler;

    Response(const Response &) = delete;
    Response(Response &&) = delete;
    Response &operator=(const Response &) = delete;
    Response &operator=(Response &&) = delete;

    [[nodiscard]] static std::function<void()> MakeExitCallback(const std::shared_ptr<Response> &response);
    static void Callback(const std::shared_ptr<Response> &response, uint32_t errCode);

    explicit Response(std::shared_ptr<Request> request);
    ~Response();
    [[nodiscard]] std::shared_ptr<Request> GetRequest() const;
    [[nodiscard]] std::string GetEffectiveUrl() const;
    [[nodiscard]] std::string GetIpAddress() const;
    [[nodiscard]] std::string GetHttpVersion() const;
    [[nodiscard]] std::string GetReasonPhrase() const;
    [[nodiscard]] StatusCode GetStatusCode() const;
    [[nodiscard]] std::shared_ptr<Headers> GetHeaders() const;
    [[nodiscard]] std::shared_ptr<Headers> GetEffectiveHeaders() const;
    /*
     * Body is large, so return reference, to avoid coping.
     * */
    [[nodiscard]] const ResponseBody &GetBody() const;
    [[nodiscard]] std::vector<DebugInfo> GetDebugInfo() const;
    [[nodiscard]] std::optional<TimeInfo> GetTimeInfo() const;
    [[nodiscard]] std::list<ResponseCookies> GetCookie() const;
    [[nodiscard]] ExtendResponseInfo GetExtendResponseInfo() const;

#ifndef NODE_RCP
    void HandleResponseWithCellular(CellularNetconnCallback::CallbackWithCellular callback);
    int32_t HandleResponseWithBatterCellular(CellularNetconnCallback::CallbackWithCellular callback);
#endif
private:
    void ClearRecorderAndProvider();
    void UpdateTimeoutTimer();
    void AppendRawHeader(const void *data, size_t length);
    void AppendBody(const void *data, size_t length);
    void SetResponseCallback(const ResponseCallback &responseCallback);
    void AppendDebugInfo(const DebugInfo &infoToAppend);
    void AppendTraceEvent(const std::string &infoToAppend);
    void OnCancel();
    void SetSessionType(bool isDefaulSession);
    bool FromDefaultSession();

    /*
     * Request is large, use ptr.
     * */
    std::shared_ptr<Request> request_;
    Url effectiveUrl_;
    StatusCode statusCode_ = StatusCode::NONE;
    std::shared_ptr<Headers> headers_;
    ResponseBody body_;
    std::mutex debugInfoAccessMutex_;
    std::vector<DebugInfo> debugInfo_;
    std::optional<TimeInfo> timeInfo_;
    std::list<ResponseCookies> cookies_;
    ResponseCallback responseCallback_;
    std::string httpVersion_ = "unknown";
    std::string reasonPhrase_;
    std::shared_ptr<Synchronization::TimeoutTimer> timeoutTimer_;
    std::string ip_;
    std::unique_ptr<NetworkProfilerUtils> networkProfilerUtils_;
    ExtendResponseInfo rcpExtendResponseInfo_;
    std::unique_ptr<ProgressReporter> progressReporter_;
    std::unique_ptr<ResponseHeadersHandler> headersHandler_;
    /*
     * These are inner data in this class, will not be exposed to caller.
     * */
    std::string rawHeader_;
    uint32_t errCode_ = 0;
#ifndef NODE_RCP
    sptr<CellularNetconnCallback> netconnCallback_;
#endif
    /*
     * To keep the object when fetch
     * */
    std::any dnsRule_;
    std::any headerList_;
    std::any multipartData_;
    std::any lowLevelHttpLibPointer_;
    std::vector<std::shared_ptr<FromCallbackRequestBodyProvider>> requestBodyProviders_;
    std::shared_ptr<ResponseBodyRecorder> bodyRecorder_;
    std::shared_ptr<EpollRequestHandler> myHandler_;
    bool shouldUseDefaultProxy_ = true;
    std::string srcAddr_;
    std::string dstAddr_;
    bool isDefaultSession_ = false;
};

class ResponseParser {
public:
    [[nodiscard]] virtual uint32_t Parse(const std::shared_ptr<Response> &response, std::any data) = 0;
    virtual ~ResponseParser() = default;
};

class NetworkErrorBuilder {
public:
    struct Error {
        std::string errorPrefix;
        std::string error;
    };

    static constexpr double WEAK_NET_BOUNDARY = 0.4;
    static constexpr uint64_t DEAD_STREAM_BOUNDARY_S = 300;

    static constexpr const char *NETWORK_ERROR = "NetworkError-";
    static constexpr const char *DEVICE_ERROR = "DeviceError-";
    static constexpr const char *TCPIP_ERROR = "TcpIpError-";

    static constexpr const char *NETWORK_ERROR_STREAM_NO_NET = "streamNoNet";
    static constexpr const char *NETWORK_ERROR_REQ_NO_NET = "reqNoNet";
    static constexpr const char *NETWORK_ERROR_RESP_NO_NET = "respNoNet";

    static constexpr const char *NETWORK_ERROR_STREAM_INVALID_NET_TYPE = "streamInvalidNetType";
    static constexpr const char *NETWORK_ERROR_REQ_INVALID_NET_TYPE = "reqInvalidNetType";
    static constexpr const char *NETWORK_ERROR_RESP_INVALID_NET_TYPE = "respInvalidNetType";

    static constexpr const char *NETWORK_ERROR_STREAM_EMPTY_IP = "streamEmptyIP";
    static constexpr const char *NETWORK_ERROR_REQ_EMPTY_IP = "reqEmptyIP";
    static constexpr const char *NETWORK_ERROR_RESP_EMPTY_IP = "respEmptyIP";

    static constexpr const char *NETWORK_ERROR_STREAM_EMPTY_ROUTE = "streamEmptyRoute";
    static constexpr const char *NETWORK_ERROR_REQ_EMPTY_ROUTE = "reqEmptyRoute";
    static constexpr const char *NETWORK_ERROR_RESP_EMPTY_ROUTE = "respEmptyRoute";

    static constexpr const char *NETWORK_ERROR_STREAM_EMPTY_DNS = "streamEmptyDnsServer";
    static constexpr const char *NETWORK_ERROR_REQ_EMPTY_DNS = "reqEmptyDnsServer";
    static constexpr const char *NETWORK_ERROR_RESP_EMPTY_DNS = "respEmptyDnsServer";

    static constexpr const char *NETWORK_ERROR_STREAM_NO_IFACE = "streamNoIface";
    static constexpr const char *NETWORK_ERROR_REQ_NO_IFACE = "reqNoIface";
    static constexpr const char *NETWORK_ERROR_RESP_NO_IFACE = "respNoIface";

    static constexpr const char *NETWORK_ERROR_STREAM_NET_PORTAL = "streamNetPortal";
    static constexpr const char *NETWORK_ERROR_REQ_NET_PORTAL = "reqNetPortal";
    static constexpr const char *NETWORK_ERROR_RESP_NET_PORTAL = "respNetPortal";

    static constexpr const char *NETWORK_ERROR_STREAM_CAN_NOT_ONLINE = "streamCanNotOnline";
    static constexpr const char *NETWORK_ERROR_REQ_CAN_NOT_ONLINE = "reqCanNotOnline";
    static constexpr const char *NETWORK_ERROR_RESP_CAN_NOT_ONLINE = "respCanNotOnline";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_NET_ID_CHANGE = "streamReqNetIdChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_NET_ID_CHANGE = "streamRespNetIdChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_NET_ID_CHANGE = "reqRespNetIdChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_NET_TYPE_CHANGE = "streamReqNetTypeChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_NET_TYPE_CHANGE = "streamRespNetTypeChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_NET_TYPE_CHANGE = "reqRespNetTypeChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_IP_CHANGE = "streamReqIPChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_IP_CHANGE = "streamRespIPChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_IP_CHANGE = "reqRespIPChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_ROUTE_CHANGE = "streamReqRouteChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_ROUTE_CHANGE = "streamRespRouteChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_ROUTE_CHANGE = "reqRespRouteChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_IFACE_CHANGE = "streamReqIfaceChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_IFACE_CHANGE = "streamRespIfaceChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_IFACE_CHANGE = "reqRespIfaceChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_IDENT_CHANGE = "streamReqIdentChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_IDENT_CHANGE = "streamRespIdentChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_IDENT_CHANGE = "reqRespIdentChange";

    static constexpr const char *NETWORK_ERROR_STREAM_REQ_DNS_SERVER_CHANGE = "streamReqDnsServerChange";
    static constexpr const char *NETWORK_ERROR_STREAM_RESP_DNS_SERVER_CHANGE = "streamRespDnsServerChange";
    static constexpr const char *NETWORK_ERROR_REQ_RESP_DNS_SERVER_CHANGE = "reqRespDnsServerChange";

    static constexpr const char *NETWORK_ERROR_SRC_STREAM_IP_CHANGE = "srcIpNotEqualStreamNet";
    static constexpr const char *NETWORK_ERROR_SRC_REQ_IP_CHANGE = "srcIpNotEqualReqNet";
    static constexpr const char *NETWORK_ERROR_SRC_RESP_IP_CHANGE = "srcIpNotEqualRespNet";

    static constexpr const char *NETWORK_ERROR_DNS_TIMEOUT = "dnsServerReturnNothing";

    static constexpr const char *NETWORK_ERROR_NO_TRY_V4 = "noTryIPv4";
    static constexpr const char *NETWORK_ERROR_TCP_TIMEOUT = "weakNetTcpTimeout";

    static constexpr const char *NETWORK_ERROR_TLS_TIMEOUT = "weakNetTlsTimeout";

    static constexpr const char *NETWORK_ERROR_DEAD_STREAM = "maybeDeadStream";

    static constexpr const char *NETWORK_ERROR_NO_DATA_OUT = "weakNetSendFail";
    static constexpr const char *NETWORK_ERROR_NO_DATA_IN = "weakNetRecvFail";
    static constexpr const char *NETWORK_ERROR_SEND_TIMEOUT = "weakNetSendTimeout";
    static constexpr const char *NETWORK_ERROR_RECV_TIMEOUT = "weakNetRecvTimeout";

    explicit NetworkErrorBuilder(const ExtendResponseInfo &info, int32_t appNetId) : info_(info), appNetId_(appNetId) {}
    void BuildError();
    [[nodiscard]] const Error &GetError() const;

private:
    /**
     * @brief This class is used to build a error which is happened on single network.
     * @note To see the details, please turn to the comments on implementation of function BuildError.
     */
    class SingleNetStateNetworkErrorBuilder {
    public:
        explicit SingleNetStateNetworkErrorBuilder(const ExtendResponseInfo &info) : info_(info) {}
        void BuildError();
        [[nodiscard]] const Error &GetError() const;

    private:
        SingleNetStateNetworkErrorBuilder &JudgeStreamNetId();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetId();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetId();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetType();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetType();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetType();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetIp();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetIp();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetIp();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetRoute();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetRoute();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetRoute();

        // here should judge error is 6
        SingleNetStateNetworkErrorBuilder &JudgeStreamNetDns();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetDns();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetDns();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetIface();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetIface();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetIface();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetPortal();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetPortal();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetPortal();

        SingleNetStateNetworkErrorBuilder &JudgeStreamNetCanNotOnline();
        SingleNetStateNetworkErrorBuilder &JudgeRequestNetCanNotOnline();
        SingleNetStateNetworkErrorBuilder &JudgeResponseNetCanNotOnline();

        Error error_{
            .errorPrefix = NETWORK_ERROR,
        };
        const ExtendResponseInfo &info_;
    };

    /**
     * @brief This class is used to build a error which is happened when default network is changed.
     * @note To see the details, please turn to the comments on implementation of function BuildError.
     */
    class NetChangeNetworkErrorBuilder {
    public:
        explicit NetChangeNetworkErrorBuilder(const ExtendResponseInfo &info) : info_(info) {}
        void BuildError();
        [[nodiscard]] const Error &GetError() const;

    private:
        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetId();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetId();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetId();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetType();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetType();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetType();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetIp();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetIp();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetIp();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetRoute();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetRoute();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetRoute();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetIface();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetIface();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetIface();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetIdent();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetIdent();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetIdent();

        NetChangeNetworkErrorBuilder &JudgeStreamRequestNetDns();
        NetChangeNetworkErrorBuilder &JudgeStreamResponseNetDns();
        NetChangeNetworkErrorBuilder &JudgeRequestResponseNetDns();

        Error error_{
            .errorPrefix = NETWORK_ERROR,
        };
        const ExtendResponseInfo &info_;
    };

    /**
     * @brief This class is used to build a error which is happened when addresses is changed after stream create.
     * @note To see the details, please turn to the comments on implementation of function BuildError.
     */
    class SrcIpNetworkErrorBuilder {
    public:
        explicit SrcIpNetworkErrorBuilder(const ExtendResponseInfo &info) : info_(info) {}
        void BuildError();
        [[nodiscard]] const Error &GetError() const;

    private:
        SrcIpNetworkErrorBuilder &JudgeSrcStreamNetIp();
        SrcIpNetworkErrorBuilder &JudgeSrcRequestNetIp();
        SrcIpNetworkErrorBuilder &JudgeSrcResponseNetIp();

        Error error_{
            .errorPrefix = NETWORK_ERROR,
        };
        const ExtendResponseInfo &info_;
    };

    /**
     * @brief This class is used to build a timeout error which is happened when network is slow or dead stream occur.
     * @note To see the details, please turn to the comments on implementation of function BuildError.
     */
    class WeakNetworkErrorBuilder {
    public:
        explicit WeakNetworkErrorBuilder(const ExtendResponseInfo &info) : info_(info) {}
        void BuildError();
        [[nodiscard]] const Error &GetError() const;

    private:
        WeakNetworkErrorBuilder &JudgeDnsTimeout();
        WeakNetworkErrorBuilder &JudgeTcpTimeout();
        WeakNetworkErrorBuilder &JudgeTlsTimeout();
        WeakNetworkErrorBuilder &JudgeDeadStream();
        WeakNetworkErrorBuilder &JudgeOsOut();
        WeakNetworkErrorBuilder &JudgeOsIn();
        WeakNetworkErrorBuilder &JudgeOsOutFromRequest();
        WeakNetworkErrorBuilder &JudgeResponseFromOsIn();

        Error error_{
            .errorPrefix = NETWORK_ERROR,
        };
        const ExtendResponseInfo &info_;
    };

    NetworkErrorBuilder &JudgeSingleNetState();
    NetworkErrorBuilder &JudgeNetChange();
    NetworkErrorBuilder &JudgeSrcIp();
    NetworkErrorBuilder &JudgeWeakNet();

    Error error_{
        .errorPrefix = NETWORK_ERROR,
    };
    const ExtendResponseInfo &info_;
    int32_t appNetId_ = 0;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_RESPONSE_H
