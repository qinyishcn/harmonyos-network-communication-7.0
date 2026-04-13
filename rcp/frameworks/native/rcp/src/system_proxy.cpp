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

#ifdef USE_NETMANAGER_PROXY
#include <optional>
#include <chrono>

#include "rcp_dfx.h"
#include "rcp/system_proxy.h"
#include "rcp_native_log.h"
#include "net_conn_client.h"
#include "common_event_subscriber.h"
#include "common_event_support.h"
#include "common_event_manager.h"

namespace OHOS::NetStackExt::Rcp {
static uint64_t GetCurrentTimeMs()
{
    // this place, we should use std::chrono::system_clock::now(), it is a report.
    // you can find that system_clock is only used here.
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

constexpr int COMMON_EVENT_PRIORITY = 1;
class DummySystemProxyReceiver : public SystemProxyReceiver {
public:
    DummySystemProxyReceiver() = default;
    std::optional<NetManagerStandard::HttpProxy> GetProxy() override;
};

class DefaultSystemProxyReceiver : public SystemProxyReceiver {
public:
    DefaultSystemProxyReceiver() = default;
    std::optional<NetManagerStandard::HttpProxy> GetProxy() override;
    uint64_t GetProxyUpdateTime() override;

private:
    std::atomic<uint64_t> updateTime_ = 0;
};

class CachingSystemProxyReceiver : public SystemProxyReceiver, public EventFwk::CommonEventSubscriber {
public:
    explicit CachingSystemProxyReceiver(const NetManagerStandard::HttpProxy &initProxy,
                                        const EventFwk::CommonEventSubscribeInfo &subscriberInfo);
    std::optional<NetManagerStandard::HttpProxy> GetProxy() override;
    void OnReceiveEvent(const EventFwk::CommonEventData &eventData) override;
    void Update();
    uint64_t GetProxyUpdateTime() override;
    void SetProxyUpdateTime(uint64_t now);

private:
    std::optional<NetManagerStandard::HttpProxy> httpProxy_;
    mutable std::mutex callbackMutex_;
    std::atomic<uint64_t> updateTime_ = 0;
};

std::optional<NetManagerStandard::HttpProxy> DummySystemProxyReceiver::GetProxy()
{
    return std::nullopt;
}

std::optional<NetManagerStandard::HttpProxy> DefaultSystemProxyReceiver::GetProxy()
{
    NetManagerStandard::HttpProxy tmpProxy;
    auto func = [&tmpProxy]() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().GetDefaultHttpProxy(tmpProxy);
    };
    auto code = DfxUtils::CallNetManagerFunctionSync(func, "RCP_FirstTimeGetDefaultHttpProxy",
                                                     DfxUtils::NetManagerFunctions::GET_DEFAULT_HTTP_PROXY);
    SystemProxyReceiver::SetErrCode(code);
    if (code != NetManagerStandard::NETMANAGER_SUCCESS) {
        return std::nullopt;
    }
    updateTime_ = GetCurrentTimeMs();
    return tmpProxy;
}

uint64_t DefaultSystemProxyReceiver::GetProxyUpdateTime()
{
    return updateTime_;
}

CachingSystemProxyReceiver::CachingSystemProxyReceiver(const NetManagerStandard::HttpProxy &initProxy,
                                                       const EventFwk::CommonEventSubscribeInfo &subscriberInfo)
    : EventFwk::CommonEventSubscriber(subscriberInfo), httpProxy_(initProxy)
{
}

void CachingSystemProxyReceiver::Update()
{
    NetManagerStandard::HttpProxy newProxy;
    auto func = [&newProxy]() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().GetDefaultHttpProxy(newProxy);
    };
    auto code = DfxUtils::CallNetManagerFunctionSync(func, "RCP_UpdateHttpProxy",
                                                     DfxUtils::NetManagerFunctions::UPDATE_DEFAULT_HTTP_PROXY);
    SystemProxyReceiver::SetErrCode(code);
    std::lock_guard locker(callbackMutex_);
    if (code != NetManagerStandard::NETMANAGER_SUCCESS) {
        httpProxy_ = std::nullopt;
    } else {
        updateTime_ = GetCurrentTimeMs();
        httpProxy_ = newProxy;
    }
}

void CachingSystemProxyReceiver::OnReceiveEvent(const EventFwk::CommonEventData &eventData)
{
    Update();
}

std::optional<NetManagerStandard::HttpProxy> CachingSystemProxyReceiver::GetProxy()
{
    std::lock_guard locker(callbackMutex_);
    return httpProxy_;
}

uint64_t CachingSystemProxyReceiver::GetProxyUpdateTime()
{
    return updateTime_;
}

void CachingSystemProxyReceiver::SetProxyUpdateTime(uint64_t now)
{
    updateTime_ = now;
}

std::shared_ptr<SystemProxyReceiver> SystemProxyReceiver::CreateProxyReceiver()
{
    auto defaultReceiver = std::make_shared<DefaultSystemProxyReceiver>();
    auto proxy = defaultReceiver->GetProxy();
    errCode_ = defaultReceiver->GetErrCode();
    if (!proxy) {
        return std::make_shared<DummySystemProxyReceiver>();
    }
    EventFwk::MatchingSkills matchingSkills;
    matchingSkills.AddEvent(EventFwk::CommonEventSupport::COMMON_EVENT_HTTP_PROXY_CHANGE);
    EventFwk::CommonEventSubscribeInfo subscribeInfo(matchingSkills);
    subscribeInfo.SetPriority(COMMON_EVENT_PRIORITY);
    auto cachingProxyReceiver = std::make_shared<CachingSystemProxyReceiver>(*proxy, subscribeInfo);
    uint32_t callbackId = 0;
    auto appProxyCallback = [cachingProxyReceiver](auto proxy) { cachingProxyReceiver->Update(); };
    auto func = [&appProxyCallback, &callbackId]() -> int32_t {
        NetManagerStandard::NetConnClient::GetInstance().RegisterAppHttpProxyCallback(appProxyCallback, callbackId);
        return 0;
    };
    DfxUtils::CallNetManagerFunctionSync(func, "RCP_ListenAppHttpProxy", DfxUtils::NetManagerFunctions::INVALID);
    bool ret = EventFwk::CommonEventManager::SubscribeCommonEvent(cachingProxyReceiver);
    if (!ret) {
        RCP_LOGE("SubscribeCommonEvent fail: %{public}d, using DefaultSystemProxyReceiver", ret);
        return defaultReceiver;
    }
    RCP_LOGD("Using CachingSystemProxyReceiver");
    cachingProxyReceiver->SetProxyUpdateTime(GetCurrentTimeMs());
    return cachingProxyReceiver;
}

SystemProxyReceiver &SystemProxyReceiver::GetProxyReceiver()
{
    std::lock_guard<std::mutex> lock(mutex_);
    static std::shared_ptr<SystemProxyReceiver> proxyReceiver = CreateProxyReceiver();
    if (errCode_ != 0) {
        proxyReceiver = CreateProxyReceiver();
    }
    return *proxyReceiver;
}

int SystemProxyReceiver::GetErrCode()
{
    return errCode_;
}

uint64_t SystemProxyReceiver::GetProxyUpdateTime()
{
    return 0;
}

void SystemProxyReceiver::SetErrCode(int errCode)
{
    errCode_ = errCode;
}
} // namespace OHOS::NetStackExt::Rcp
#endif