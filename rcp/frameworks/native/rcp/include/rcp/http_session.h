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

#ifndef REMOTE_COMMUNICATION_HTTP_SESSION_H
#define REMOTE_COMMUNICATION_HTTP_SESSION_H

#include <atomic>

#include "rcp/session.h"

namespace OHOS::NetStackExt::Rcp {
class DefaultSessionFactory;
struct SessionContextNapiParser;
struct SessionListenerRefNapiParser;
class HttpSession : public Session {
public:
    HttpSession() = delete;
    ~HttpSession() override;
    friend class DefaultSessionFactory;
    friend struct SessionContextNapiParser;
    friend struct SessionListenerRefNapiParser;

    [[nodiscard]] SessionConfiguration GetConfiguration() const override;
    [[nodiscard]] std::string GetId() const override;
    [[nodiscard]] std::shared_ptr<Response> FetchSync(const std::shared_ptr<Request> &request,
                                                      uint32_t &errCode) override;
    [[nodiscard]] std::shared_ptr<Response> FetchSync(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                      std::optional<ExtendResponseInfo> &info) override;
    [[nodiscard]] std::shared_ptr<Response> GetSync(const Url &url, const std::optional<Configuration> &configuration,
                                                    uint32_t &errCode) override;
    [[nodiscard]] std::shared_ptr<Response> PostSync(const Url &url, const std::shared_ptr<RequestContent> &content,
                                                     const std::optional<Configuration> &configuration,
                                                     uint32_t &errCode) override;
    [[nodiscard]] std::shared_ptr<Response> PutSync(const Url &url, const std::shared_ptr<RequestContent> &content,
                                                    const std::optional<Configuration> &configuration,
                                                    uint32_t &errCode) override;
    [[nodiscard]] std::shared_ptr<Response> HeadSync(const Url &url, const std::optional<Configuration> &configuration,
                                                     uint32_t &errCode) override;
    [[nodiscard]] std::shared_ptr<Response> DeleteSync(const Url &url,
                                                       const std::optional<Configuration> &configuration,
                                                       uint32_t &errCode) override;
    void Fetch(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) override;
    void FetchWithInfo(const std::shared_ptr<Request> &request,
                       const ResponseCallbackWithInfo &responseCallback) override;
    void Get(const Url &url, const std::optional<Configuration> &configuration,
             const ResponseCallback &responseCallback) override;
    void Post(const Url &url, const std::shared_ptr<RequestContent> &content,
              const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback) override;
    void Put(const Url &url, const std::shared_ptr<RequestContent> &content,
             const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback) override;
    void Head(const Url &url, const std::optional<Configuration> &configuration,
              const ResponseCallback &responseCallback) override;
    void Delete(const Url &url, const std::optional<Configuration> &configuration,
                const ResponseCallback &responseCallback) override;
    void Cancel(const std::shared_ptr<Request> &request) override;
    void Cancel(const std::list<std::shared_ptr<Request>> &requests) override;
    void Cancel() override;
    void Close() override;
    void ReCreate() override;
    void SetDefaultNetworkListenerId(uint64_t id) override;
    void SetAsyncRunnerFlag() override;
    void SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                    SetCookiesCallback &&setCookiesCallback) override;
    void GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback) override;

private:
    [[nodiscard]] static OnDataReceiveExtCallback MakeOnDataReceiveExtCallback(
        const OnDataReceiveCallback &onDataReceiveCallback);
    static void SetOnDataReceiveExtCallbackForRequest(const std::shared_ptr<Request> &request);
    [[nodiscard]] static GetDataExtCallback MakeGetDataExtCallback(const GetDataCallback &getDataCallback);
    static void SetGetDataExtCallbackForRequest(const std::shared_ptr<Request> &request);

    void SetDefaultSessionFlag() override;

    class SyncHttpHandlerImpl : public SyncHttpHandler {
    public:
        SyncHttpHandlerImpl() = delete;
        explicit SyncHttpHandlerImpl(std::shared_ptr<RequestProxy> proxy) : requestProxy_(std::move(proxy)) {}
        [[nodiscard]] std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request,
                                                       uint32_t &errCode) override;
        [[nodiscard]] std::shared_ptr<Response> Handle(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                                       std::optional<ExtendResponseInfo> &info) override;
        ~SyncHttpHandlerImpl() override = default;

    private:
        std::shared_ptr<RequestProxy> requestProxy_;
    };

    class HttpHandlerImpl : public HttpHandler {
    public:
        HttpHandlerImpl() = delete;
        explicit HttpHandlerImpl(std::shared_ptr<RequestProxy> proxy) : requestProxy_(std::move(proxy)) {}
        void Handle(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) override;
        ~HttpHandlerImpl() override = default;

    private:
        std::shared_ptr<RequestProxy> requestProxy_;
    };

public:
    HttpSession(std::string id, SessionConfiguration configuration, std::shared_ptr<RequestProxy> proxy);
    HttpSession(SessionConfiguration configuration, std::shared_ptr<RequestProxy> proxy);

private:
    void SetDefaultConfiguration(const std::shared_ptr<Request> &request,
                                 const std::optional<Configuration> &configuration,
                                 const std::function<std::shared_ptr<Headers>()> &headersMaker);
    [[nodiscard]] std::shared_ptr<HttpHandler> MakeInterceptorChain();
    [[nodiscard]] std::shared_ptr<SyncHttpHandler> MakeSyncInterceptorChain();
    [[nodiscard]] std::shared_ptr<HttpHandler> MakeInterceptorChain(
        std::list<std::shared_ptr<HttpInterceptor>> interceptors);
    [[nodiscard]] std::shared_ptr<SyncHttpHandler> MakeSyncInterceptorChain(
        std::list<std::shared_ptr<SyncHttpInterceptor>> syncInterceptors);

    thread_local static inline std::once_flag onceFlag_;
    static inline std::atomic_uint32_t sessionCount_ = 0;

    std::string id_;
    SessionConfiguration configuration_;
    std::shared_ptr<RequestProxy> requestProxy_;
    std::shared_ptr<HttpHandler> httpHandler_;
    std::shared_ptr<SyncHttpHandler> syncHttpHandler_;
    std::atomic_bool isClosed_ = false;
    std::atomic_uint64_t defaultNetworkListenerId_ = 0;
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_HTTP_SESSION_H */
