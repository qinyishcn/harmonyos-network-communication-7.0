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

#include <atomic>

#include "rcp/curl/curl_request_proxy.h"
#include "rcp/curl/curl_request_parser.h"
#include "rcp/curl/curl_response_parser.h"
#include "rcp/http_session.h"
#include "rcp/default_network_listener.h"

namespace OHOS::NetStackExt::Rcp {

std::string SessionFactory::GenerateId()
{
    static std::atomic<uint64_t> id = 0;
    return std::to_string(id++);
}

std::shared_ptr<Session> SessionFactory::GetDefaultSessionRef()
{
    static const SessionConfiguration sessionConfiguration;
    std::lock_guard lock(defaultSessionMutex);
    auto defaultSession = defaultSessionPtr.lock();
    if (defaultSession == nullptr) {
        RCP_LOGI("GetDefaultSessionRef init defaultSession");
        defaultSession = std::make_unique<DefaultSessionFactory>(nullptr)->CreateSession(sessionConfiguration);
        defaultSession->SetAsyncRunnerFlag();
        defaultSession->SetDefaultSessionFlag();
        defaultSessionPtr = defaultSession;
    }
    return defaultSession;
}

static std::shared_ptr<CurlRequestParser> g_requestParser = std::make_shared<CurlRequestParser>();
static std::shared_ptr<CurlResponseParser> g_responseParser = std::make_shared<CurlResponseParser>();

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const std::string &id,
                                                              const SessionConfiguration &configuration,
                                                              const std::shared_ptr<RequestProxy> &proxy)
{
    std::shared_ptr<Session> session = std::make_shared<HttpSession>(id, configuration, proxy);
    session->SetDefaultNetworkListenerId(DefaultNetworkListener::RegisterDefaultNetworkListenerForSession(session));
    return session;
}

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const SessionConfiguration &configuration,
                                                              const std::shared_ptr<RequestProxy> &proxy)
{
    std::shared_ptr<Session> session = std::make_shared<HttpSession>(configuration, proxy);
    session->SetDefaultNetworkListenerId(DefaultNetworkListener::RegisterDefaultNetworkListenerForSession(session));
    return session;
}

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const std::string &id,
                                                              const SessionConfiguration &configuration)
{
    const auto connectionConfig = configuration.connectionConfiguration;
    return CreateSession(
        id, configuration,
        std::make_shared<CurlRequestProxy>(runner_, g_requestParser, g_responseParser, connectionConfig));
}

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const SessionConfiguration &configuration)
{
    const auto connectionConfig = configuration.connectionConfiguration;
    return CreateSession(configuration, std::make_shared<CurlRequestProxy>(runner_, g_requestParser, g_responseParser,
                                                                           connectionConfig));
}

DefaultSessionFactory::DefaultSessionFactory(const CallbackRunner &runner)
{
    runner_ = runner;
}
} // namespace OHOS::NetStackExt::Rcp