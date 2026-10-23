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

#include <thread>
#include <sstream>
#include <chrono>
#include <unistd.h>

#include "net_conn_client.h"
#include "rcp_dfx.h"
#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp/curl/curl_response_parser.h"
#include "rcp/request.h"
#include "rcp/default_network_listener.h"

#define CURL_GET_INFO(curl, options, ptr)                        \
    do {                                                         \
        auto code = curl_easy_getinfo((curl), (options), (ptr)); \
        if (code != CURLE_OK) {                                  \
            return CurlErrorConvertor::ConvertErrorCode(code);   \
        }                                                        \
    } while (false)

#define CURL_GET_TIME_INFO(curl, options, time, timeInfo) \
    do {                                                  \
        CURL_GET_INFO((curl), (options), &(time));        \
        timeInfo.time = static_cast<double>(time);        \
    } while (false)

namespace OHOS::NetStackExt::Rcp {
static constexpr const size_t STATUS_LINE_SIZE = 3;

std::string GetReasonPhrase(const std::string &rawHeader)
{
    std::vector<std::string> vec = CommonUtils::Split(rawHeader, "\r\n");
    if (vec.empty()) {
        return {};
    }
    std::vector<std::string> resVec;
    for (const auto &s : vec) {
        if (s.find(":") != std::string::npos) {
            continue;
        }
        auto temp = CommonUtils::Split(s, " ");
        if (temp.size() < STATUS_LINE_SIZE) {
            continue;
        }
        if (temp.size() == STATUS_LINE_SIZE) {
            resVec.emplace_back(temp[STATUS_LINE_SIZE - 1]);
        }
        std::string res;
        for (size_t i = STATUS_LINE_SIZE - 1; i < temp.size(); ++i) {
            res += temp[i] + " ";
        }
        if (!res.empty()) {
            res.pop_back();
        }
        resVec.emplace_back(res);
    }
    if (resVec.empty()) {
        return {};
    }
    return *(resVec.end() - 1);
}

std::string GetHttpVersion(long httpVersion)
{
    switch (httpVersion) {
        case CURL_HTTP_VERSION_1_0:
            return "1.0";
        case CURL_HTTP_VERSION_1_1:
            return "1.1";
        case CURL_HTTP_VERSION_2_0:
            return "2";
        case CURL_HTTP_VERSION_3:
            return "3";
        default:
            break;
    }
    return "unknown";
}

void CurlResponseParser::ReportNetworkQuality(const std::shared_ptr<Response> &response, CURL *curl)
{
    if (response == nullptr || response->request_ == nullptr || curl == nullptr) {
        return;
    }
}

void CurlResponseParser::SanitizeConnectOnlyResponse(const std::shared_ptr<Response> &response)
{
    if (!response || !response->GetRequest() || !response->GetRequest()->IsConnectOnly()) {
        return;
    }
    response->statusCode_ = StatusCode::NONE;
    response->body_.data.clear();
    response->rawHeader_.clear();
    response->headers_ = std::make_shared<Headers>();
    response->cookies_.clear();
    response->reasonPhrase_.clear();
}

static void ZeroConnectOnlyTransferTimes(const std::shared_ptr<Response> &response, TimeInfo &timeInfo)
{
    if (!response || !response->GetRequest() || !response->GetRequest()->IsConnectOnly()) {
        return;
    }
    timeInfo.preTransferTime = 0;
    timeInfo.startTransferTime = 0;
    timeInfo.redirectTime = 0;
    auto url = response->GetRequest()->GetUrl();
    if (timeInfo.tlsHandshakeTime == 0 && timeInfo.connectTime != 0 && url.find("https:") == 0) {
        timeInfo.tlsHandshakeTime = timeInfo.connectTime;
    }
}

void CurlResponseParser::InitializeTimeInfo(const std::shared_ptr<Response> &response, CURL *curl)
{
    if (curl == nullptr) {
        return;
    }
    TimeInfo timeInfo{};
    GetTimeInfoFromCurl(curl, timeInfo);
    ZeroConnectOnlyTransferTimes(response, timeInfo);
    if (response->request_ && (response->request_->configuration_.tracingConfiguration.collectTimeInfo ||
                               response->request_->configuration_.tracingConfiguration.httpEventsHandler.onTimeInfo)) {
        if (!response->timeInfo_.has_value()) {
            response->timeInfo_.emplace(timeInfo);
        }
    }
}

void CurlResponseParser::AddContentLengthExtInfo(const std::shared_ptr<Response> &response)
{
    if (response->headers_) {
        auto it = response->headers_->find("content-length");
        if (it != response->headers_->end()) {
            response->rcpExtendResponseInfo_->responseContentLength = it->second;
        }
    }
}

uint32_t CurlResponseParser::Parse(const std::shared_ptr<Response> &response, std::any data)
{
    if (!data.has_value() || data.type() != typeid(CURL *)) {
        RCP_LOGE("curl pointer is null, return Error::Internal");
        return Error::Internal;
    }

    auto curl = std::any_cast<CURL *>(data);
    if (curl == nullptr) {
        return Error::NullPtr;
    }
    ReportNetworkQuality(response, curl);
    auto dataCode = GetDataFromCurl(response, curl);
    if (static_cast<CURLcode>(dataCode) != CURLE_OK) {
        return dataCode;
    }
    TimeInfo timeInfo{};
    auto timeInfoCode = GetTimeInfoFromCurl(curl, timeInfo);
    ZeroConnectOnlyTransferTimes(response, timeInfo);
    GetExtendInfoFromCurl(curl, response->rcpExtendResponseInfo_);
    response->headers_ = Headers::ParseFromString(response->rawHeader_);
    SanitizeConnectOnlyResponse(response);
    AddContentLengthExtInfo(response);
    DumpPerformTime(response, timeInfo, GetSizeFromCurl(response, curl));

    if (response->request_ && response->request_->IsConnectOnly()) {
        if (response->request_->configuration_.tracingConfiguration.collectTimeInfo ||
            response->request_->configuration_.tracingConfiguration.httpEventsHandler.onTimeInfo) {
            response->timeInfo_ = timeInfo;
        }
        RCP_LOGI("connect-only parse id=%{public}s dns=%{public}.0f connect=%{public}.0f tls=%{public}.0f total=%{public}.0f",
                 response->request_->GetId().c_str(), timeInfo.nameLookUpTime, timeInfo.connectTime,
                 timeInfo.tlsHandshakeTime, timeInfo.totalTime);
        return static_cast<uint32_t>(CURLE_OK);
    }

    if (response->request_ && (response->request_->configuration_.tracingConfiguration.collectTimeInfo ||
                               response->request_->configuration_.tracingConfiguration.httpEventsHandler.onTimeInfo)) {
        if (!response->timeInfo_.has_value()) {
            response->timeInfo_.emplace(timeInfo);
        }
        if (static_cast<CURLcode>(timeInfoCode) != CURLE_OK) {
            return timeInfoCode;
        }
    }

    if (response->headers_ == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    for (auto it = response->headers_->begin(); it != response->headers_->end(); ++it) {
        if (CommonUtils::ToLower(it->first) != "set-cookie") {
            continue;
        }
        for (const auto &value : it->second) {
            if (value.empty()) {
                continue;
            }
            auto cookie = ResponseCookies::ParseFromString(value);
            if (cookie.name.empty()) {
                continue;
            }
            response->cookies_.emplace_back(cookie);
        }
    }
    SendNetworkProfiler(response, timeInfo);

    if (response->request_) {
        RCP_LOGD("resp of request ID %{public}s parse OK", response->request_->id_.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

/*
 * CURLINFO_TOTAL_TIME           = CURLINFO_DOUBLE + 3,
 * CURLINFO_NAMELOOKUP_TIME      = CURLINFO_DOUBLE + 4,
 * CURLINFO_CONNECT_TIME         = CURLINFO_DOUBLE + 5,
 * CURLINFO_PRETRANSFER_TIME     = CURLINFO_DOUBLE + 6,
 * CURLINFO_FILETIME             = CURLINFO_LONG   + 14,
 * CURLINFO_FILETIME_T           = CURLINFO_OFF_T  + 14,
 * CURLINFO_STARTTRANSFER_TIME   = CURLINFO_DOUBLE + 17,
 * CURLINFO_REDIRECT_TIME        = CURLINFO_DOUBLE + 19,
 * CURLINFO_APPCONNECT_TIME      = CURLINFO_DOUBLE + 33,
 * CURLINFO_TOTAL_TIME_T         = CURLINFO_OFF_T + 50,
 * CURLINFO_NAMELOOKUP_TIME_T    = CURLINFO_OFF_T + 51,
 * CURLINFO_CONNECT_TIME_T       = CURLINFO_OFF_T + 52,
 * CURLINFO_PRETRANSFER_TIME_T   = CURLINFO_OFF_T + 53,
 * CURLINFO_STARTTRANSFER_TIME_T = CURLINFO_OFF_T + 54,
 * CURLINFO_REDIRECT_TIME_T      = CURLINFO_OFF_T + 55,
 * CURLINFO_APPCONNECT_TIME_T    = CURLINFO_OFF_T + 56,
 * For compatible reason, we use double as type of all fields
 * */
uint32_t CurlResponseParser::GetTimeInfoFromCurl(CURL *curl, TimeInfo &timeInfo)
{
    auto takeTime = [curl](CURLINFO info, double &field) {
        curl_off_t value = 0;
        if (curl_easy_getinfo(curl, info, &value) == CURLE_OK) {
            field = static_cast<double>(value);
        }
    };
    takeTime(CURLINFO_TOTAL_TIME_T, timeInfo.totalTime);
    takeTime(CURLINFO_NAMELOOKUP_TIME_T, timeInfo.nameLookUpTime);
    takeTime(CURLINFO_CONNECT_TIME_T, timeInfo.connectTime);
    takeTime(CURLINFO_PRETRANSFER_TIME_T, timeInfo.preTransferTime);
    takeTime(CURLINFO_FILETIME_T, timeInfo.fileTime);
    takeTime(CURLINFO_STARTTRANSFER_TIME_T, timeInfo.startTransferTime);
    takeTime(CURLINFO_REDIRECT_TIME_T, timeInfo.redirectTime);
    takeTime(CURLINFO_APPCONNECT_TIME_T, timeInfo.tlsHandshakeTime);
    return static_cast<uint32_t>(CURLE_OK);
}

void CurlResponseParser::GetExtendInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo)
{
    long osErr = 0;
    auto resultForOSerr = curl_easy_getinfo(curl, CURLINFO_OS_ERRNO, &osErr);
    if (resultForOSerr != CURLE_OK) {
        RCP_LOGE("get curl kernel errno fail, result: %{public}d", resultForOSerr);
    } else {
        extendInfo->osErr = static_cast<int>(osErr);
    }

    char *peer = nullptr;
    auto resultForPeerIP = curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &peer);
    if (resultForPeerIP != CURLE_OK) {
        RCP_LOGE("get curl peer address fail, result: %{public}d", resultForPeerIP);
    }
    if (peer) {
        extendInfo->peer = CommonUtils::ToAnonymousIp(peer);
    }

    auto dnsStatus = static_cast<long>(CURL_DNS_STATUS_GET_INIT);
    curl_easy_getinfo(curl, CURLINFO_DNS_STATUS, &dnsStatus);
    extendInfo->dnsStatus = dnsStatus;

    long isDnsFromNetsysCache = 0;
    curl_easy_getinfo(curl, CURLINFO_IS_DNS_FROM_NETSYS_CACHE, &isDnsFromNetsysCache);
    extendInfo->isDnsFromNetsysCache = isDnsFromNetsysCache;

    curl_off_t dlSpeed;
    auto resForDlSpeed = curl_easy_getinfo(curl, CURLINFO_SPEED_DOWNLOAD_T, &dlSpeed);
    if (resForDlSpeed != CURLE_OK) {
        RCP_LOGE("get curl download speed fail, result: %{public}d", resForDlSpeed);
    }
    extendInfo->dlSpeed = static_cast<long>(dlSpeed);

    curl_off_t ulSpeed;
    auto resForUlSpeed = curl_easy_getinfo(curl, CURLINFO_SPEED_UPLOAD_T, &ulSpeed);
    if (resForUlSpeed != CURLE_OK) {
        RCP_LOGE("get curl upload speed fail, result: %{public}d", resForUlSpeed);
    }
    extendInfo->ulSpeed = static_cast<long>(ulSpeed);

    curl_off_t dlSize;
    auto resForDlSize = curl_easy_getinfo(curl, CURLINFO_SIZE_DOWNLOAD_T, &dlSize);
    if (resForDlSize != CURLE_OK) {
        RCP_LOGE("get curl download size fail, result: %{public}d", resForDlSize);
    }
    extendInfo->dlSize = static_cast<long>(dlSize);

    curl_off_t ulSize;
    auto resForUlSize = curl_easy_getinfo(curl, CURLINFO_SIZE_UPLOAD_T, &ulSize);
    if (resForUlSize != CURLE_OK) {
        RCP_LOGE("get curl upload size fail, result: %{public}d", resForUlSize);
    }
    extendInfo->ulSize = static_cast<long>(ulSize);
    GetTlsInfoFromCurl(curl, extendInfo);
    GetTcpInfoFromCurl(curl, extendInfo);
    GetTcpConnectInfoFromCurl(curl, extendInfo);
}

void CurlResponseParser::GetTcpConnectInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo)
{
    long connectedIpNum = 0;
    curl_easy_getinfo(curl, CURLINFO_CONNECTED_IP_NUM, &connectedIpNum);
    if (connectedIpNum <= 0) {
        return;
    }

    char connectedIp[CURL_MAX_CONNECTED_IP_NUM][CURL_MAX_IP_LENGTH]{};
    if (memset_s(connectedIp, sizeof(connectedIp), 0, sizeof(connectedIp)) != EOK) {
        return;
    }
    curl_easy_getinfo(curl, CURLINFO_CONNECTED_IP, connectedIp);

    uint16_t *connectedPort = nullptr;
    curl_easy_getinfo(curl, CURLINFO_CONNECTED_PORT, &connectedPort);
    if (connectedPort == nullptr) {
        return;
    }

    for (long i = 0; i < std::min<long>(connectedIpNum, CURL_MAX_CONNECTED_IP_NUM); ++i) {
        if (connectedPort && connectedIp[i] && connectedIp[i][0]) {
            extendInfo->tryConnectIp.emplace_back(CommonUtils::ToAnonymousIp(connectedIp[i]));
            extendInfo->tryConnectPort.emplace_back(std::to_string(connectedPort[i]));
        }
    }
}

void CurlResponseParser::GetTcpInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo)
{
    long tryConnectIPv4 = 0;
    curl_easy_getinfo(curl, CURLINFO_TRY_CONN_IPV4, &tryConnectIPv4);
    if (tryConnectIPv4) {
        extendInfo->tryConnectIpv4 = true;
    }
    long tryConnectIPv6 = 0;
    curl_easy_getinfo(curl, CURLINFO_TRY_CONN_IPV6, &tryConnectIPv6);
    if (tryConnectIPv6) {
        extendInfo->tryConnectIpv6 = true;
    }

    long lastPollinTime = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_POLLIN_TIME, &lastPollinTime);
    extendInfo->lastPollinTimeUs = lastPollinTime;

    long lastOsPollinTime = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_OS_POLLIN_TIME, &lastOsPollinTime);
    extendInfo->lastOsPollinTimeUs = lastOsPollinTime;

    long lastPolloutTime = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_POLLOUT_TIME, &lastPolloutTime);
    extendInfo->lastPolloutTimeUs = lastPolloutTime;

    long lastOsPolloutTime = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_OS_POLLOUT_TIME, &lastOsPolloutTime);
    extendInfo->lastOsPolloutTimeUs = lastOsPolloutTime;

    long lastSslRecvSize = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_SSL_RECV_SIZE, &lastSslRecvSize);
    extendInfo->lastSslRecvSize = lastSslRecvSize;

    long lastSslSendSize = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_SSL_SEND_SIZE, &lastSslSendSize);
    extendInfo->lastSslSendSize = lastSslSendSize;

    long totalSslRecvSize = 0;
    curl_easy_getinfo(curl, CURLINFO_TOTAL_SSL_RECV_SIZE, &totalSslRecvSize);
    extendInfo->totalSslRecvSize = totalSslRecvSize;

    long totalSslSendSize = 0;
    curl_easy_getinfo(curl, CURLINFO_TOTAL_SSL_SEND_SIZE, &totalSslSendSize);
    extendInfo->totalSslSendSize = totalSslSendSize;

    long lastRecvErrno = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_RECV_ERRNO, &lastRecvErrno);
    extendInfo->lastRecvErrno = lastRecvErrno;

    long lastSendErrno = 0;
    curl_easy_getinfo(curl, CURLINFO_LAST_SEND_ERRNO, &lastSendErrno);
    extendInfo->lastSendErrno = lastSendErrno;

    long tcpConnectErrno = 0;
    curl_easy_getinfo(curl, CURLINFO_TCP_CONNECT_ERRNO, &tcpConnectErrno);
    extendInfo->tcpConnectErrno = tcpConnectErrno;
}

void CurlResponseParser::GetTlsInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo)
{
    char *sslErr = nullptr;
    curl_easy_getinfo(curl, CURLINFO_SSL_ERROR, &sslErr);
    if (sslErr) {
        extendInfo->sslErr = sslErr;
    }

    long minTlsVersion = 0;
    curl_easy_getinfo(curl, CURLINFO_MIN_TLS_VERSION, &minTlsVersion);
    extendInfo->minTlsVersion = minTlsVersion;

    long maxTlsVersion = 0;
    curl_easy_getinfo(curl, CURLINFO_MAX_TLS_VERSION, &maxTlsVersion);
    extendInfo->maxTlsVersion = maxTlsVersion;

    long cipherNum = 0;
    curl_easy_getinfo(curl, CURLINFO_CIPHER_NUM, &cipherNum);
    char **ciphers = nullptr;
    curl_easy_getinfo(curl, CURLINFO_CIPHERS, &ciphers);
    for (long i = 0; i < std::min<long>(cipherNum, CURL_MAX_CIPHER_NUM); ++i) {
        if (ciphers && ciphers[i]) {
            extendInfo->ciphers.emplace_back(ciphers[i]);
        }
    }

    char certIssuerNames[CURL_MAX_CERT_NUM][CURL_MAX_ISSUER_NAME] = {{0}};
    // curl will copy memory into certIssuerNames.
    curl_easy_getinfo(curl, CURLINFO_ISSUER_NAMES, certIssuerNames);
    long certNum = 0;
    curl_easy_getinfo(curl, CURLINFO_CERT_NUM, &certNum);
    for (long i = 0; i < std::min<long>(certNum, CURL_MAX_CERT_NUM); ++i) {
        if (certIssuerNames[i][0] != '\0') {
            extendInfo->certIssuerNames.emplace_back(certIssuerNames[i]);
        }
    }

    long sslConnectErrno = 0;
    curl_easy_getinfo(curl, CURLINFO_SSL_CONNECT_ERRNO, &sslConnectErrno);
    extendInfo->sslConnectErrno = sslConnectErrno;

    char *lastSslRecvErr = nullptr;
    curl_easy_getinfo(curl, CURLINFO_LAST_RECV_SSL_ERROR, &lastSslRecvErr);
    if (lastSslRecvErr) {
        extendInfo->lastSslRecvErr = lastSslRecvErr;
    }
    char *lastSslSendErr = nullptr;
    curl_easy_getinfo(curl, CURLINFO_LAST_SEND_SSL_ERROR, &lastSslSendErr);
    if (lastSslSendErr) {
        extendInfo->lastSslRendErr = lastSslSendErr;
    }
}

uint32_t CurlResponseParser::GetDataFromCurl(const std::shared_ptr<Response> &response, CURL *curl)
{
    char *effectiveUrl = nullptr;
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effectiveUrl);
    if (effectiveUrl) {
        response->effectiveUrl_.append(effectiveUrl);
    }
    if (response->GetRequest() && response->GetRequest()->IsConnectOnly()) {
        response->statusCode_ = StatusCode::NONE;
        char *ip = nullptr;
        curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &ip);
        if (ip) {
            response->ip_.append(ip);
        }
        return static_cast<uint32_t>(CURLE_OK);
    }
    auto statusCode = static_cast<long>(StatusCode::NONE);
    CURL_GET_INFO(curl, CURLINFO_RESPONSE_CODE, &statusCode);
    response->statusCode_ = static_cast<StatusCode>(statusCode);
    long httpVersion = CURL_HTTP_VERSION_1_1;
    CURL_GET_INFO(curl, CURLINFO_HTTP_VERSION, &httpVersion);
    response->httpVersion_ = GetHttpVersion(httpVersion);
    response->reasonPhrase_ = GetReasonPhrase(response->rawHeader_);
    char *ip = nullptr;
    CURL_GET_INFO(curl, CURLINFO_PRIMARY_IP, &ip);
    if (ip) {
        response->ip_.append(ip);
    }
    if (response->request_) {
        const auto &collect = response->request_->configuration_.tracingConfiguration.infoToCollect;
        const auto &extendResponseInfo = response->rcpExtendResponseInfo_;
        if (collect.srcAddr) {
            response->AppendDebugInfo(
                {DebugEvent::SRC_ADDR, response->srcAddr_ + ":" + std::to_string(extendResponseInfo->srcPort)});
        }
        if (collect.dstAddr) {
            response->AppendDebugInfo(
                {DebugEvent::DST_ADDR, response->dstAddr_ + ":" + std::to_string(extendResponseInfo->dstPort)});
        }
        if (collect.redirectCount) {
            long redirectCount = 0;
            CURL_GET_INFO(curl, CURLINFO_REDIRECT_COUNT, &redirectCount);
            response->AppendDebugInfo({DebugEvent::REDIRECT_COUNT, std::to_string(redirectCount)});
        }
    }

    return static_cast<uint32_t>(CURLE_OK);
}

void CurlResponseParser::AddTimeInfo(const OHOS::NetStackExt::Rcp::TimeInfo &timeInfo,
                                     const std::shared_ptr<Response> &response)
{
    if (response == nullptr) {
        return;
    }
    static const auto micro2mill = 1000;
    response->rcpExtendResponseInfo_->dnsDur = timeInfo.nameLookUpTime / micro2mill;
    response->rcpExtendResponseInfo_->connectDur =
        std::max(0.0, timeInfo.connectTime - timeInfo.nameLookUpTime) / micro2mill;
    response->rcpExtendResponseInfo_->tlsDur =
        std::max(0.0, timeInfo.tlsHandshakeTime - timeInfo.connectTime) / micro2mill;
    response->rcpExtendResponseInfo_->sendDur =
        std::max(0.0, timeInfo.preTransferTime -
                          std::max({timeInfo.nameLookUpTime, timeInfo.connectTime, timeInfo.tlsHandshakeTime})) /
        micro2mill;
    response->rcpExtendResponseInfo_->startTransDur =
        std::max(0.0, timeInfo.startTransferTime - timeInfo.preTransferTime) / micro2mill;
    response->rcpExtendResponseInfo_->totalDur = timeInfo.totalTime / micro2mill;
    response->rcpExtendResponseInfo_->redirectDur = timeInfo.redirectTime / micro2mill;
}

void CurlResponseParser::DumpErrorInfo(CURLcode resultCode, CURL *handle, const std::string &taskId,
                                       const std::shared_ptr<Response> &resp)
{
    resp->rcpExtendResponseInfo_->networkInfo.networkInfoOnResponse =
        DefaultNetworkListener::GetDefaultNetworkInfoInListenedResult();
    if (handle == nullptr) {
        RCP_LOGE("id=%{public}s, curl null", taskId.c_str());
        return;
    }
    long httpVersion = CURL_HTTP_VERSION_1_1;
    curl_easy_getinfo(handle, CURLINFO_HTTP_VERSION, &httpVersion);
    auto httpVersionStr = GetHttpVersion(httpVersion);
    auto errCode = CurlErrorConvertor::ConvertErrorCode(resultCode);
    resp->rcpExtendResponseInfo_->errorCode = static_cast<int>(resultCode);
    TimeInfo timeInfo{};
    auto timeInfoCode = GetTimeInfoFromCurl(handle, timeInfo);
    ZeroConnectOnlyTransferTimes(resp, timeInfo);
    if (resp->request_ && (resp->request_->configuration_.tracingConfiguration.collectTimeInfo ||
                           resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onTimeInfo)) {
        resp->timeInfo_.emplace(timeInfo);
    }
    GetExtendInfoFromCurl(handle, resp->rcpExtendResponseInfo_);
    if (timeInfoCode != static_cast<uint32_t>(CURLE_OK)) {
        RCP_LOGE("id=%{public}s timeInfoCode=%{public}u, get time info failed", taskId.c_str(), timeInfoCode);
        return;
    }
    AddTimeInfo(timeInfo, resp);
    resp->headers_ = Headers::ParseFromString(resp->rawHeader_);
    SanitizeConnectOnlyResponse(resp);
    AddContentLengthExtInfo(resp);

    RCP_LOGE("id=%{public}s, httpVer:%{public}s, errCode:%{public}u, %{public}s", taskId.c_str(),
             httpVersionStr.c_str(), errCode, resp->rcpExtendResponseInfo_.ToStringForErrLog().c_str());
    DfxUtils::HiSysEvent::ReportResponseError(
        "httpVer:" + httpVersionStr + ", " + resp->rcpExtendResponseInfo_.ToString(), static_cast<uint64_t>(errCode));
}

void CurlResponseParser::DumpPerformTime(const std::shared_ptr<Response> &response, const TimeInfo &timeInfo,
                                         curl_off_t size)
{
    if (response == nullptr) {
        return;
    }
    auto request = response->request_;
    if (request == nullptr) {
        return;
    }
    AddTimeInfo(timeInfo, response);
    RCP_LOGI(
        "id=%{public}s, httpVer:%{public}s, method:%{public}s, size:%{public}" PRId64 ", statusCode: %{public}" PRId64 ". %{public}s",
        request->GetId().c_str(), response->httpVersion_.c_str(), request->GetMethod().c_str(), size,
        static_cast<int64_t>(response->statusCode_), response->rcpExtendResponseInfo_.ToStringForSucLog().c_str());
}

curl_off_t CurlResponseParser::GetSizeFromCurl(const std::shared_ptr<Response> &response, CURL *curl)
{
    if (response == nullptr || response->request_ == nullptr) {
        return 0;
    }
    auto request = response->request_;
    auto info = CURLINFO_SIZE_DOWNLOAD_T;
    auto method = request->GetMethod();
    if (MethodForPost(method)) {
        info = CURLINFO_SIZE_UPLOAD_T;
    }

    curl_off_t size = 0;
    CURLcode result = curl_easy_getinfo(curl, info, &size);
    if (result != CURLE_OK) {
        RCP_LOGE("Failed to get size: %{public}d, %{public}s", info, curl_easy_strerror(result));
        return 0;
    }
    return size;
}

bool CurlResponseParser::MethodForPost(const std::string &method)
{
    return (method == HttpMethod::POST || method == HttpMethod::PUT || method == HttpMethod::DELETE || method.empty());
}

void CurlResponseParser::SendNetworkProfiler(const std::shared_ptr<Response> &response, const TimeInfo &timeInfo)
{
    if (response->networkProfilerUtils_ == nullptr) {
        RCP_LOGE("rcp network profiler is nullptr");
        return;
    }
    if (response->request_ == nullptr) {
        return;
    }
    response->networkProfilerUtils_->Parse(response->request_->GetId(), response->request_, response, timeInfo);
    response->networkProfilerUtils_->NetworkProfiling();
    RCP_LOGD("rcp network profiler finished");
}

std::any ConvertCurlToAny(CURL *curl)
{
    return curl;
}

std::any ConvertIntToAny(int num)
{
    return num;
}
} // namespace OHOS::NetStackExt::Rcp