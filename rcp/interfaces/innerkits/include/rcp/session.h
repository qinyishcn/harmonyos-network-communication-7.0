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

#ifndef REMOTE_COMMUNICATION_SESSION_H
#define REMOTE_COMMUNICATION_SESSION_H

#include <memory>
#include <optional>
#include <utility>

#include "connection_configuration.h"
#include "request.h"
#include "request_proxy.h"
#include "response.h"

namespace OHOS::NetStackExt::Rcp {
/*
 * export interface SessionConfiguration extends HttpMessageHandling {
 *     baseAddress?: URLOrString;
 *     assumesHTTP3Capable?: boolean;
 *     headers?: Headers;
 * }
 * */

struct SessionListener {
    std::function<void()> onClosed;
    std::function<void()> onCanceled;
};

enum class SessionPathPreference {
    AUTO,
    CELLULAR_IF_COULD,
    MPTCP,
};
struct SessionConfiguration {
    InterceptorsConfiguration interceptors;
    Configuration requestConfiguration;
    // It's hard to implement in cpp code, so forget it, in fact, url is generated in Ts layer
    std::optional<Url> baseAddress;
    std::shared_ptr<Headers> headers;
    std::optional<RequestCookies> cookies;
    SessionListener sessionListener;
    ConnectionConfiguration connectionConfiguration;
    SessionPathPreference sessionPathPreference = SessionPathPreference::AUTO;
};

/*
 * export interface Session {
 *     get Id(): string;
 *     get configuration(): SessionConfiguration;
 *     fetch(request: Request): Promise<Response>;
 *     get(url: URLOrString): Promise<Response>;
 *     post(url: URLOrString, content: RequestContent, options?: HttpMessageHandling): Promise<Response>;
 *     put(url: URLOrString, content: RequestContent, options?: HttpMessageHandling): Promise<Response>;
 *     head(url: URLOrString): Promise<Response>;
 *     delete(url: URLOrString): Promise<Response>;
 *     cancel(requestToCancel?: Request): void;
 *     close(): void;
 *     onCanceled?: () => void;
 * }
 * */

class Session {
public:
    [[nodiscard]] virtual SessionConfiguration GetConfiguration() const = 0;
    [[nodiscard]] virtual std::string GetId() const = 0;
    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> FetchSync(const std::shared_ptr<Request> &request,
                                                              uint32_t &errCode) = 0;

    [[nodiscard]] virtual std::shared_ptr<Response> FetchSync(const std::shared_ptr<Request> &request,
                                                              uint32_t &errCode,
                                                              std::optional<ExtendResponseInfo> &info) = 0;

    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> GetSync(const Url &url,
                                                            const std::optional<Configuration> &configuration,
                                                            uint32_t &errCode) = 0;
    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> PostSync(const Url &url,
                                                             const std::shared_ptr<RequestContent> &content,
                                                             const std::optional<Configuration> &configuration,
                                                             uint32_t &errCode) = 0;
    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> PutSync(const Url &url,
                                                            const std::shared_ptr<RequestContent> &content,
                                                            const std::optional<Configuration> &configuration,
                                                            uint32_t &errCode) = 0;
    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> HeadSync(const Url &url,
                                                             const std::optional<Configuration> &configuration,
                                                             uint32_t &errCode) = 0;
    [[deprecated("Use FetchSync with ExtendResponseInfo")]]
    [[nodiscard]] virtual std::shared_ptr<Response> DeleteSync(const Url &url,
                                                               const std::optional<Configuration> &configuration,
                                                               uint32_t &errCode) = 0;
    [[deprecated("Use FetchWithInfo")]]
    virtual void Fetch(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) = 0;

    virtual void FetchWithInfo(const std::shared_ptr<Request> &request,
                               const ResponseCallbackWithInfo &responseCallback) = 0;

    [[deprecated("Use FetchWithInfo")]]
    virtual void Get(const Url &url, const std::optional<Configuration> &configuration,
                     const ResponseCallback &responseCallback) = 0;
    [[deprecated("Use FetchWithInfo")]]
    virtual void Post(const Url &url, const std::shared_ptr<RequestContent> &content,
                      const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback) = 0;
    [[deprecated("Use FetchWithInfo")]]
    virtual void Put(const Url &url, const std::shared_ptr<RequestContent> &content,
                     const std::optional<Configuration> &configuration, const ResponseCallback &responseCallback) = 0;
    [[deprecated("Use FetchWithInfo")]]
    virtual void Head(const Url &url, const std::optional<Configuration> &configuration,
                      const ResponseCallback &responseCallback) = 0;
    [[deprecated("Use FetchWithInfo")]]
    virtual void Delete(const Url &url, const std::optional<Configuration> &configuration,
                        const ResponseCallback &responseCallback) = 0;

    virtual void Cancel(const std::shared_ptr<Request> &request) = 0;
    virtual void Cancel(const std::list<std::shared_ptr<Request>> &requests) = 0;
    virtual void Cancel() = 0;
    virtual void Close() = 0;
    virtual void ReCreate() = 0;
    virtual void SetDefaultNetworkListenerId(uint64_t id) = 0;
    virtual void SetAsyncRunnerFlag() = 0;
    virtual void SetDefaultSessionFlag() = 0;
    virtual void SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                            SetCookiesCallback &&setCookiesCallback) = 0;
    virtual void GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback) = 0;
    virtual ~Session() = default;
};

class SessionFactory {
public:
    static std::string GenerateId();
    static std::shared_ptr<Session> GetDefaultSessionRef();
    [[nodiscard]] virtual std::shared_ptr<Session> CreateSession(const std::string &id,
                                                                 const SessionConfiguration &configuration) = 0;
    [[nodiscard]] virtual std::shared_ptr<Session> CreateSession(const std::string &id,
                                                                 const SessionConfiguration &configuration,
                                                                 const std::shared_ptr<RequestProxy> &proxy) = 0;
    [[nodiscard]] virtual std::shared_ptr<Session> CreateSession(const SessionConfiguration &configuration) = 0;
    [[nodiscard]] virtual std::shared_ptr<Session> CreateSession(const SessionConfiguration &configuration,
                                                                 const std::shared_ptr<RequestProxy> &proxy) = 0;
    virtual ~SessionFactory() = default;
private:
    static inline std::weak_ptr<Session> defaultSessionPtr;
    static inline std::mutex defaultSessionMutex;
};

class DefaultSessionFactory : public SessionFactory {
public:
    [[nodiscard]] std::shared_ptr<Session> CreateSession(const std::string &id,
                                                         const SessionConfiguration &configuration) override;
    [[nodiscard]] std::shared_ptr<Session> CreateSession(const std::string &id,
                                                         const SessionConfiguration &configuration,
                                                         const std::shared_ptr<RequestProxy> &proxy) override;
    [[nodiscard]] std::shared_ptr<Session> CreateSession(const SessionConfiguration &configuration) override;
    [[nodiscard]] std::shared_ptr<Session> CreateSession(const SessionConfiguration &configuration,
                                                         const std::shared_ptr<RequestProxy> &proxy) override;
    ~DefaultSessionFactory() override = default;
    explicit DefaultSessionFactory(const CallbackRunner &runner);

private:
    CallbackRunner runner_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_SESSION_H
