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

#include <future>

#include "rcp_native_log.h"
#include "rcp_native_common_utils.h"
#include "rcp/http_session.h"
#include "rcp/request_proxy.h"
#include "rcp/data_requester.h"
#include "rcp/data_recorder.h"
#include "rcp/default_network_listener.h"
#include "rcp/vpn_network_listener.h"

namespace OHOS::NetStackExt::Rcp {
void HttpSession::ReCreate()
{
    if (requestProxy_) {
        requestProxy_->ReCreate();
    }
}

void HttpSession::Close()
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return;
    }
    requestProxy_->Close();
    if (configuration_.sessionListener.onClosed) {
        configuration_.sessionListener.onClosed();
    }
    isClosed_ = true;
}

std::string HttpSession::GetId() const
{
    return id_;
}

SessionConfiguration HttpSession::GetConfiguration() const
{
    return configuration_;
}

void HttpSession::Cancel()
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return;
    }
    requestProxy_->Cancel();
    if (configuration_.sessionListener.onCanceled) {
        configuration_.sessionListener.onCanceled();
    }
}

void HttpSession::Cancel(const std::shared_ptr<Request> &request)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return;
    }
    requestProxy_->Cancel(request);
}

void HttpSession::Cancel(const std::list<std::shared_ptr<Request>> &requests)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return;
    }
    requestProxy_->Cancel(requests);
}

std::shared_ptr<HttpHandler> HttpSession::MakeInterceptorChain()
{
    auto prevHandler = httpHandler_;
    auto interceptors = configuration_.interceptors.httpInterceptors;
    interceptors.reverse();
    for (const auto &interceptor : interceptors) {
        if (interceptor) {
            prevHandler = std::make_shared<HttpInterceptorBasedHandler>(interceptor, prevHandler);
        }
    }
    return prevHandler;
}

std::shared_ptr<SyncHttpHandler> HttpSession::MakeSyncInterceptorChain()
{
    auto prevHandler = syncHttpHandler_;
    auto syncInterceptors = configuration_.interceptors.syncHttpInterceptors;
    syncInterceptors.reverse();
    for (const auto &interceptor : syncInterceptors) {
        if (interceptor) {
            prevHandler = std::make_shared<SyncHttpInterceptorBasedHandler>(interceptor, prevHandler);
        }
    }
    return prevHandler;
}

std::shared_ptr<HttpHandler> HttpSession::MakeInterceptorChain(std::list<std::shared_ptr<HttpInterceptor>> interceptors)
{
    auto prevHandler = httpHandler_;
    interceptors.reverse();
    for (const auto &interceptor : interceptors) {
        if (interceptor) {
            prevHandler = std::make_shared<HttpInterceptorBasedHandler>(interceptor, prevHandler);
        }
    }
    return prevHandler;
}

std::shared_ptr<SyncHttpHandler> HttpSession::MakeSyncInterceptorChain(
    std::list<std::shared_ptr<SyncHttpInterceptor>> syncInterceptors)
{
    auto prevHandler = syncHttpHandler_;
    syncInterceptors.reverse();
    for (const auto &interceptor : syncInterceptors) {
        if (interceptor) {
            prevHandler = std::make_shared<SyncHttpInterceptorBasedHandler>(interceptor, prevHandler);
        }
    }
    return prevHandler;
}

void HttpSession::HttpHandlerImpl::Handle(const std::shared_ptr<Request> &request,
                                          const ResponseCallback &responseCallback)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return;
    }
    requestProxy_->RunRequest(request, responseCallback);
}

void HttpSession::SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                             SetCookiesCallback &&setCookiesCallback)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        setCookiesCallback(Internal);
        return;
    }
    requestProxy_->SetCookies(std::move(identifier), std::move(responseCookies), std::move(setCookiesCallback));
}

void HttpSession::GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        getCookiesCallback(std::list<ResponseCookies>(), Internal);
        return;
    }
    requestProxy_->GetCookies(std::move(identifier), std::move(getCookiesCallback));
}

std::shared_ptr<Response> HttpSession::SyncHttpHandlerImpl::Handle(const std::shared_ptr<Request> &request,
                                                                   uint32_t &errCode)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return nullptr;
    }
    return requestProxy_->SyncRunRequest(request, errCode);
}

std::shared_ptr<Response> HttpSession::SyncHttpHandlerImpl::Handle(const std::shared_ptr<Request> &request,
                                                                   uint32_t &errCode,
                                                                   std::optional<ExtendResponseInfo> &info)
{
    if (requestProxy_ == nullptr) {
        RCP_LOGE("request proxy is nullptr");
        return nullptr;
    }
    return requestProxy_->SyncRunRequest(request, errCode, info);
}

OnDataReceiveExtCallback HttpSession::MakeOnDataReceiveExtCallback(const OnDataReceiveCallback &onDataReceiveCallback)
{
    return [onDataReceiveCallback](const std::shared_ptr<std::string> &data,
                                   const DeferredDataReceiveCallbackResultCallback &deferredResultCallback) {
        auto recoder = std::make_shared<DataRecorder>(onDataReceiveCallback);
        recoder->RecordData(data, deferredResultCallback);
    };
}

void HttpSession::SetOnDataReceiveExtCallbackForRequest(const std::shared_ptr<Request> &request)
{
    if (request && request->configuration_.tracingConfiguration.httpEventsHandler.onDataReceive &&
        !request->configuration_.tracingConfiguration.httpEventsHandler.onDataReceiveExt) {
        request->configuration_.tracingConfiguration.httpEventsHandler.onDataReceiveExt =
            MakeOnDataReceiveExtCallback(request->configuration_.tracingConfiguration.httpEventsHandler.onDataReceive);
    }
}

GetDataExtCallback HttpSession::MakeGetDataExtCallback(const GetDataCallback &getDataCallback)
{
    return [getDataCallback](size_t maxSize, long timeoutMs,
                             const DeferredDataRequestResultCallback &deferredResultCallback) -> DataRequestResult {
        auto requester = std::make_shared<DataRequester>(getDataCallback);
        return requester->RequestData(maxSize, timeoutMs, deferredResultCallback);
    };
}

void HttpSession::SetGetDataExtCallbackForRequest(const std::shared_ptr<Request> &request)
{
    if (!request || !request->content_) {
        return;
    }
    if (request->content_->GetType() == typeid(GetDataCallback)) {
        request->content_->SetGetDataExtCallback(MakeGetDataExtCallback((request->content_->ToGetDataCallback())));
        return;
    }

    if (request->content_->GetType() != typeid(std::shared_ptr<MultipartForm>)) {
        return;
    }

    auto sourceForm = request->content_->ToMultipartForm();
    if (!sourceForm) {
        return;
    }
    for (const auto &[name, fieldItem] : sourceForm->fields) {
        for (const auto &field : fieldItem) {
            if (field.GetType() != typeid(FormFieldFileValue)) {
                continue;
            }
            auto fileForm = field.ToFormFieldFileValue();
            if (fileForm.contentOrPath->GetType() != typeid(GetDataCallback)) {
                continue;
            }
            fileForm.contentOrPath->SetGetDataExtCallback(
                MakeGetDataExtCallback(fileForm.contentOrPath->ToGetDataCallback()));
        }
    }
}

/*
 * We choose to add request interceptors to the session interceptors
 * */
void HttpSession::Fetch(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback)
{
    auto wrapCallback = [responseCallback](const std::shared_ptr<Response> &response, uint32_t errCode) {
        if (response) {
            if (errCode != 0) {
                responseCallback(nullptr, errCode);
                return;
            }
            responseCallback(response, 0);
            return;
        }
        if (errCode != 0) {
            responseCallback(nullptr, errCode);
            return;
        }
        responseCallback(nullptr, Internal);
    };
    if (isClosed_) {
        wrapCallback(nullptr, Error::SessionClosed);
        return;
    }
    SetOnDataReceiveExtCallbackForRequest(request);
    SetGetDataExtCallbackForRequest(request);
    auto handler = MakeInterceptorChain(configuration_.interceptors.httpInterceptors);
    handler->Handle(request, wrapCallback);
}

void HttpSession::FetchWithInfo(const std::shared_ptr<Request> &request,
                                const ResponseCallbackWithInfo &responseCallback)
{
    auto wrapCallback = [responseCallback](const std::shared_ptr<Response> &response, uint32_t errCode) {
        if (response) {
            if (errCode != 0) {
                responseCallback(nullptr, errCode, response->GetExtendResponseInfo());
                return;
            }
            responseCallback(response, 0, std::nullopt);
            return;
        }
        if (errCode != 0) {
            responseCallback(nullptr, errCode, std::nullopt);
            return;
        }
        responseCallback(nullptr, Internal, std::nullopt);
    };
    if (isClosed_) {
        wrapCallback(nullptr, Error::SessionClosed);
        return;
    }
    SetOnDataReceiveExtCallbackForRequest(request);
    SetGetDataExtCallbackForRequest(request);
    auto handler = MakeInterceptorChain(configuration_.interceptors.httpInterceptors);
    handler->Handle(request, wrapCallback);
}

void HttpSession::SetDefaultConfiguration(const std::shared_ptr<Request> &request,
                                          const std::optional<Configuration> &configuration,
                                          const std::function<std::shared_ptr<Headers>()> &headersMaker)
{
    if (configuration.has_value()) {
        request->SetConfiguration(configuration.value());
    } else {
        request->SetConfiguration(configuration_.requestConfiguration);
    }
    if (configuration_.headers) {
        request->SetHeaders(configuration_.headers);
    } else {
        if (headersMaker) {
            request->SetHeaders(headersMaker());
        }
    }
    if (configuration_.cookies) {
        request->SetRequestCookies(configuration_.cookies.value());
    }
}

void HttpSession::Get(const Url &url, const std::optional<Configuration> &configuration,
                      const ResponseCallback &responseCallback)
{
    auto request = std::make_shared<Request>(url);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForGet);
    Fetch(request, responseCallback);
}

void HttpSession::Post(const Url &url, const std::shared_ptr<RequestContent> &content,
                       const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::POST);
    request->SetContent(content);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForPost);
    Fetch(request, responseCallback);
}

void HttpSession::Put(const Url &url, const std::shared_ptr<RequestContent> &content,
                      const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::PUT);
    request->SetContent(content);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForPut);
    Fetch(request, responseCallback);
}

void HttpSession::Head(const Url &url, const std::optional<Configuration> &configuration,
                       const ResponseCallback &responseCallback)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::HEAD);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForHead);
    Fetch(request, responseCallback);
}

void HttpSession::Delete(const Url &url, const std::optional<Configuration> &configuration,
                         const ResponseCallback &responseCallback)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::DELETE);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForDelete);
    Fetch(request, responseCallback);
}

/*
 * We choose to add request interceptors to the session interceptors
 * */
std::shared_ptr<Response> HttpSession::FetchSync(const std::shared_ptr<Request> &request, uint32_t &errCode)
{
    if (isClosed_) {
        errCode = Error::SessionClosed;
        return nullptr;
    }
    SetOnDataReceiveExtCallbackForRequest(request);
    SetGetDataExtCallbackForRequest(request);
    auto handler = MakeSyncInterceptorChain(configuration_.interceptors.syncHttpInterceptors);
    auto response = handler->Handle(request, errCode);
    return response;
}

std::shared_ptr<Response> HttpSession::FetchSync(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                 std::optional<ExtendResponseInfo> &info)
{
    if (isClosed_) {
        errCode = Error::SessionClosed;
        return nullptr;
    }
    SetOnDataReceiveExtCallbackForRequest(request);
    SetGetDataExtCallbackForRequest(request);
    auto handler = MakeSyncInterceptorChain(configuration_.interceptors.syncHttpInterceptors);
    auto response = handler->Handle(request, errCode, info);
    return response;
}

std::shared_ptr<Response> HttpSession::GetSync(const Url &url, const std::optional<Configuration> &configuration,
                                               uint32_t &errCode)
{
    auto request = std::make_shared<Request>(url);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForGet);
    return FetchSync(request, errCode);
}

std::shared_ptr<Response> HttpSession::PostSync(const Url &url, const std::shared_ptr<RequestContent> &content,
                                                const std::optional<Configuration> &configuration, uint32_t &errCode)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::POST);
    request->SetContent(content);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForPost);
    return FetchSync(request, errCode);
}

std::shared_ptr<Response> HttpSession::PutSync(const Url &url, const std::shared_ptr<RequestContent> &content,
                                               const std::optional<Configuration> &configuration, uint32_t &errCode)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::PUT);
    request->SetContent(content);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForPut);
    return FetchSync(request, errCode);
}

std::shared_ptr<Response> HttpSession::HeadSync(const Url &url, const std::optional<Configuration> &configuration,
                                                uint32_t &errCode)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::HEAD);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForHead);
    return FetchSync(request, errCode);
}

std::shared_ptr<Response> HttpSession::DeleteSync(const Url &url, const std::optional<Configuration> &configuration,
                                                  uint32_t &errCode)
{
    auto request = std::make_shared<Request>(url);
    request->SetMethod(HttpMethod::DELETE);
    SetDefaultConfiguration(request, configuration, Headers::MakeDefaultHeadersForDelete);
    return FetchSync(request, errCode);
}

HttpSession::~HttpSession()
{
    DefaultNetworkListener::UnregisterDefaultNetworkListenerForSession(defaultNetworkListenerId_);
    RCP_LOGD("~HttpSession count %{public}u", sessionCount_.load());
    if (--sessionCount_ == 0) {
        if (DefaultNetworkListener::HasRegistered()) {
            CommonUtils::RunInFfrtIfNotSdkOrRunSync(DefaultNetworkListener::UnregisterDefaultNetworkListener,
                                                    "UnregisterDefaultNetworkListener");
        }
        if (VpnNetworkListener::HasRegistered()) {
            CommonUtils::RunInFfrtIfNotSdkOrRunSync(VpnNetworkListener::UnregisterVpnNetworkListener,
                                                    "UnregisterVpnNetworkListener");
        }
    }
    RCP_LOGD("Session %{public}s destroyed", id_.c_str());
}

HttpSession::HttpSession(std::string id, SessionConfiguration configuration, std::shared_ptr<RequestProxy> proxy)
    : id_(std::move(id)), configuration_(std::move(configuration)), requestProxy_(std::move(proxy))
{
    // ffrt use thread_local, to ensure ffrt thread_local is generated before http_session
    std::call_once(onceFlag_, [] { CommonUtils::RunInFfrtIfNotSdkOrRunSync([] {}, "HttpVoidFunc"); });
    ++sessionCount_;
    RCP_LOGD("HttpSession count %{public}u", sessionCount_.load());
    httpHandler_ = std::make_shared<HttpHandlerImpl>(requestProxy_);
    httpHandler_ = MakeInterceptorChain();
    syncHttpHandler_ = std::make_shared<SyncHttpHandlerImpl>(requestProxy_);
    syncHttpHandler_ = MakeSyncInterceptorChain();
}

HttpSession::HttpSession(SessionConfiguration configuration, std::shared_ptr<RequestProxy> proxy)
    : id_(SessionFactory::GenerateId()), configuration_(std::move(configuration)), requestProxy_(std::move(proxy))
{
    // ffrt use thread_local, to ensure ffrt thread_local is generated before http_session
    std::call_once(onceFlag_, [] { CommonUtils::RunInFfrtIfNotSdkOrRunSync([] {}, "SessionVoidFunc"); });
    ++sessionCount_;
    RCP_LOGD("HttpSession count %{public}u", sessionCount_.load());
    httpHandler_ = std::make_shared<HttpHandlerImpl>(requestProxy_);
    httpHandler_ = MakeInterceptorChain();
    syncHttpHandler_ = std::make_shared<SyncHttpHandlerImpl>(requestProxy_);
    syncHttpHandler_ = MakeSyncInterceptorChain();
}

void HttpSession::SetDefaultNetworkListenerId(uint64_t id)
{
    defaultNetworkListenerId_ = id;
}

void HttpSession::SetDefaultSessionFlag()
{
    requestProxy_->SetDefaultSessionFlag();
}

void HttpSession::SetAsyncRunnerFlag()
{
    requestProxy_->SetAsyncRunnerFlag();
}
} // namespace OHOS::NetStackExt::Rcp