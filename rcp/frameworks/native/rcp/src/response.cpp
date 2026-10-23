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

#include <bitset>
#include <sys/epoll.h>

#include "curl/curl.h"
#include "net_conn_client.h"
#include "rcp_dfx.h"
#include "rcp_native_log.h"
#include "rcp/curl/curl_response_parser.h"
#include "rcp/curl/from_callback_request_body_provider.h"
#include "rcp/curl/response_body_recorder.h"
#include "rcp/interceptor.h"
#include "rcp/request.h"
#include "rcp/response.h"
#include "rcp/ssl_utils.h"
#include "rcp/vpn_network_listener.h"
#include "timeout_timer.h"
#include "rcp/curl/progress_reporter.h"
#include "rcp/curl/response_headers_handler.h"

#define SINGLE_NETERROR_BUILDER NetworkErrorBuilder::SingleNetStateNetworkErrorBuilder
#define CHANGE_NETERROR_BUILDER NetworkErrorBuilder::NetChangeNetworkErrorBuilder
#define SRCIP_NETERROR_BUILDER NetworkErrorBuilder::SrcIpNetworkErrorBuilder
#define WEAK_NETERROR_BUILDER NetworkErrorBuilder::WeakNetworkErrorBuilder

namespace OHOS::NetStackExt::Rcp {
Response::Response(std::shared_ptr<Request> request) : request_(std::move(request))
{
    networkProfilerUtils_ = std::make_unique<NetworkProfilerUtils>();
    if (request_) {
        rcpExtendResponseInfo_->cfgConnectMs = request_->configuration_.transferConfiguration.timeout.connectMs;
        rcpExtendResponseInfo_->cfgTransferMs = request_->configuration_.transferConfiguration.timeout.transferMs;
        progressReporter_ = std::make_unique<ProgressReporter>(
            request_->configuration_.tracingConfiguration.httpEventsHandler, request_->method_, request_->content_);
        rcpExtendResponseInfo_.SetPlain(request_->configuration_.tracingConfiguration.plaintextInException);
    } else {
        progressReporter_ = std::make_unique<ProgressReporter>();
    }
    headersHandler_ = std::make_unique<ResponseHeadersHandler>();
}

Response::~Response()
{
    RCP_LOGD("~Response in");
#ifndef NODE_RCP
    if (netconnCallback_ != nullptr) {
        RCP_LOGD("~Response UnregisterNetConnCallback");
        DfxUtils::CallNetManagerFunctionSync(
            [this]() -> int32_t {
                return NetManagerStandard::NetConnClient::GetInstance().UnregisterNetConnCallback(netconnCallback_);
            },
            "RCP_ReleaseCellular", DfxUtils::NetManagerFunctions::CELLULAR_UNREGISTER_NET_CONN_CALLBACK);
        netconnCallback_ = nullptr;
    }
    if (lowLevelHttpLibPointer_.has_value() && lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(lowLevelHttpLibPointer_);
        if (curl) {
            curl_easy_cleanup(curl);
        }
    }
#endif
}

void Response::ClearRecorderAndProvider()
{
    bodyRecorder_.reset();
    requestBodyProviders_.clear();
}

std::shared_ptr<Request> Response::GetRequest() const
{
    return request_;
}

std::shared_ptr<Headers> Response::GetHeaders() const
{
    return headers_;
}

std::shared_ptr<Headers> Response::GetEffectiveHeaders() const
{
    return headersHandler_->GetHeaders();
}

const ResponseBody &Response::GetBody() const
{
    return body_;
}

std::list<ResponseCookies> Response::GetCookie() const
{
    return cookies_;
}

std::string Response::GetHttpVersion() const
{
    return httpVersion_;
}

std::string Response::GetReasonPhrase() const
{
    return reasonPhrase_;
}

std::string Response::GetEffectiveUrl() const
{
    return effectiveUrl_;
}

std::string Response::GetIpAddress() const
{
    return ip_;
}

StatusCode Response::GetStatusCode() const
{
    return statusCode_;
}

std::vector<DebugInfo> Response::GetDebugInfo() const
{
    return debugInfo_;
}

std::optional<TimeInfo> Response::GetTimeInfo() const
{
    return timeInfo_;
}

ExtendResponseInfo Response::GetExtendResponseInfo() const
{
    return rcpExtendResponseInfo_;
}

void Response::AppendRawHeader(const void *data, size_t length)
{
    rawHeader_.append(reinterpret_cast<const char *>(data), length);
}

void Response::AppendBody(const void *data, size_t length)
{
    body_.data.append(reinterpret_cast<const char *>(data), length);
}

void Response::SetResponseCallback(const ResponseCallback &responseCallback)
{
    responseCallback_ = responseCallback;
}

void Response::SetSessionType(const bool isDefaulSession)
{
    isDefaultSession_ = isDefaulSession;
}

bool Response::FromDefaultSession()
{
    return isDefaultSession_;
}

void Response::UpdateTimeoutTimer()
{
    if (timeoutTimer_ && request_ && request_->IsValidTimeout()) {
        timeoutTimer_->ResetEvent();
        timeoutTimer_->SetTimeoutMs(request_->configuration_.transferConfiguration.timeout.inactivityMs.value());
    }
}

void Response::AppendDebugInfo(const DebugInfo &infoToAppend)
{
    std::lock_guard lock(debugInfoAccessMutex_);
    debugInfo_.emplace_back(infoToAppend);
}

void Response::AppendTraceEvent(const std::string &infoToAppend)
{
    std::lock_guard lock(debugInfoAccessMutex_);
    DebugInfo debugInfo{DebugEvent::TEXT, "[[RCP]]: " + infoToAppend + "\n"};
    debugInfo_.emplace_back(debugInfo);
}

void Response::OnCancel()
{
    for (auto &bodyProvider : requestBodyProviders_) {
        bodyProvider->OnCancel();
    }
    auto temp = CommonUtils::AtomicLoadShared(bodyRecorder_);
    if (temp) {
        temp->OnCancel();
    } else {
        RCP_LOGE("OnCancel null");
    }
}

std::function<void()> Response::MakeExitCallback(const std::shared_ptr<Response> &response)
{
    return [response]() {
        if (response) {
            response->ClearRecorderAndProvider();
        }
    };
}

void ExtResInfoParser::AddDnsErrorInfo(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->dnsSockErr) {
        SetErrorInfo("dnsSockE", std::to_string(extResInfo->dnsSockErr));
    }
    if (extResInfo->dnsCloseErr) {
        SetErrorInfo("dnsCloseE", std::to_string(extResInfo->dnsCloseErr));
    }
    if (extResInfo->dnsConnErr) {
        SetErrorInfo("dnsConnE", std::to_string(extResInfo->dnsConnErr));
    }
    if (extResInfo->dnsRecvErr) {
        SetErrorInfo("dnsRecvE", std::to_string(extResInfo->dnsRecvErr));
    }
    if (extResInfo->dnsSendErr) {
        SetErrorInfo("dnsSendE", std::to_string(extResInfo->dnsSendErr));
    }
    auto tryConnectDnsServersStr = CommonUtils::CombineStringsAnonymous(extResInfo->tryConnectDnsServers, ",", plain_);
    auto connectedDnsServersStr = CommonUtils::CombineStrings(extResInfo->connectedDnsServers, ",");
    auto receivedDnsServersStr = CommonUtils::CombineStringsAnonymous(extResInfo->receivedDnsServers, ",", plain_);
    if (!tryConnectDnsServersStr.empty()) {
        SetErrorInfo("tryDns", tryConnectDnsServersStr);
    }
    if (!connectedDnsServersStr.empty()) {
        SetErrorInfo("connDns", connectedDnsServersStr);
    }
    if (!receivedDnsServersStr.empty()) {
        SetErrorInfo("recvDns", receivedDnsServersStr);
    }
    SetErrorInfo("dnsStatus", std::to_string(extResInfo->dnsStatus));
}

void ExtResInfoParser::AddSpeedAndSizeInfo(ExtendResponseInfo &extResInfo)
{
    SetErrorInfo("dlSpeed", std::to_string(extResInfo->dlSpeed));
    SetErrorInfo("ulSpeed", std::to_string(extResInfo->ulSpeed));
    SetErrorInfo("dlSz", std::to_string(extResInfo->dlSize));
    SetErrorInfo("ulSz", std::to_string(extResInfo->ulSize));
}

void ExtResInfoParser::AddSrcAndDstInfo(ExtendResponseInfo &extResInfo)
{
    if (!extResInfo->srcAddr.empty()) {
        SetErrorInfo("srcAddr", CommonUtils::ToAnonymousIp(extResInfo->srcAddr, plain_));
    }
    if (extResInfo->srcPort) {
        SetErrorInfo("srcPort", std::to_string(extResInfo->srcPort));
    }
    if (!extResInfo->dstAddr.empty()) {
        SetErrorInfo("dstAddr", CommonUtils::ToAnonymousIp(extResInfo->dstAddr, plain_));
    }
    if (extResInfo->dstPort) {
        SetErrorInfo("dstPort", std::to_string(extResInfo->dstPort));
    }
    if (extResInfo->sock) {
        SetErrorInfo("sock", std::to_string(extResInfo->sock));
    }
}

void ExtResInfoParser::AddTcpInfo(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->reused) {
        SetErrorInfo("reused", "1");
    } else {
        SetErrorInfo("reused", "0");
    }
    if (extResInfo->sockType != -1) {
        SetErrorInfo("sockType", CommonUtils::ConvertSockType(extResInfo->sockType));
    }
    SetErrorInfo("cfgConnectMs", std::to_string(extResInfo->cfgConnectMs));
    SetErrorInfo("cfgTransferMs", std::to_string(extResInfo->cfgTransferMs));
}

void ExtResInfoParser::AddContentLenInfo(ExtendResponseInfo &extResInfo)
{
    if (!extResInfo->requestContentLength.empty()) {
        auto reqLenStr = CommonUtils::CombineStrings(extResInfo->requestContentLength, "-");
        SetErrorInfo("reqLen", reqLenStr);
    } else {
        SetErrorInfo("reqLen", "no header sent");
    }
    if (!extResInfo->responseContentLength.empty()) {
        auto reqLenStr = CommonUtils::CombineStrings(extResInfo->responseContentLength, "-");
        SetErrorInfo("respLen", reqLenStr);
    } else {
        SetErrorInfo("respLen", "no header recv");
    }
}

std::string ExtResInfoParser::GetEpollTimeInfo(long timeStamp)
{
    std::string timeInfo;
    auto tick = static_cast<time_t>(timeStamp / MSEC_BOUNDARY);
    auto localTime = std::localtime(&tick);
    if (localTime) {
        timeInfo.append(std::to_string(localTime->tm_hour))
            .append(":")
            .append(std::to_string(localTime->tm_min))
            .append(":")
            .append(std::to_string(localTime->tm_sec))
            .append(".")
            .append(std::to_string(timeStamp % MSEC_BOUNDARY));
        return timeInfo;
    }
    return timeInfo;
}

void ExtResInfoParser::AddEpollInfo(ExtendResponseInfo &extResInfo)
{
    SetErrorInfo("lastSslRecvSz", std::to_string(extResInfo->lastSslRecvSize));
    SetErrorInfo("lastSslSendSz", std::to_string(extResInfo->lastSslSendSize));
    SetErrorInfo("totalSslRecvSz", std::to_string(extResInfo->totalSslRecvSize));
    SetErrorInfo("totalSslSendSz", std::to_string(extResInfo->totalSslSendSize));
    SetErrorInfo("lastEpollAct", std::to_string(extResInfo->lastEpollAction));
    SetErrorInfo("headerOutSz", std::to_string(extResInfo->headerOutSize));
    SetErrorInfo("headerInSz", std::to_string(extResInfo->headerInSize));
}

void ExtResInfoParser::AddHttpProcessInfo(ExtendResponseInfo &extResInfo)
{
    std::bitset<MAX_BIT_NUM> httpPhaseBits(extResInfo->httpPhase);
    SetErrorInfo("httpPhase", httpPhaseBits.to_string());
}

void ExtResInfoParser::AddTcpConnInfo(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->tcpConnectErrno) {
        SetErrorInfo("tcpConnE", std::to_string(extResInfo->tcpConnectErrno));
    }
    SetErrorInfo("tryConnV4", std::to_string(extResInfo->tryConnectIpv4));
    SetErrorInfo("tryConnV6", std::to_string(extResInfo->tryConnectIpv6));
    SetErrorInfo("tryConnIp", CommonUtils::CombineStringsAnonymous(extResInfo->tryConnectIp, "|", plain_));
    SetErrorInfo("tryConnPort", CommonUtils::CombineStrings(extResInfo->tryConnectPort, "|"));
}

void ExtResInfoParser::AddSslConnErrno(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->sslConnectErrno) {
        SetErrorInfo("sslConnE", std::to_string(extResInfo->sslConnectErrno));
    }
}

void ExtResInfoParser::AddLastSendErrno(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->lastSendErrno) {
        SetErrorInfo("lstSendE", std::to_string(extResInfo->lastSendErrno));
    }
}

void ExtResInfoParser::AddLastRecvErrno(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->lastRecvErrno) {
        SetErrorInfo("lastRecvE", std::to_string(extResInfo->lastRecvErrno));
    }
}

void ExtResInfoParser::AddLastReqErrno(ExtendResponseInfo &extResInfo)
{
    if (!extResInfo->lastSslRecvErr.empty()) {
        SetErrorInfo("lastSslRecvE", extResInfo->lastSslRecvErr);
    }
    if (!extResInfo->lastSslRendErr.empty()) {
        SetErrorInfo("lastSslRendE", extResInfo->lastSslRendErr);
    }
    AddLastRecvErrno(extResInfo);
    AddLastSendErrno(extResInfo);
}

void ExtResInfoParser::AddTimeOutInfo(ExtendResponseInfo &extResInfo)
{
    AddDnsErrorInfo(extResInfo);
    AddTcpConnInfo(extResInfo);
    AddSslConnErrno(extResInfo);
    AddSpeedAndSizeInfo(extResInfo);
    AddTcpInfo(extResInfo);
    AddContentLenInfo(extResInfo);
    AddEpollInfo(extResInfo);
    AddLastReqErrno(extResInfo);
}

void ExtResInfoParser::AddTlsInfo(ExtendResponseInfo &extResInfo)
{
    if (extResInfo->minTlsVersion >= 0) {
        auto minTlsVersionStr = ConvertTlsVersionToString(extResInfo->minTlsVersion);
        SetErrorInfo("minTlsVersion", minTlsVersionStr);
    }
    if (extResInfo->maxTlsVersion >= 0) {
        auto maxTlsVersionStr = ConvertTlsVersionToString(extResInfo->maxTlsVersion);
        SetErrorInfo("maxTlsVersion", maxTlsVersionStr);
    }
}

void ExtResInfoParser::AddSslConnectFailInfo(ExtendResponseInfo &extResInfo)
{
    AddSslConnErrno(extResInfo);
    AddSslErrorInfo(extResInfo);
    AddTlsInfo(extResInfo);
}

void ExtResInfoParser::AddSslErrorInfo(ExtendResponseInfo &extResInfo)
{
    if (!extResInfo->sslErr.empty()) {
        SetErrorInfo("sslErr", extResInfo->sslErr);
    }
}

void ExtResInfoParser::AddSslCertificateFailInfo(ExtendResponseInfo &extResInfo)
{
    AddSslErrorInfo(extResInfo);
    if (extResInfo->selfDefinedRemoteVerify) {
        SetErrorInfo("caFun", "true");
    } else {
        SetErrorInfo("tstGlbUsr", std::to_string(extResInfo->trustGlobalUsr));
        SetErrorInfo("tstCurUsr", std::to_string(extResInfo->trustCurrentUsr));
        SetErrorInfo("selfCaPath", std::to_string(extResInfo->selfDefinedCaPath));
        SetErrorInfo("selfCaFile", std::to_string(extResInfo->selfDefinedCaFile));
        SetErrorInfo("selfCaBlob", std::to_string(extResInfo->selfDefinedCaBlob));
    }
    auto issuers = CommonUtils::CombineStrings(extResInfo->certIssuerNames, ",");
    if (!issuers.empty()) {
        SetErrorInfo("issuers", issuers);
    }
}

void ExtResInfoParser::AddTimeConsumingInfo(ExtendResponseInfo &extResInfo)
{
    static const int precision = 2;
    SetErrorInfo("dnsDur", CommonUtils::DoubleToString(extResInfo->dnsDur, precision));
    SetErrorInfo("tcpDur", CommonUtils::DoubleToString(extResInfo->connectDur, precision));
    SetErrorInfo("tlsDur", CommonUtils::DoubleToString(extResInfo->tlsDur, precision));
    SetErrorInfo("sndDur", CommonUtils::DoubleToString(extResInfo->sendDur, precision));
    SetErrorInfo("rcvDur", CommonUtils::DoubleToString(extResInfo->startTransDur, precision));
    SetErrorInfo("totDur", CommonUtils::DoubleToString(extResInfo->totalDur, precision));
    SetErrorInfo("redDur", CommonUtils::DoubleToString(extResInfo->redirectDur, precision));
}

void ExtResInfoParser::AddBasicInfo(ExtendResponseInfo &extResInfo)
{
    int32_t appNetId = 0;
    if (VpnNetworkListener::IsVpnEnabled()) {
        SetErrorInfo("vpnEnabled", "1");
    }
    // Ignore the return value, because if error happened, appNetId is zero.
    // This function return a global number, will not cross process, so call it directly.
    DfxUtils::CallNetManagerFunctionSync(
        [&appNetId]() -> int32_t { return NetManagerStandard::NetConnClient::GetInstance().GetAppNet(appNetId); },
        "RCP_GetAppNet", DfxUtils::NetManagerFunctions::GET_APP_NET);
    if (appNetId != 0) {
        SetErrorInfo("appNetId", std::to_string(appNetId));
    }
    NetworkErrorBuilder builder(extResInfo, appNetId);
    builder.BuildError();
    const auto &error = builder.GetError();
    if (!error.error.empty()) {
        SetErrorInfo(error.errorPrefix, error.error);
    }
    AddHttpProcessInfo(extResInfo);
    AddTimeConsumingInfo(extResInfo);
    if (extResInfo->osErr) {
        SetErrorInfo("osErr", std::to_string(extResInfo->osErr));
    } else if (errno) {
        SetErrorInfo("osErr", std::to_string(errno));
    }
    SetErrorInfo("sptIP6", std::to_string(extResInfo->supportIPv6));
    SetErrorInfo("proxyType", extResInfo->proxyType);
    SetErrorInfo("uptProxyMs", std::to_string(extResInfo->proxyUpdateTimeMs));
    SetErrorInfo("proxyCode", std::to_string(extResInfo->proxyStatusCode));
    if (extResInfo->proxyError) {
        SetErrorInfo("proxyErr", std::to_string(extResInfo->proxyError));
    }
    if (extResInfo->peer != extResInfo->dstAddr) {
        AddPeerInfo(extResInfo);
    }
    SetErrorInfo("lastOsIn",
                 extResInfo->lastOsPollinTimeUs == 0 ? "never" : GetEpollTimeInfo(extResInfo->lastOsPollinTimeUs));

    SetErrorInfo("lastOsOut",
                 extResInfo->lastOsPolloutTimeUs == 0 ? "never" : GetEpollTimeInfo(extResInfo->lastOsPolloutTimeUs));

    AddSrcAndDstInfo(extResInfo);
    if (!extResInfo->dnsRuleValidate.empty()) {
        SetErrorInfo("dnsRuleValidate", CommonUtils::CombineStrings(extResInfo->dnsRuleValidate, "|"));
    }
    SetErrorInfo("dnsFromNetsys", std::to_string(extResInfo->isDnsFromNetsysCache));
    SetErrorInfo("securityLayerType", extResInfo->securityLayerType);
    if (!extResInfo->certificateDecompress.empty()) {
        SetErrorInfo("certificateDecompress", extResInfo->certificateDecompress);
    }
}

void ExtResInfoParser::AddPeerInfo(ExtendResponseInfo &extResInfo)
{
    if (!extResInfo->peer.empty()) {
        SetErrorInfo("peer", CommonUtils::ToAnonymousIp(extResInfo->peer, plain_));
    }
}

void ExtResInfoParser::TraverseErrInfo(ExtendResponseInfo &extResInfo, int errorCode)
{
    AddBasicInfo(extResInfo);
    switch (errorCode) {
        case CURLE_COULDNT_RESOLVE_HOST:
            AddDnsErrorInfo(extResInfo);
            break;
        case CURLE_COULDNT_CONNECT:
            AddTcpConnInfo(extResInfo);
            break;
        case CURLE_OPERATION_TIMEDOUT:
            AddTimeOutInfo(extResInfo);
            break;
        case CURLE_SSL_CONNECT_ERROR:
            AddSslConnectFailInfo(extResInfo);
            break;
        case CURLE_SEND_ERROR:
            AddLastSendErrno(extResInfo);
            break;
        case CURLE_RECV_ERROR:
            AddLastRecvErrno(extResInfo);
            break;
        case CURLE_PEER_FAILED_VERIFICATION:
            AddSslCertificateFailInfo(extResInfo);
            break;
        case ExtResInfoParser::GEN_All_ERROR_INFO:
            AddAllErrInfo(extResInfo);
            break;
        default:
            break;
    }
}

std::shared_ptr<ExtendInfoWrapper> ExtendResponseInfo::operator->() const
{
    return info_;
}

std::string ExtendResponseInfo::ToString()
{
    std::string eResInfo;
    ExtResInfoInnerParser parser{eResInfo};
    parser.TraverseErrInfo(*this, info_->errorCode);
    return eResInfo;
}
void ExtendResponseInfo::SetPlain(bool plain)
{
    plain_ = plain;
}
bool ExtendResponseInfo::IsPlain() const
{
    return plain_;
}
void ExtendResponseInfo::ToAnonymous()
{
    info_->peer = CommonUtils::ToAnonymousIp(info_->peer, plain_);
    info_->srcAddr = CommonUtils::ToAnonymousIp(info_->srcAddr, plain_);
    info_->dstAddr = CommonUtils::ToAnonymousIp(info_->dstAddr, plain_);
    for (auto &ip : info_->tryConnectDnsServers) {
        ip = CommonUtils::ToAnonymousIp(ip, plain_);
    }
    for (auto &ip : info_->receivedDnsServers) {
        ip = CommonUtils::ToAnonymousIp(ip, plain_);
    }
    for (auto &ip : info_->tryConnectIp) {
        ip = CommonUtils::ToAnonymousIp(ip, plain_);
    }
}

std::string ExtendResponseInfo::ToJsonString()
{
    nlohmann::json eResJsonInfo;
    ExtResInfoJsonParser parser{eResJsonInfo};
    parser.TraverseErrInfo(*this, info_->errorCode);
    return eResJsonInfo.dump();
}

std::string ExtendResponseInfo::ToStringForErrLog()
{
    std::string eResInfo;
    ExtResInfoInnerParser parser{eResInfo};
    parser.TraverseErrInfo(*this, ExtResInfoParser::GEN_All_ERROR_INFO);
    return eResInfo;
}

std::string ExtendResponseInfo::ToStringForSucLog()
{
    std::string eResInfo;
    ExtResInfoInnerParser parser{eResInfo};
    parser.TraverseErrInfo(*this, ExtResInfoParser::GEN_TIME_DUR_INFO);
    return eResInfo;
}

void ExtResInfoParser::AddAllErrInfo(ExtendResponseInfo &extResInfo)
{
    AddTimeOutInfo(extResInfo);
    AddSslConnErrno(extResInfo);
    AddTlsInfo(extResInfo);
    AddSslCertificateFailInfo(extResInfo);
    AddLastSendErrno(extResInfo);
}

void ExtResInfoInnerParser::SetErrorInfo(const std::string &key, const std::string &value)
{
    extResInfoStr_.append(key).append(":").append(value).append(", ");
}

void ExtResInfoJsonParser::SetErrorInfo(const std::string &key, const std::string &value)
{
    extResInfoJson_[key] = value;
}

void Response::Callback(const std::shared_ptr<Response> &response, uint32_t errCode)
{
    CommonUtils::FrameExitTask _(MakeExitCallback(response));
    if (!response || !response->responseCallback_) {
        RCP_LOGE("response or response callback  is nullptr");
        return;
    }

    auto callback = response->responseCallback_;
    response->rcpExtendResponseInfo_.ToAnonymous();
    if (errCode != 0) {
        callback(response, errCode);
    } else if (response->errCode_ != 0) {
        callback(response, response->errCode_);
    } else {
        callback(response, 0);
    }
}

#ifndef NODE_RCP
void Response::HandleResponseWithCellular(CellularNetconnCallback::CallbackWithCellular callback)
{
    using namespace NetManagerStandard;
    RCP_LOGI("handleResponseWithCellular in.");
    if (netconnCallback_ == nullptr) {
        netconnCallback_ = new (std::nothrow) CellularNetconnCallback(callback);
    }
    if (netconnCallback_ == nullptr) {
        RCP_LOGE("Net connect callback is null, return Error::Internal");
        Callback(shared_from_this(), Error::Internal);
        return;
    }

    sptr<NetSpecifier> specifier = new (std::nothrow) NetSpecifier();
    if (specifier == nullptr) {
        RCP_LOGE("NetSpecifier is null, return Error::Internal");
        Callback(shared_from_this(), Error::Internal);
        return;
    }

    specifier->netCapabilities_.bearerTypes_.insert(NetBearType::BEARER_CELLULAR);
    auto ret = DfxUtils::CallNetManagerFunctionSync(
        [&specifier, this]() -> int32_t {
            return NetConnClient::GetInstance().RequestNetConnection(specifier, netconnCallback_,
                                                                     CellularNetconnCallback::MAX_REGISTER_TIME_OUT);
        },
        "RCP_RequestCellular", DfxUtils::NetManagerFunctions::REQUEST_NET_CONNECTION);
    switch (ret) {
        case NETMANAGER_SUCCESS:
            return;
        case NETMANAGER_ERR_PERMISSION_DENIED: {
            RCP_LOGE("NetManager no permission.");
            netconnCallback_ = nullptr;
            Callback(shared_from_this(), Error::PermissionDenied);
            return;
        }
        default: {
            RCP_LOGE("NetManager error: %{public}d, return Error::Internal.", ret);
            netconnCallback_ = nullptr;
            Callback(shared_from_this(), Error::Internal);
            return;
        }
    }
}
int32_t Response::HandleResponseWithBatterCellular(CellularNetconnCallback::CallbackWithCellular callback)
{
    using namespace NetManagerStandard;
    if (netconnCallback_ == nullptr) {
        netconnCallback_ = new (std::nothrow) CellularNetconnCallback(callback);
    }
    if (netconnCallback_ == nullptr) {
        RCP_LOGE("HandleResponseWithBatterCellular Net connect callback is null, return Error::Internal");
        return Error::Internal;
    }
    sptr<NetSpecifier> specifier = new (std::nothrow) NetSpecifier();
    if (specifier == nullptr) {
        RCP_LOGE("HandleResponseWithBatterCellular NetSpecifier is null, return Error::Internal");
        return Error::Internal;
    }
    specifier->netCapabilities_.bearerTypes_.insert(NetBearType::BEARER_CELLULAR);
    auto ret = DfxUtils::CallNetManagerFunctionSync(
        [&specifier, this]() -> int32_t {
            RCP_LOGI("RegisterNetConnCallback in.");
            return NetConnClient::GetInstance().RegisterNetConnCallback(specifier, netconnCallback_, 0);
        },
        "RCP_RequestBatterCellular", DfxUtils::NetManagerFunctions::REQUEST_NET_CONNECTION);
    return ret != NETMANAGER_SUCCESS ? Error::Internal : Error::NoErr;
}
#endif

void NetworkErrorBuilder::BuildError()
{
    if (appNetId_ == 0) {
        JudgeSingleNetState().JudgeNetChange().JudgeSrcIp().JudgeWeakNet();
    } else {
        JudgeWeakNet();
    }
}

const NetworkErrorBuilder::Error &NetworkErrorBuilder::GetError() const
{
    return error_;
}

/*
 * Each judgment block follows the following order:
 * 1.st: The default network info when stream is created.
 * 2.nd: The default network info when request is started.
 * 3.rd: The default network info when response is got.
 *
 * Then, judge the following information on the default network:
 * 1.st step: Judge the network ID is valid or not.
 * 2.nd step: Judge the network type is valid or not.
 * 3.rd step: Judge the network IP is valid or not.
 * 4.th step: Judge the network Route is valid or not.
 * 5.th step: Judge the network DNS servers is valid or not.
 * 6.th step: Judge the network interface name is valid or not.
 * 7.th step: Judge whether the network is a portal network or not.
 * 8.th step: Judge whether the network can connect to the internet or not.
 * */
void SINGLE_NETERROR_BUILDER::BuildError()
{
    JudgeStreamNetId()
        .JudgeRequestNetId()
        .JudgeResponseNetId()

        .JudgeStreamNetType()
        .JudgeRequestNetType()
        .JudgeResponseNetType()

        .JudgeStreamNetIp()
        .JudgeRequestNetIp()
        .JudgeResponseNetIp()

        .JudgeStreamNetRoute()
        .JudgeRequestNetRoute()
        .JudgeResponseNetRoute()

        .JudgeStreamNetDns()
        .JudgeRequestNetDns()
        .JudgeResponseNetDns()

        .JudgeStreamNetIface()
        .JudgeRequestNetIface()
        .JudgeResponseNetIface()

        .JudgeStreamNetPortal()
        .JudgeRequestNetPortal()
        .JudgeResponseNetPortal()

        .JudgeStreamNetCanNotOnline()
        .JudgeRequestNetCanNotOnline()
        .JudgeResponseNetCanNotOnline();
}

const NetworkErrorBuilder::Error &SINGLE_NETERROR_BUILDER::GetError() const
{
    return error_;
}

/*
 * Each judgment block follows the following order:
 * 1.st: The default network difference between stream create and request start.
 * 2.nd: The default network difference between stream create and response is got.
 * 3.rd: The default network difference between request start and response is got.
 *
 * Then, judge the following information on the default network:
 * 1.st step: Judge the network ID changed or not.
 * 2.nd step: Judge the network type changed or not.
 * 3.rd step: Judge the network IP changed or not.
 * 4.th step: Judge the network Route is changed or not.
 * 5.th step: Judge the network interface name changed or not.
 * 6.th step: Judge the network identifier changed or not.
 * 7.th step: Judge the network DNS servers changed or not.
 * */
void CHANGE_NETERROR_BUILDER::BuildError()
{
    JudgeStreamRequestNetId()
        .JudgeStreamResponseNetId()
        .JudgeRequestResponseNetId()

        .JudgeStreamRequestNetType()
        .JudgeStreamResponseNetType()
        .JudgeRequestResponseNetType()

        .JudgeStreamRequestNetIp()
        .JudgeStreamResponseNetIp()
        .JudgeRequestResponseNetIp()

        .JudgeStreamRequestNetRoute()
        .JudgeStreamResponseNetRoute()
        .JudgeRequestResponseNetRoute()

        .JudgeStreamRequestNetIface()
        .JudgeStreamResponseNetIface()
        .JudgeRequestResponseNetIface()

        .JudgeStreamRequestNetIdent()
        .JudgeStreamResponseNetIdent()
        .JudgeRequestResponseNetIdent()

        .JudgeStreamRequestNetDns()
        .JudgeStreamResponseNetDns()
        .JudgeRequestResponseNetDns();
}

const NetworkErrorBuilder::Error &CHANGE_NETERROR_BUILDER::GetError() const
{
    return error_;
}

/*
 * Each judgment block follows the following order:
 * 1.st: The IP addresses is changed after stream create.
 * 2.nd: The IP addresses is changed after request start.
 * 3.rd: The IP addresses is changed before response got.
 * */
void SRCIP_NETERROR_BUILDER::BuildError()
{
    JudgeSrcStreamNetIp().JudgeSrcRequestNetIp().JudgeSrcResponseNetIp();
}

const NetworkErrorBuilder::Error &SRCIP_NETERROR_BUILDER::GetError() const
{
    return error_;
}

/*
 * Each judgment block follows the following order:
 * 1.st: If httpPhase is 100000, that means dns servers return nothing.
 * 2.nd: If httpPhase is *10000, that means tcp connect timeout, this is only caused by bad network or bad http server.
 * 3.rd: If httpPhase is **1000, that means tls connect timeout, this is only caused by bad network or bad http server.
 * 4.th: If httpPhase is 000100, that means connection is reused, and it met timeout, if this connection is created more
 * than 5 minutes ago. deal it as dead stream.
 * 5.th: If kernel never tell rcp to send data, that means the send cache in kernel is always full, this is only caused
 * by bad network or bad http server.
 * 6.th: If kernel never tell rcp to receive data, that means the received cache in kernel is always blank, this is only
 * caused by bad network or bad http server.
 * 7.th: For example, this request cost 10 seconds as total, but the last data which is sent use more than 4 seconds,
 * that means we use 40% of time to send a request. Deal it as weak network.
 * 8.th: For example, this request cost 10 seconds as total, but the last data which is received is 4 seconds ago, that
 * means among the 40% of total cost time, rcp get nothing from kernel. Deal it as weak network.
 * */
void WEAK_NETERROR_BUILDER::BuildError()
{
    JudgeDnsTimeout()
        .JudgeTcpTimeout()
        .JudgeTlsTimeout()

        .JudgeDeadStream()

        .JudgeOsOut()
        .JudgeOsIn()
        .JudgeOsOutFromRequest()
        .JudgeResponseFromOsIn();
}

const NetworkErrorBuilder::Error &WEAK_NETERROR_BUILDER::GetError() const
{
    return error_;
}

NetworkErrorBuilder &NetworkErrorBuilder::JudgeSingleNetState()
{
    if (error_.error.empty()) {
        SingleNetStateNetworkErrorBuilder builder(info_);
        builder.BuildError();
        error_ = builder.GetError();
    }
    return *this;
}

NetworkErrorBuilder &NetworkErrorBuilder::JudgeNetChange()
{
    if (error_.error.empty()) {
        NetChangeNetworkErrorBuilder builder(info_);
        builder.BuildError();
        error_ = builder.GetError();
    }
    return *this;
}

NetworkErrorBuilder &NetworkErrorBuilder::JudgeSrcIp()
{
    if (error_.error.empty()) {
        SrcIpNetworkErrorBuilder builder(info_);
        builder.BuildError();
        error_ = builder.GetError();
    }
    return *this;
}

NetworkErrorBuilder &NetworkErrorBuilder::JudgeWeakNet()
{
    if (error_.error.empty()) {
        WeakNetworkErrorBuilder builder(info_);
        builder.BuildError();
        error_ = builder.GetError();
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->netId == NO_DEFAULT_NETWORK) {
        error_.error = NETWORK_ERROR_STREAM_NO_NET;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->netId == NO_DEFAULT_NETWORK) {
        error_.error = NETWORK_ERROR_REQ_NO_NET;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->netId == NO_DEFAULT_NETWORK) {
        error_.error = NETWORK_ERROR_RESP_NO_NET;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->type == NetManagerStandard::BEARER_DEFAULT) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_STREAM_INVALID_NET_TYPE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->type == NetManagerStandard::BEARER_DEFAULT) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_REQ_INVALID_NET_TYPE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->type == NetManagerStandard::BEARER_DEFAULT) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_RESP_INVALID_NET_TYPE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ip.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_STREAM_EMPTY_IP;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->ip.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_REQ_EMPTY_IP;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->ip.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_RESP_EMPTY_IP;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->route.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_STREAM_EMPTY_ROUTE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->route.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_REQ_EMPTY_ROUTE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->route.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_RESP_EMPTY_ROUTE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_RESOLVE_HOST) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->dns.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_STREAM_EMPTY_DNS;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_RESOLVE_HOST) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->dns.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_REQ_EMPTY_DNS;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_RESOLVE_HOST) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->dns.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_RESP_EMPTY_DNS;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ifaceName.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_STREAM_NO_IFACE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->ifaceName.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_REQ_NO_IFACE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->ifaceName.empty()) {
        error_.errorPrefix = DEVICE_ERROR;
        error_.error = NETWORK_ERROR_RESP_NO_IFACE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetPortal()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->cap == NetCapability::NET_PROBE_PORTAL) {
        error_.error = NETWORK_ERROR_STREAM_NET_PORTAL;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetPortal()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->cap == NetCapability::NET_PROBE_PORTAL) {
        error_.error = NETWORK_ERROR_REQ_NET_PORTAL;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetPortal()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->cap == NetCapability::NET_PROBE_PORTAL) {
        error_.error = NETWORK_ERROR_RESP_NET_PORTAL;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeStreamNetCanNotOnline()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->cap == NetCapability::NET_PROBE_FAILED) {
        error_.error = NETWORK_ERROR_STREAM_CAN_NOT_ONLINE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeRequestNetCanNotOnline()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->cap == NetCapability::NET_PROBE_FAILED) {
        error_.error = NETWORK_ERROR_REQ_CAN_NOT_ONLINE;
    }
    return *this;
}

SINGLE_NETERROR_BUILDER &SINGLE_NETERROR_BUILDER::JudgeResponseNetCanNotOnline()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse->cap == NetCapability::NET_PROBE_FAILED) {
        error_.error = NETWORK_ERROR_RESP_CAN_NOT_ONLINE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->netId != info_->networkInfo.networkInfoOnRequest->netId) {
        error_.error = NETWORK_ERROR_STREAM_REQ_NET_ID_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->netId != info_->networkInfo.networkInfoOnResponse->netId) {
        error_.error = NETWORK_ERROR_STREAM_RESP_NET_ID_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetId()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->netId != info_->networkInfo.networkInfoOnResponse->netId) {
        error_.error = NETWORK_ERROR_REQ_RESP_NET_ID_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->type != info_->networkInfo.networkInfoOnRequest->type) {
        error_.error = NETWORK_ERROR_STREAM_REQ_NET_TYPE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->type != info_->networkInfo.networkInfoOnResponse->type) {
        error_.error = NETWORK_ERROR_STREAM_RESP_NET_TYPE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetType()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->type != info_->networkInfo.networkInfoOnResponse->type) {
        error_.error = NETWORK_ERROR_REQ_RESP_NET_TYPE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->ip,
                               info_->networkInfo.networkInfoOnRequest->ip)) {
        error_.error = NETWORK_ERROR_STREAM_REQ_IP_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->ip,
                               info_->networkInfo.networkInfoOnResponse->ip)) {
        error_.error = NETWORK_ERROR_STREAM_RESP_IP_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnRequest->ip,
                               info_->networkInfo.networkInfoOnResponse->ip)) {
        error_.error = NETWORK_ERROR_REQ_RESP_IP_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->route,
                               info_->networkInfo.networkInfoOnRequest->route)) {
        error_.error = NETWORK_ERROR_STREAM_REQ_ROUTE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->route,
                               info_->networkInfo.networkInfoOnResponse->route)) {
        error_.error = NETWORK_ERROR_STREAM_RESP_ROUTE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetRoute()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnRequest->route,
                               info_->networkInfo.networkInfoOnResponse->route)) {
        error_.error = NETWORK_ERROR_REQ_RESP_ROUTE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ifaceName !=
        info_->networkInfo.networkInfoOnRequest->ifaceName) {
        error_.error = NETWORK_ERROR_STREAM_REQ_IFACE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ifaceName !=
        info_->networkInfo.networkInfoOnResponse->ifaceName) {
        error_.error = NETWORK_ERROR_STREAM_RESP_IFACE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetIface()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->ifaceName != info_->networkInfo.networkInfoOnResponse->ifaceName) {
        error_.error = NETWORK_ERROR_REQ_RESP_IFACE_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetIdent()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ident != info_->networkInfo.networkInfoOnRequest->ident) {
        error_.error = NETWORK_ERROR_STREAM_REQ_IDENT_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetIdent()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated->ident != info_->networkInfo.networkInfoOnResponse->ident) {
        error_.error = NETWORK_ERROR_STREAM_RESP_IDENT_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetIdent()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest->ident != info_->networkInfo.networkInfoOnResponse->ident) {
        error_.error = NETWORK_ERROR_REQ_RESP_IDENT_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamRequestNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_CONNECT) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->dns,
                               info_->networkInfo.networkInfoOnRequest->dns)) {
        error_.error = NETWORK_ERROR_STREAM_REQ_DNS_SERVER_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeStreamResponseNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_CONNECT) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnStreamCreated->dns,
                               info_->networkInfo.networkInfoOnResponse->dns)) {
        error_.error = NETWORK_ERROR_STREAM_RESP_DNS_SERVER_CHANGE;
    }
    return *this;
}

CHANGE_NETERROR_BUILDER &CHANGE_NETERROR_BUILDER::JudgeRequestResponseNetDns()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_COULDNT_CONNECT) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt ||
        info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (!CommonUtils::SetEqual(info_->networkInfo.networkInfoOnRequest->dns,
                               info_->networkInfo.networkInfoOnResponse->dns)) {
        error_.error = NETWORK_ERROR_REQ_RESP_DNS_SERVER_CHANGE;
    }
    return *this;
}

SRCIP_NETERROR_BUILDER &SRCIP_NETERROR_BUILDER::JudgeSrcStreamNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.rawSrcAddr.empty()) {
        return *this;
    }
    bool find = false;
    for (const auto &ip : info_->networkInfo.networkInfoOnStreamCreated->ip) {
        if (ip.find(info_->networkInfo.rawSrcAddr) != std::string::npos) {
            find = true;
            break;
        }
    }
    if (!find) {
        error_.error = NETWORK_ERROR_SRC_STREAM_IP_CHANGE;
    }
    return *this;
}

SRCIP_NETERROR_BUILDER &SRCIP_NETERROR_BUILDER::JudgeSrcRequestNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnRequest == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.rawSrcAddr.empty()) {
        return *this;
    }
    bool find = false;
    for (const auto &ip : info_->networkInfo.networkInfoOnRequest->ip) {
        if (ip.find(info_->networkInfo.rawSrcAddr) != std::string::npos) {
            find = true;
            break;
        }
    }
    if (!find) {
        error_.error = NETWORK_ERROR_SRC_REQ_IP_CHANGE;
    }
    return *this;
}

SRCIP_NETERROR_BUILDER &SRCIP_NETERROR_BUILDER::JudgeSrcResponseNetIp()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->networkInfo.networkInfoOnResponse == std::nullopt) {
        return *this;
    }
    if (info_->networkInfo.rawSrcAddr.empty()) {
        return *this;
    }
    bool find = false;
    for (const auto &ip : info_->networkInfo.networkInfoOnResponse->ip) {
        if (ip.find(info_->networkInfo.rawSrcAddr) != std::string::npos) {
            find = true;
            break;
        }
    }
    if (!find) {
        error_.error = NETWORK_ERROR_SRC_RESP_IP_CHANGE;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeDnsTimeout()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if (info_->httpPhase == DNS_STARTED) {
        error_.error = NETWORK_ERROR_DNS_TIMEOUT;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeTcpTimeout()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if ((info_->httpPhase & TCP_STARTED) && !(info_->httpPhase & TLS_STARTED) && !(info_->httpPhase & SND_STARTED)) {
        if (info_->supportIPv6 && !info_->tryConnectIpv4) {
            error_.errorPrefix = TCPIP_ERROR;
            error_.error = NETWORK_ERROR_NO_TRY_V4;
        } else {
            error_.error = NETWORK_ERROR_TCP_TIMEOUT;
        }
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeTlsTimeout()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if ((info_->httpPhase & TLS_STARTED) && !(info_->httpPhase & SND_STARTED)) {
        error_.error = NETWORK_ERROR_TLS_TIMEOUT;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeDeadStream()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if (info_->httpPhase & TCP_STARTED) {
        return *this;
    }
    auto now = CommonUtils::GetCurrentSteadyTimeS();
    if (info_->sock > 0 && now - info_->clockTimeSecondOnStreamCreate >= DEAD_STREAM_BOUNDARY_S) {
        error_.errorPrefix = TCPIP_ERROR;
        error_.error = NETWORK_ERROR_DEAD_STREAM;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeOsOut()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if (info_->lastOsPolloutTimeUs == 0) {
        error_.error = NETWORK_ERROR_NO_DATA_OUT;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeOsIn()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    if (info_->lastOsPollinTimeUs == 0) {
        error_.error = NETWORK_ERROR_NO_DATA_IN;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeOsOutFromRequest()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    static constexpr long us2ms = 1000;
    auto lastOsPolloutTimeMs = static_cast<uint64_t>(info_->lastOsPolloutTimeUs / us2ms);
    auto nowMs = CommonUtils::GetCurrentSystemTimeMs();
    if ((static_cast<double>(lastOsPolloutTimeMs) - (static_cast<double>(nowMs) - info_->totalDur)) >=
        info_->totalDur * WEAK_NET_BOUNDARY) {
        error_.error = NETWORK_ERROR_SEND_TIMEOUT;
    }
    return *this;
}

WEAK_NETERROR_BUILDER &WEAK_NETERROR_BUILDER::JudgeResponseFromOsIn()
{
    if (!error_.error.empty()) {
        return *this;
    }
    if (info_->errorCode != CURLE_OPERATION_TIMEDOUT) {
        return *this;
    }
    static constexpr long us2ms = 1000;
    auto lastOsPollinTimeMs = static_cast<uint64_t>(info_->lastOsPollinTimeUs / us2ms);
    auto nowMs = CommonUtils::GetCurrentSystemTimeMs();
    if ((static_cast<double>(nowMs) - static_cast<double>(lastOsPollinTimeMs)) >= info_->totalDur * WEAK_NET_BOUNDARY) {
        error_.error = NETWORK_ERROR_RECV_TIMEOUT;
    }
    return *this;
}
} // namespace OHOS::NetStackExt::Rcp
