/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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

static std::shared_ptr<CurlRequestParser> g_requestParser = std::make_shared<CurlRequestParser>();
static std::shared_ptr<CurlResponseParser> g_responseParser = std::make_shared<CurlResponseParser>();

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const std::string &id,
                                                              const SessionConfiguration &configuration,
                                                              const std::shared_ptr<RequestProxy> &proxy)
{
    std::shared_ptr<Session> session(new HttpSession(id, configuration, proxy));
    session->SetDefaultNetworkListenerId(DefaultNetworkListener::RegisterDefaultNetworkListenerForSession(session));
    return session;
}

std::shared_ptr<Session> DefaultSessionFactory::CreateSession(const SessionConfiguration &configuration,
                                                              const std::shared_ptr<RequestProxy> &proxy)
{
    std::shared_ptr<Session> session(new HttpSession(configuration, proxy));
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