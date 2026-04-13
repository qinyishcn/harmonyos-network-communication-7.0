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

#ifndef REMOTE_COMMUNICATION_VPN_NETWORK_LISTENER_H
#define REMOTE_COMMUNICATION_VPN_NETWORK_LISTENER_H

#include <atomic>

#include "net_conn_client.h"
#include "net_conn_callback_stub.h"

namespace OHOS::NetStackExt::Rcp {
class VpnNetworkListener : public NetManagerStandard::NetConnCallbackStub {
public:
    VpnNetworkListener(const VpnNetworkListener &) = delete;
    VpnNetworkListener(VpnNetworkListener &&) = delete;
    VpnNetworkListener &operator=(const VpnNetworkListener &) = delete;
    VpnNetworkListener &operator=(VpnNetworkListener &&) = delete;

    int32_t NetAvailable(sptr<NetManagerStandard::NetHandle> &) override;
    int32_t NetLost(sptr<NetManagerStandard::NetHandle> &) override;

    static void RegisterVpnNetworkListenerOnce();
    static void UnregisterVpnNetworkListener();
    [[nodiscard]] static bool IsVpnEnabled();
    [[nodiscard]] static bool HasRegistered();

private:
    VpnNetworkListener() = default;
    static void BuildSpecifier();

    static constexpr int32_t REGISTER_INITIAL = -1;
    static constexpr int32_t REGISTER_SUCCESS = NetManagerStandard::NETMANAGER_SUCCESS;
    static constexpr int32_t REGISTER_PERMISSION_DENIED = NetManagerStandard::NETMANAGER_ERR_PERMISSION_DENIED;
    static inline sptr<VpnNetworkListener> vpnNetworkListener_;
    static inline sptr<NetManagerStandard::NetSpecifier> specifier_;
    static inline std::atomic<int32_t> registerStatus_ = REGISTER_INITIAL;
    static inline std::mutex mutex_;
    static inline std::atomic_bool vpnEnabled_ = false;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_VPN_NETWORK_LISTENER_H
