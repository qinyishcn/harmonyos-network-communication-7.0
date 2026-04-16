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

#ifndef REMOTE_COMMUNICATION_DEFAULT_NETWORK_LISTENER_H
#define REMOTE_COMMUNICATION_DEFAULT_NETWORK_LISTENER_H

#include <atomic>
#include <functional>
#include <optional>
#include <shared_mutex>

#include "net_conn_client.h"
#include "net_conn_callback_stub.h"

#include "rcp/interceptor.h"

#define DANGEROUS_FUNCTION __attribute__((deprecated("This function is dangerous, because netmanager may block!!!")))

namespace OHOS::NetStackExt::Rcp {
class Session;
class DefaultNetworkListener : public NetManagerStandard::NetConnCallbackStub {
public:
    DefaultNetworkListener(const DefaultNetworkListener &) = delete;
    DefaultNetworkListener(DefaultNetworkListener &&) = delete;
    DefaultNetworkListener &operator=(const DefaultNetworkListener &) = delete;
    DefaultNetworkListener &operator=(DefaultNetworkListener &&) = delete;

    int32_t NetAvailable(sptr<NetManagerStandard::NetHandle> &netHandle) override;
    int32_t NetCapabilitiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                  const sptr<NetManagerStandard::NetAllCapabilities> &netAllCap) override;
    int32_t NetConnectionPropertiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                          const sptr<NetManagerStandard::NetLinkInfo> &info) override;
    int32_t NetLost(sptr<NetManagerStandard::NetHandle> &netHandle) override;
    int32_t NetUnavailable() override;

    static void RegisterDefaultNetworkListenerOnce();
    static void UnregisterDefaultNetworkListener();
    [[nodiscard]] static std::optional<NetworkInfo> GetDefaultNetworkInfoInListenedResult();

    [[nodiscard]] static uint64_t RegisterDefaultNetworkListenerForSession(const std::shared_ptr<Session> &session);
    static void UnregisterDefaultNetworkListenerForSession(uint64_t id);

    // This function, if listened result is null, it will call netmanager in cross process way to get default network
    // info. It is dangerous, because netmanager may block!!
    // This function is not recommended to be used, it is dangerous, because netmanager may block!!
    // This function is not recommended to be used, it is dangerous, because netmanager may block!!
    // This function is not recommended to be used, it is dangerous, because netmanager may block!!
    [[nodiscard]] [[maybe_unused]] static DANGEROUS_FUNCTION std::optional<NetworkInfo> GetDefaultNetworkInfo();
    [[nodiscard]] static NetworkInfoAndClockTimeS GetDefaultNetworkInfoByFd(int fd);
    static void SetDefaultNetworkInfoByFd(int fd, uint64_t now);
    static void DeleteDefaultNetworkInfoByFd(int fd);
    [[nodiscard]] static bool HasRegistered();

private:
    DefaultNetworkListener() = default;
    static void FillNetTypeAndCap(std::optional<NetworkInfo> &netInfo,
                                  const NetManagerStandard::NetAllCapabilities &netAllCap);
    static void FillNetLinkInfo(std::set<std::string> &tempIp, std::set<std::string> &tempDns,
                                std::set<std::string> &tempRoute, const NetManagerStandard::NetLinkInfo &info);
    static void NotifyNetIdChange(int32_t netId);
    static void NotifyNetIdLost(int32_t netId);

    static constexpr int32_t REGISTER_INITIAL = -1;
    static constexpr int32_t REGISTER_SUCCESS = NetManagerStandard::NETMANAGER_SUCCESS;
    static constexpr int32_t REGISTER_PERMISSION_DENIED = NetManagerStandard::NETMANAGER_ERR_PERMISSION_DENIED;
    static inline sptr<DefaultNetworkListener> defaultNetworkListener_;
    static inline std::atomic<int32_t> registerStatus_ = REGISTER_INITIAL;
    static inline std::shared_mutex mutex_;
    static inline std::map<int, NetworkInfoAndClockTimeS> networkInfoBoundToStream_;
    static inline std::optional<NetworkInfo> defaultNetworkInfo_;
    static inline std::unordered_map<uint64_t, std::weak_ptr<Session>> defaultNetworkListenerSessions_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_DEFAULT_NETWORK_LISTENER_H
