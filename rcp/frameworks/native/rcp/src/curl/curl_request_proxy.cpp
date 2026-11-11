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

#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"
#include "timeout_timer.h"
#include "trace_events.h"

#include "rcp/cellular_connection_callback.h"
#include "rcp/default_network_listener.h"
#include "rcp/vpn_network_listener.h"
#include "rcp/curl/curl_headers.h"
#include "rcp/curl/curl_request_proxy.h"
#include "rcp/curl/curl_easy_helper.h"
#include "rcp/curl/curl_request_parser.h"
#include "rcp/curl/curl_response_parser.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp/curl/response_body_recorder.h"
#include "rcp/curl/progress_reporter.h"
#include "rcp/curl/response_headers_handler.h"
#include "rcp/error.h"
#include "rcp/curl/request_info.h"
#include "rcp/curl/cookie_repo_map.h"
#include "http_interceptor_mgr.h"

#define SET_DEBUG_INFO(response, typeBool, typeName) \
    do {                                             \
        if (collect.typeBool) {                      \
            DebugInfo debugInfo;                     \
            debugInfo.type = DebugEvent::typeName;   \
            debugInfo.data.append(data, size);       \
            (response)->AppendDebugInfo(debugInfo);  \
        }                                            \
    } while (0)

namespace OHOS::NetStackExt::Rcp {
using NetStack::HttpInterceptor::HttpInterceptorMgr;
CurlRequestProxy::CurlRequestProxy(const CallbackRunner &runner,
                                   const std::shared_ptr<CurlRequestParser> &requestParser,
                                   const std::shared_ptr<CurlResponseParser> &responseParser,
                                   const ConnectionConfiguration &connectionConfig)
{
    std::atomic_store_explicit(&epollHandler_, std::make_shared<EpollRequestHandler>(connectionConfig),
                               std::memory_order_release);
    runner_ = runner;
    if (!runner_) {
        runner_ = [](const std::function<void()> &handler) { handler(); };
    }
    requestParser_ = requestParser;
    responseParser_ = responseParser;
}

CurlRequestProxy::~CurlRequestProxy()
{
    RCP_LOGD("~CurlRequestProxy");
}

CURL *CurlRequestProxy::GetCurlPointer(const std::shared_ptr<Response> &resp)
{
    resp->myHandler_ = LoadHandler();
    auto data = requestParser_->Parse(resp);
    if (!data.has_value()) {
        Response::Callback(resp, Error::NullPtr);
        return nullptr;
    }
    if (data.type() == typeid(uint32_t)) {
        Response::Callback(resp, std::any_cast<uint32_t>(data));
        return nullptr;
    }
    if (data.type() != typeid(CURL *)) {
        Response::Callback(resp, Error::NullPtr);
        return nullptr;
    }
    auto curl = std::any_cast<CURL *>(data);
    if (curl == nullptr) {
        Response::Callback(resp, Error::NullPtr);
        return nullptr;
    }
    auto code = SetOptions(curl, resp);
    if (code != CURLE_OK) {
        Response::Callback(resp, CurlErrorConvertor::ConvertErrorCode(code));
        return nullptr;
    }
    return curl;
}

size_t CurlRequestProxy::OnDataReceive(const void *data, size_t size, size_t memBytes, void *userdata)
{
    auto resp = reinterpret_cast<Response *>(userdata);
    if (!resp) {
        // https://curl.se/libcurl/c/CURLOPT_WRITEFUNCTION.html
        // You can also abort the transfer by returning CURL_WRITEFUNC_ERROR (added in 7.87.0), which makes
        // CURLE_WRITE_ERROR get returned.
        return CURL_WRITEFUNC_ERROR;
    }

    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::BDY_STARTED;
    auto temp = CommonUtils::AtomicLoadShared(resp->bodyRecorder_);
    return temp->RecordIncomingData(data, size * memBytes);
}

std::shared_ptr<EpollRequestHandler> CurlRequestProxy::LoadHandler()
{
    return std::atomic_load_explicit(&this->epollHandler_, std::memory_order_acquire);
}

size_t CurlRequestProxy::OnHeaderReceive(const void *data, size_t size, size_t memBytes, void *userdata)
{
    auto resp = reinterpret_cast<Response *>(userdata);
    if (!resp) {
        // https://curl.se/libcurl/c/CURLOPT_HEADERFUNCTION.html
        // You can also abort the transfer by returning CURL_WRITEFUNC_ERROR. (7.87.0)
        return CURL_WRITEFUNC_ERROR;
    }
    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::RCV_STARTED;
    const std::string stage =
        CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::RECEIVING, resp->GetRequest()->GetUrl());
    resp->GetRequest()->GetTrace().Tracepoint(stage);
    /*
     * Different with OnDataReceive, we append our header first, because we want to callback the whole header to the
     * user.
     * */
    resp->AppendRawHeader(data, size * memBytes);
    if (resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onStatusCodeReceive) {
        std::string rawHeader;
        rawHeader.append(reinterpret_cast<const char *>(data), size * memBytes);
        constexpr int STATUS_VERSION_PRE_LEN = 5;
        if (strncmp(rawHeader.c_str(), "HTTP/", STATUS_VERSION_PRE_LEN) == 0) {
            uint32_t statusCode = Headers::ParseStatusCodeFromString(rawHeader);
            resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onStatusCodeReceive(statusCode);
        }
    }
    if (resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onRawHeaderReceive) {
        std::string rawHeader;
        rawHeader.append(reinterpret_cast<const char *>(data), size * memBytes);
        resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onRawHeaderReceive(rawHeader);
    }
    if (CommonUtils::EndsWith(resp->rawHeader_, CommonUtils::HTTP_RESPONSE_HEADER_SEPARATOR)) {
        if (resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onHeaderReceive) {
            resp->headers_ = Headers::ParseFromString(resp->rawHeader_);
            (void)resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onHeaderReceive(resp->headers_);
            return size * memBytes;
        }
    }

    std::optional<StatusCode> transferStatus = {};
    if (resp->lowLevelHttpLibPointer_.has_value()) {
        auto curl = std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_);
        long responseCode;
        auto status = curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
        transferStatus =
            (CURLE_OK == status) ? std::optional(static_cast<StatusCode>(responseCode)) : std::optional<StatusCode>();
    }
    resp->headersHandler_->ReportHeaders(data, size * memBytes, transferStatus);

    return size * memBytes;
}

int CurlRequestProxy::OnProgress(void *userdata, curl_off_t downloadTotal, curl_off_t downloadNow,
                                 curl_off_t uploadTotal, curl_off_t uploadNow)
{
    RCP_LOGD(
        "Progress, downloadTotal: %{public}" PRId64 ", downloadNow: %{public}" PRId64
        ", uploadTotal: %{public}" PRId64 ", uploadNow: "
        "%{public}" PRId64,
        downloadTotal, downloadNow, uploadTotal, uploadNow);
    auto resp = reinterpret_cast<Response *>(userdata);
    if (!resp) {
        return 1;
    }
    resp->UpdateTimeoutTimer();

    auto request = resp->request_;
    if (!request) {
        // https://curl.se/libcurl/c/CURLOPT_XFERINFOFUNCTION.html
        // Returning any other non-zero value from this callback makes libcurl abort the transfer and return
        // CURLE_ABORTED_BY_CALLBACK.
        return 1;
    }

    resp->progressReporter_->ReportProgress(downloadTotal, downloadNow, uploadTotal, uploadNow);
    return 0;
}

int CurlRequestProxy::OnDebug(CURL *handle, curl_infotype type, char *data, size_t size, void *userdata)
{
    (void)handle;
    auto resp = reinterpret_cast<Response *>(userdata);
    if (!resp || !resp->request_) {
        // https://curl.se/libcurl/c/CURLOPT_DEBUGFUNCTION.html
        // CURLOPT_DEBUGFUNCTION replaces the standard debug function used when CURLOPT_VERBOSE is in effect. This
        // callback receives debug information, as specified in the type argument. This function must return 0. The data
        // pointed to by the char * passed to this function is not null-terminated, but is exactly of the size as told
        // by the size argument.
        return 0;
    }
    auto collect = resp->request_->configuration_.tracingConfiguration.infoToCollect;

    // use operator[] to automatically generate DebugInfo
    switch (type) {
        case CURLINFO_TEXT: {
            std::string message(data, size);
            if (size > 0 && message[size - 1] == '\n') {
                message.resize(size - 1);
            }
            if (collect.textual) {
                resp->AppendDebugInfo({DebugEvent::TEXT, std::move(message)});
            }
        } break;
        case CURLINFO_HEADER_IN:
            resp->rcpExtendResponseInfo_->headerInSize += size;
            SET_DEBUG_INFO(resp, incomingHeader, HEADER_IN);
            break;
        case CURLINFO_HEADER_OUT: {
            resp->rcpExtendResponseInfo_->headerOutSize += size;
            ProcessHeaderOut(resp, data, size, collect.outgoingHeader);
        } break;
        case CURLINFO_DATA_IN:
            SET_DEBUG_INFO(resp, incomingData, DATA_IN);
            break;
        case CURLINFO_DATA_OUT:
            SET_DEBUG_INFO(resp, outgoingData, DATA_OUT);
            break;
        case CURLINFO_SSL_DATA_IN:
            SET_DEBUG_INFO(resp, incomingSslData, SSL_DATA_IN);
            break;
        case CURLINFO_SSL_DATA_OUT:
            SET_DEBUG_INFO(resp, outgoingSslData, SSL_DATA_OUT);
            break;
        case CURLINFO_END:
        default:
            break;
    }
    return 0;
}

void CurlRequestProxy::ProcessHeaderOut(Response *resp, const char *data, size_t size, bool outgoingHeader)
{
    std::string headerData;
    headerData.append(data, size);
    if (resp->headers_) {
        auto it = resp->headers_->find("content-length");
        if (it != resp->headers_->end()) {
            resp->rcpExtendResponseInfo_->responseContentLength = it->second;
        }
    }
    if (outgoingHeader) {
        headerData = headerData.substr(0, headerData.find(CommonUtils::HTTP_RESPONSE_HEADER_SEPARATOR));
        auto headers = CommonUtils::Split(headerData, "\r\n");
        for (const auto &header : headers) {
            resp->AppendDebugInfo({DebugEvent::HEADER_OUT, header});
        }
    }
}

CURLcode CurlRequestProxy::SetOptions(CURL *curl, const std::shared_ptr<Response> &resp)
{
    if (resp->request_ != nullptr &&
        resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onDataReceiveExt) {
        resp->bodyRecorder_ = std::make_shared<ToCallbackResponseBodyRecorder>(
            resp, curl, resp->request_->configuration_.tracingConfiguration.httpEventsHandler.onDataReceiveExt,
            resp->request_->configuration_.transferConfiguration.pausePolicy.receiving);
    } else if (resp->request_ != nullptr &&
               resp->request_->configuration_.tracingConfiguration.httpEventsHandler.simpleOnDataReceive) {
        resp->bodyRecorder_ = std::make_shared<ToSimpleCallbackResponseBodyRecorder>(resp);
    } else {
        resp->bodyRecorder_ = std::make_shared<ToMemoryResponseBodyRecorder>(resp);
    }

    // OnDataReceive should be set after bodyRecorder_.
    CURL_EASY_SET_OPTION(curl, CURLOPT_WRITEFUNCTION, OnDataReceive);
    CURL_EASY_SET_OPTION(curl, CURLOPT_WRITEDATA, resp.get());

    CURL_EASY_SET_OPTION(curl, CURLOPT_HEADERFUNCTION, OnHeaderReceive);
    CURL_EASY_SET_OPTION(curl, CURLOPT_HEADERDATA, resp.get());

    CURL_EASY_SET_OPTION(curl, CURLOPT_DEBUGFUNCTION, OnDebug);
    CURL_EASY_SET_OPTION(curl, CURLOPT_DEBUGDATA, resp.get());

    CURL_EASY_SET_OPTION(curl, CURLOPT_XFERINFOFUNCTION, OnProgress);
    CURL_EASY_SET_OPTION(curl, CURLOPT_XFERINFODATA, resp.get());
    CURL_EASY_SET_OPTION(curl, CURLOPT_NOPROGRESS, 0L);
    return CURLE_OK;
}

void CurlRequestProxy::Close()
{
    epollHandler_->Close();
}

void CurlRequestProxy::ReCreate()
{
    if (epollHandler_) {
        epollHandler_->ReCreate();
    }
}

void CurlRequestProxy::Cancel()
{
    if (epollHandler_) {
        epollHandler_->Cancel();
    }
}

void CurlRequestProxy::Cancel(const std::shared_ptr<Request> &request)
{
    if (request == nullptr) {
        return;
    }
    RCP_LOGI("Cancel request id = %{public}s", request->GetId().c_str());

    if (epollHandler_ && request->GetAssociatedData().has_value()) {
        epollHandler_->Cancel(std::any_cast<TransferId>(request->GetAssociatedData()));
    }
}

void CurlRequestProxy::Cancel(const std::list<std::shared_ptr<Request>> &requests)
{
    for (const auto &request : requests) {
        Cancel(request);
    }
}

void CurlRequestProxy::TimeInfoCallback(const std::shared_ptr<Response> &response)
{
    if (!response->timeInfo_.has_value()) {
        RCP_LOGD("Response timeinfo is nullptr");
        return;
    }
    if (response->request_) {
        auto eventsHandler = response->request_->configuration_.tracingConfiguration.httpEventsHandler;
        if (eventsHandler.onTimeInfo) {
            eventsHandler.onTimeInfo(response->timeInfo_);
        }
    }
}

void CurlRequestProxy::RegisterNetworkListenerOnce()
{
    if (!DefaultNetworkListener::HasRegistered()) {
        CommonUtils::RunInFfrtIfNotSdkOrRunSync(DefaultNetworkListener::RegisterDefaultNetworkListenerOnce,
                                                "RegisterDefaultNetworkListenerOnce");
    }
    if (!VpnNetworkListener::HasRegistered()) {
        CommonUtils::RunInFfrtIfNotSdkOrRunSync(VpnNetworkListener::RegisterVpnNetworkListenerOnce,
                                                "RegisterVpnNetworkListenerOnce");
    }
}

TransferStartedCallback CurlRequestProxy::MakeStartedCallback(const std::shared_ptr<Response> &resp)
{
    return [resp](const TransferId &transferId, CURL * /* easyHandle */) {
        RegisterNetworkListenerOnce();
        resp->rcpExtendResponseInfo_->networkInfo.networkInfoOnRequest =
            DefaultNetworkListener::GetDefaultNetworkInfoInListenedResult();

        if (resp && resp->request_) {
            const std::string stageQueue =
                CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::QUEUE, resp->request_->GetUrl());
            resp->request_->GetTrace().Tracepoint(stageQueue);
            RCP_LOGD("Started transfer = %{public}s request id = %{public}s", transferId.c_str(),
                     resp->request_->GetId().c_str());
        }
    };
}

TransferCanceledCallback CurlRequestProxy::MakeCanceledCallback(const std::shared_ptr<Response> &response)
{
    auto runner = runner_;
    return [response, runner](const TransferId &transferId, CURL *easyHandle) {
        auto request = response->GetRequest();
        const std::string stage =
            CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::POST_PROCESSING, request->GetUrl());
        request->GetTrace().Tracepoint(stage);
        RCP_LOGE("Cancelled transfer = %{public}s request id = %{public}s", transferId.c_str(),
                 request->GetId().c_str());

        if (request->configuration_.tracingConfiguration.httpEventsHandler.onCanceled) {
            request->configuration_.tracingConfiguration.httpEventsHandler.onCanceled();
        }

        response->OnCancel();
        CurlResponseParser::InitializeTimeInfo(response, easyHandle);

        if (response->responseCallback_) {
            auto jsSafe = [response] {
                TimeInfoCallback(response);
                Response::Callback(response, Error::RequestIsCanceled);
            };
            runner(jsSafe);
        }
    };
}

TransferReadWriteTimeoutCallback CurlRequestProxy::MakeTimeoutCallback(const std::shared_ptr<Response> &response)
{
    auto runner = runner_;
    return [response, runner](const TransferId &transferId, CURL *easyHandle) {
        auto request = response->GetRequest();
        const std::string stage =
            CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::POST_PROCESSING, request->GetUrl());
        request->GetTrace().Tracepoint(stage);
        RCP_LOGE("Timeout transfer = %{public}s request id = %{public}s", transferId.c_str(), request->GetId().c_str());
        CurlResponseParser::InitializeTimeInfo(response, easyHandle);

        if (response->responseCallback_) {
            auto jsSafe = [response] {
                TimeInfoCallback(response);
                Response::Callback(response, CurlErrorConvertor::ConvertErrorCode(CURLE_OPERATION_TIMEDOUT));
            };
            runner(jsSafe);
        }
    };
}

TransferErrorCallback CurlRequestProxy::MakeErrorCallback(const std::shared_ptr<Response> &response)
{
    auto runner = runner_;
    return [response, runner](CURL *easyHandle) {
        auto request = response->GetRequest();
        const std::string stage =
            CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::POST_PROCESSING, request->GetUrl());
        request->GetTrace().Tracepoint(stage);
        RCP_LOGD("MakeErrorCallback errorcode = %{public}d ", response->errCode_);
        if (response->responseCallback_) {
            auto jsSafe = [response] { Response::Callback(response, response->errCode_); };
            runner(jsSafe);
        }
    };
}

TransferAbortedCallback CurlRequestProxy::MakeAbortedCallback(const std::shared_ptr<Response> &response)
{
    auto runner = runner_;
    return [response, runner](const TransferId &transferId, CURL *easyHandle) {
        auto request = response->GetRequest();
        const std::string stage =
            CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::POST_PROCESSING, request->GetUrl());
        request->GetTrace().Tracepoint(stage);
        RCP_LOGE("Aborted transfer = %{public}s request id = %{public}s", transferId.c_str(), request->GetId().c_str());
        CurlResponseParser::InitializeTimeInfo(response, easyHandle);

        if (response->responseCallback_) {
            auto jsSafe = [response] {
                TimeInfoCallback(response);
                Response::Callback(response, response->errCode_);
            };
            runner(jsSafe);
        }
    };
}

std::function<void()> CurlRequestProxy::MakeJsSafeCallback(const std::shared_ptr<Response> &response)
{
    return [response] {
        if (response->request_) {
            response->headersHandler_->ReportHeaders();
            auto eventsHandler = response->request_->configuration_.tracingConfiguration.httpEventsHandler;
            if (eventsHandler.onDataEnd) {
                eventsHandler.onDataEnd();
            }
            if (eventsHandler.onTimeInfo) {
                eventsHandler.onTimeInfo(response->timeInfo_);
            }
            auto temp = CommonUtils::AtomicLoadShared(response->bodyRecorder_);
            if (temp) {
                auto recordedBytes = temp->GetRecordedBytesCount();
                response->progressReporter_->ReportProgress(static_cast<long>(recordedBytes));
            } else {
                RCP_LOGE("ReportProgress null");
            }
        }
        Response::Callback(response, response->errCode_);
    };
}

TransferDoneCallback CurlRequestProxy::MakeDoneCallback(const std::shared_ptr<Response> &response)
{
    auto runner = runner_;
    bool asyncRunner = asyncRunner_.load();
    auto responseParser = responseParser_;
    return [response, runner, responseParser, asyncRunner](const TransferId &transferId, CURLcode resultCode,
                                                           CURL *easyHandle, const TransferDoneInfo &info) {
        if (response && response->rcpExtendResponseInfo_->sock == 0) {
            response->rcpExtendResponseInfo_->sock = info.sock;
        }
        if (response && response->rcpExtendResponseInfo_->networkInfo.networkInfoOnStreamCreated == std::nullopt) {
            auto networkInfo =
                DefaultNetworkListener::GetDefaultNetworkInfoByFd(response->rcpExtendResponseInfo_->sock);
            response->rcpExtendResponseInfo_->networkInfo.networkInfoOnStreamCreated = networkInfo.info;
            response->rcpExtendResponseInfo_->clockTimeSecondOnStreamCreate = networkInfo.clockTimeS;
        }
        if (response && info.lastEpollAction) {
            response->rcpExtendResponseInfo_->lastEpollAction = info.lastEpollAction;
        }
        const std::string stage =
            CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::POST_PROCESSING, response->GetRequest()->GetUrl());
        response->GetRequest()->GetTrace().Tracepoint(stage);
        auto recordingFinishedCallback = [response, runner, responseParser, easyHandle,
                                          asyncRunner](CURLcode resultCode) {
            RCP_LOGD("Recording finished. Transfer result = %{public}s", curl_easy_strerror(resultCode));

            HandleCurlMsg(resultCode, easyHandle, response, responseParser);
            auto jsSafe = CurlRequestProxy::MakeJsSafeCallback(response);
            if (asyncRunner) {
                const std::string stageQueue =
                    CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::NAPI_QUEUE, response->request_->GetUrl());
                response->request_->GetTrace().Tracepoint(stageQueue);
            } else {
                response->request_->GetTrace().Finish();
            }
            runner(jsSafe);
        };
        auto body = CommonUtils::AtomicLoadShared(response->bodyRecorder_);
        body->TransferDone(resultCode, recordingFinishedCallback);
    };
}

void CurlRequestProxy::RunRequest(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback)
{
    if (request == nullptr) {
        RCP_LOGE("No request to run");
        responseCallback(nullptr, Error::Parameter);
        return;
    }

    if (!LoadHandler()) {
        RCP_LOGE("Session is closed");
        responseCallback(nullptr, Error::SessionClosed);
        return;
    }

    if (!CommonUtils::IsCleartextPermittedByUrl(request->GetUrl())) {
        RCP_LOGE("RunRequest prohibitionCleartext");
        responseCallback(nullptr, Error::ForbiddenCleartext);
        return;
    }

    RCP_LOGD("Run request id: %{public}s", request->GetId().c_str());

    auto response = std::make_shared<Response>(request);
    response->SetResponseCallback(responseCallback);
    response->SetSessionType(isDefaultSession_.load());

    auto startedCallback = MakeStartedCallback(response);
    auto doneCallback = MakeDoneCallback(response);
    auto canceledCallback = MakeCanceledCallback(response);
    auto abortedCallback = MakeAbortedCallback(response);

    auto weak = weak_from_this();
    auto handleResponseCallback = std::make_shared<std::function<void(void)>>(
        [weak, request, response, startedCallback, doneCallback, canceledCallback, abortedCallback,
         cookieRepoIdent = request->GetCookieRepoIdent()]() mutable {
            auto strong = weak.lock();
            if (!strong) {
                return;
            }
            TransferReadWriteTimeoutCallback timeoutCallback = nullptr;
            std::shared_ptr<Response> processResponse = nullptr;
            if (request->IsValidTimeout()) {
                response->timeoutTimer_ = std::make_shared<Synchronization::TimeoutTimer>();
                timeoutCallback = strong->MakeTimeoutCallback(response);
                processResponse = response;
            }

            TransferErrorCallback errorCallback;
            std::shared_ptr<Response> errorResponse;
            if (response->errCode_ != 0) {
                RCP_LOGE("Has error occur");
                errorCallback = strong->MakeErrorCallback(response);
                errorResponse = response;
            }

            auto curl = strong->GetCurlPointer(response);
            if (curl == nullptr) {
                RCP_LOGE("GetCurlPointer: curl is null, return ERROR_CODE_INTERNAL");
                return;
            }

            auto handler = strong->LoadHandler();
            if (!handler) {
                RCP_LOGE("handleResponseCallback: Session is closed");
                return;
            }

            auto transferId =
                handler->Process(curl, startedCallback, doneCallback, canceledCallback, abortedCallback,
                                 timeoutCallback, processResponse, errorCallback, errorResponse,
                                 std::move(cookieRepoIdent));
            request->AssociateData(transferId);
        });
    requestParser_->SendNonblockingRequest(response, handleResponseCallback);
}

void CurlRequestProxy::SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                                  SetCookiesCallback &&setCookiesCallback)
{
    if (epollHandler_) {
        epollHandler_->SetCookies(std::move(identifier), std::move(responseCookies), std::move(setCookiesCallback));
    } else {
        setCookiesCallback(Internal);
    }
}

void CurlRequestProxy::GetCookies(std::string &&identifier, GetCookiesCallback &&cookiesCallback)
{
    if (epollHandler_) {
        epollHandler_->GetCookies(std::move(identifier), std::move(cookiesCallback));
    } else {
        cookiesCallback(std::list<ResponseCookies>(), Internal);
    }
}

void CurlRequestProxy::HandleCurlMsg(CURLcode resultCode, CURL *handle, const std::shared_ptr<Response> &resp,
                                     const std::shared_ptr<ResponseParser> &responseParser)
{
    if (handle == nullptr) {
        return;
    }

    std::string taskId("none");
    if (resp && resp->request_) {
        taskId = resp->request_->id_;
    }
    const bool connectOnly = resp && resp->request_ && resp->request_->IsConnectOnly();
    // connect-only must not reject the JS promise: HTTPS often returns a curl SSL
    // code after TCP (and sometimes before PRIMARY_IP is filled).
    if (resultCode != CURLE_OK && !connectOnly) {
        auto proxyStatusCode = static_cast<long>(StatusCode::NONE);
        auto code = curl_easy_getinfo(handle, CURLINFO_HTTP_CONNECTCODE, &proxyStatusCode);
        resp->rcpExtendResponseInfo_->proxyStatusCode = proxyStatusCode;
        CurlResponseParser::DumpErrorInfo(resultCode, handle, taskId, resp);
        if (code == CURLE_OK && proxyStatusCode == static_cast<long>(StatusCode::PROXY_AUTH)) {
            resp->errCode_ = responseParser->Parse(resp, handle);
            resp->statusCode_ = StatusCode::PROXY_AUTH;
        } else {
            resp->errCode_ = CurlErrorConvertor::ConvertErrorCode(static_cast<uint32_t>(resultCode));
        }
    } else {
        if (connectOnly && resultCode != CURLE_OK) {
            RCP_LOGE("connect-only id=%{public}s curl result=%{public}d, parse as connected", taskId.c_str(),
                     resultCode);
        }
        resp->errCode_ = responseParser->Parse(resp, handle);
        if (connectOnly) {
            resp->errCode_ = 0;
        } else {
            HttpInterceptorMgr::GetInstance().ReportHttpResponse(handle, resp->headers_, resp->body_.data);
        }
    }
}

CURL *CurlRequestProxy::GetCurlPointer(const std::shared_ptr<Response> &response, uint32_t &errCode)
{
    auto data = requestParser_->Parse(response);
    if (!data.has_value()) {
        errCode = Error::NullPtr;
        return nullptr;
    }
    if (data.type() == typeid(uint32_t)) {
        errCode = std::any_cast<uint32_t>(data);
        return nullptr;
    }
    if (data.type() != typeid(CURL *)) {
        errCode = Error::NullPtr;
        return nullptr;
    }
    auto curl = std::any_cast<CURL *>(data);
    if (curl == nullptr) {
        errCode = Error::NullPtr;
        return nullptr;
    }
    auto code = SetOptions(curl, response);
    if (code != CURLE_OK) {
        errCode = CurlErrorConvertor::ConvertErrorCode(code);
        return nullptr;
    }
    return curl;
}

std::shared_ptr<Response> CurlRequestProxy::SyncRunRequest(const std::shared_ptr<Request> &request, uint32_t &errCode)
{
    if (request == nullptr) {
        errCode = Error::NullPtr;
        return nullptr;
    }
    if (!CommonUtils::IsCleartextPermittedByUrl(request->GetUrl())) {
        RCP_LOGE("SyncRunRequest prohibitionCleartext");
        errCode = Error::ForbiddenCleartext;
        return nullptr;
    }
    auto response = std::make_shared<Response>(request);
    CommonUtils::FrameExitTask _(Response::MakeExitCallback(response));
    auto curl = GetCurlPointer(response, errCode);
    if (curl == nullptr) {
        return nullptr;
    }
    static auto closeSocketCallback = +[](void *user, curl_socket_t fd) -> int {
        if (CommonUtils::FdsanCloseWithTag(fd) < 0) {
            DefaultNetworkListener::DeleteDefaultNetworkInfoByFd(fd);
            RCP_LOGE("Failed to close socket: %{public}d, errno: %{public}d", fd, errno);
        }
        return 0;
    };
    curl_easy_setopt(curl, CURLOPT_CLOSESOCKETDATA, nullptr);
    // https://curl.se/libcurl/c/CURLOPT_CLOSESOCKETFUNCTION.html
    curl_easy_setopt(curl, CURLOPT_CLOSESOCKETFUNCTION, closeSocketCallback);
    errCode = CurlErrorConvertor::ConvertErrorCode(curl_easy_perform(curl));
    if (errCode != static_cast<uint32_t>(CURLE_OK)) {
        return nullptr;
    }
    errCode = responseParser_->Parse(response, curl);
    if (errCode != static_cast<uint32_t>(CURLE_OK)) {
        return nullptr;
    }
    return response;
}

std::shared_ptr<Response> CurlRequestProxy::SyncRunRequest(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                           std::optional<ExtendResponseInfo> &info)
{
    if (request == nullptr) {
        errCode = Error::NullPtr;
        return nullptr;
    }
    if (!CommonUtils::IsCleartextPermittedByUrl(request->GetUrl())) {
        RCP_LOGE("SyncRunRequest info prohibitionCleartext");
        errCode = Error::ForbiddenCleartext;
        return nullptr;
    }
    auto response = std::make_shared<Response>(request);
    CommonUtils::FrameExitTask _(Response::MakeExitCallback(response));
    auto curl = GetCurlPointer(response, errCode);
    if (curl == nullptr) {
        return nullptr;
    }
    static auto closeSocketCallback = +[](void *user, curl_socket_t fd) -> int {
        if (CommonUtils::FdsanCloseWithTag(fd) < 0) {
            DefaultNetworkListener::DeleteDefaultNetworkInfoByFd(fd);
            RCP_LOGE("Failed to close socket: %{public}d, errno: %{public}d", fd, errno);
        }
        return 0;
    };
    curl_easy_setopt(curl, CURLOPT_CLOSESOCKETDATA, nullptr);
    // https://curl.se/libcurl/c/CURLOPT_CLOSESOCKETFUNCTION.html
    curl_easy_setopt(curl, CURLOPT_CLOSESOCKETFUNCTION, closeSocketCallback);
    // https://curl.se/libcurl/c/curl_easy_perform.html
    HandleCurlMsg(curl_easy_perform(curl), curl, response, responseParser_);
    errCode = response->errCode_;
    if (response->errCode_ != static_cast<uint32_t>(CURLE_OK)) {
        info = response->rcpExtendResponseInfo_;
        return nullptr;
    }
    return response;
}

void CurlRequestProxy::SetDefaultSessionFlag()
{
    isDefaultSession_.store(true);
    epollHandler_->SetDefaultSessionFlag();
}

void CurlRequestProxy::SetAsyncRunnerFlag()
{
    asyncRunner_ = true;
}
} // namespace OHOS::NetStackExt::Rcp

extern "C" __attribute__((constructor)) void CurlGlobalInit(void)
{
    RCP_LOGI("CurlGlobalInit");
    auto ret = curl_global_init(CURL_GLOBAL_ALL);
    if (ret != CURLE_OK) {
        RCP_LOGE("CurlGlobalInit failed %{public}d", static_cast<int>(ret));
    }
}

extern "C" __attribute__((destructor)) void CurlGlobalCleanup()
{
    RCP_LOGI("CurlGlobalCleanup");
    curl_global_cleanup();
    OHOS::NetStackExt::Rcp::DefaultNetworkListener::UnregisterDefaultNetworkListener();
    OHOS::NetStackExt::Rcp::VpnNetworkListener::UnregisterVpnNetworkListener();
}
