/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/vpn_network_listener.h"

#ifndef NODE_RCP
#include "rcp_dfx.h"

namespace OHOS::NetStackExt::Rcp {
void VpnNetworkListener::RegisterVpnNetworkListenerOnce()
{
    auto func = []() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().RegisterNetConnCallback(specifier_, vpnNetworkListener_,
                                                                                        0);
    };

    if (!HasRegistered()) {
        std::lock_guard lock(mutex_);
        if (!HasRegistered()) {
            if (vpnNetworkListener_ == nullptr) {
                vpnNetworkListener_ = new (std::nothrow) VpnNetworkListener;
            }
            if (specifier_ == nullptr) {
                BuildSpecifier();
            }
            if (vpnNetworkListener_ && specifier_) {
                // timeout set to zero, so that netmanager will not give us callback util vpn is enabled.
                // this is what really want
                auto ret = DfxUtils::CallNetManagerFunctionSync(
                    func, "RCP_ListenVpnNetwork", DfxUtils::NetManagerFunctions::VPN_REGISTER_NET_CONN_CALLBACK);
                registerStatus_.store(ret);
            }
        }
    }
}

void VpnNetworkListener::UnregisterVpnNetworkListener()
{
    auto func = []() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().UnregisterNetConnCallback(vpnNetworkListener_);
    };

    if (registerStatus_ == REGISTER_SUCCESS) {
        std::lock_guard lock(mutex_);
        if (registerStatus_ == REGISTER_SUCCESS && vpnNetworkListener_) {
            if (vpnNetworkListener_) {
                DfxUtils::CallNetManagerFunctionSync(func, "RCP_UnListenVpnNetwork",
                                                     DfxUtils::NetManagerFunctions::VPN_UNREGISTER_NET_CONN_CALLBACK);
                vpnNetworkListener_ = nullptr;
            }
            registerStatus_ = REGISTER_INITIAL;
            vpnEnabled_.store(false);
        }
    }
}

int32_t VpnNetworkListener::NetAvailable(sptr<NetManagerStandard::NetHandle> &)
{
    vpnEnabled_.store(true);
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

int32_t VpnNetworkListener::NetLost(sptr<NetManagerStandard::NetHandle> &)
{
    vpnEnabled_.store(false);
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

bool VpnNetworkListener::IsVpnEnabled()
{
    return vpnEnabled_.load();
}

void VpnNetworkListener::BuildSpecifier()
{
    specifier_ = new (std::nothrow) NetManagerStandard::NetSpecifier;
    if (specifier_) {
        specifier_->netCapabilities_.bearerTypes_.insert(NetManagerStandard::NetBearType::BEARER_VPN);
    }
}

bool VpnNetworkListener::HasRegistered()
{
    // code is needed to ensure atomic
    auto code = registerStatus_.load();
    return code == REGISTER_SUCCESS || code == REGISTER_PERMISSION_DENIED;
}
} // namespace OHOS::NetStackExt::Rcp
#endif
