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

#ifndef REMOTE_COMMUNICATION_REQUEST_H
#define REMOTE_COMMUNICATION_REQUEST_H

#include <atomic>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <utility>

#include "configuration.h"
#include "http_options.h"
#include "request_content.h"
#include "request_tracer.h"

namespace OHOS::NetStackExt::Rcp {
class CurlResponseParser;
class CurlRequestProxy;
class CurlRequestParser;
struct FetchContextNapiParser;
class Request : public std::enable_shared_from_this<Request> {
public:
    friend class CurlResponseParser;
    friend class CurlRequestProxy;
    friend class CurlRequestParser;
    friend struct CurlGetDataCallbackContent;
    friend struct FetchContextNapiParser;
    friend class EpollMultiDriver;
    friend class ToSimpleCallbackResponseBodyRecorder;
    friend class Response;
    friend class HttpSession;
    static std::string GenerateId();

    Request() = delete;
    Request(std::string id, Url url)
        : id_(std::move(id)),
          url_(std::move(url)),
          method_(HttpMethod::GET),
          trace_(id_) {}
    explicit Request(Url url) : Request(GenerateId(), std::move(url)) {}
    ~Request();
    void SetUrl(const std::string &url);
    void SetMethod(const std::string &method);
    void SetContent(const std::shared_ptr<RequestContent> &content);
    void SetHeaders(const std::shared_ptr<Headers> &headers);
    void AddHeader(const std::string &name, const std::string &value);
    void SetRequestCookies(const RequestCookies &cookies);
    void SetTransferRange(const TransferRange &range);
    void SetConfiguration(const Configuration &configuration);
    void SetConnectOnly(bool connectOnly);
    void AssociateData(const std::any &data);
    void SetCookiesIdentifier(std::string &&identifier);
    void SetSessionPathPreference(PathPreference &&pathPreference);
    std::string &GetCookieRepoIdent();
    [[nodiscard]] std::string GetId() const;
    [[nodiscard]] Url GetUrl() const;
    [[nodiscard]] std::string GetMethod();
    [[nodiscard]] std::shared_ptr<RequestContent> GetContent();
    [[nodiscard]] std::shared_ptr<Headers> GetHeaders();
    [[nodiscard]] RequestCookies GetRequestCookies() const;
    [[nodiscard]] TransferRange GetTransferRange() const;
    [[nodiscard]] Configuration GetConfiguration() const;
    [[nodiscard]] std::any GetAssociatedData() const;
    [[nodiscard]] bool IsValidTimeout() const;
    [[nodiscard]] RequestTracer::Trace &GetTrace();
    [[nodiscard]] bool IsConnectOnly() const;

private:
    const std::string id_;
    Url url_;
    std::string method_;
    std::shared_ptr<Headers> headers_;
    std::string cookieRepoIdentifier_;
    // content is large, use ptr.
    std::shared_ptr<RequestContent> content_;
    RequestCookies cookies_;
    TransferRange transferRange_;
    Configuration configuration_;
    std::any associatedData_;
    RequestTracer::Trace trace_;
    mutable std::shared_mutex associatedDataMutex_;
    bool connectOnly_ = false;
    int32_t netId_ = -1;
};

class RequestParser {
public:
    [[nodiscard]] virtual std::any Parse(const std::shared_ptr<Response> &response) = 0;
    using RequestCallback = std::shared_ptr<std::function<void(void)>>;
    virtual int32_t SendNonblockingRequest(const std::shared_ptr<Response> &response,
                                           const RequestCallback &requestCallback) = 0;
    virtual ~RequestParser() = default;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_REQUEST_H
