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

#include "rcp/default_network_listener.h"

#ifndef NODE_RCP
#include <atomic>

#include "rcp_dfx.h"
#include "rcp_native_log.h"
#include "rcp/session.h"

namespace OHOS::NetStackExt::Rcp {
void DefaultNetworkListener::RegisterDefaultNetworkListenerOnce()
{
    auto func = []() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().RegisterNetConnCallback(defaultNetworkListener_);
    };

    if (!HasRegistered()) {
        std::lock_guard lock(mutex_);
        if (!HasRegistered()) {
            if (defaultNetworkListener_ == nullptr) {
                defaultNetworkListener_ = new (std::nothrow) DefaultNetworkListener;
            }
            if (defaultNetworkListener_) {
                auto ret = DfxUtils::CallNetManagerFunctionSync(
                    func, "RCP_ListenDefaultNetwork",
                    DfxUtils::NetManagerFunctions::DEFAULT_REGISTER_NET_CONN_CALLBACK);
                registerStatus_.store(ret);
            }
        }
    }
}

void DefaultNetworkListener::UnregisterDefaultNetworkListener()
{
    auto func = []() -> int32_t {
        return NetManagerStandard::NetConnClient::GetInstance().UnregisterNetConnCallback(defaultNetworkListener_);
    };

    if (registerStatus_ == REGISTER_SUCCESS) {
        std::lock_guard lock(mutex_);
        if (registerStatus_ == REGISTER_SUCCESS) {
            if (defaultNetworkListener_) {
                DfxUtils::CallNetManagerFunctionSync(
                    func, "RCP_UnListenDefaultNetwork",
                    DfxUtils::NetManagerFunctions::DEFAULT_UNREGISTER_NET_CONN_CALLBACK);
                defaultNetworkListener_ = nullptr;
            }
            registerStatus_ = REGISTER_INITIAL;
            networkInfoBoundToStream_.clear();
            defaultNetworkInfo_ = std::nullopt;
        }
    }
}

std::optional<NetworkInfo> DefaultNetworkListener::GetDefaultNetworkInfo()
{
    auto info = GetDefaultNetworkInfoInListenedResult();
    if (info) {
        return info;
    }
    NetManagerStandard::NetHandle netHandle;
    auto ret = DfxUtils::CallNetManagerFunctionSync(
        [&netHandle]() -> int32_t { return NetManagerStandard::NetConnClient::GetInstance().GetDefaultNet(netHandle); },
        "RCP_GetDefaultNet", DfxUtils::NetManagerFunctions::GET_DEFAULT_NET);
    if (ret != NetManagerStandard::NETMANAGER_SUCCESS) {
        RCP_LOGE("DefaultNetworkListener GetDefaultNet failed %{public}d", ret);
        return {};
    }
    std::optional<NetworkInfo> realInfo;
    realInfo.emplace();
    realInfo->netId = netHandle.GetNetId();

    NetManagerStandard::NetAllCapabilities netAllCapabilities;
    ret = DfxUtils::CallNetManagerFunctionSync(
        [&netHandle, &netAllCapabilities]() -> int32_t {
            return NetManagerStandard::NetConnClient::GetInstance().GetNetCapabilities(netHandle, netAllCapabilities);
        },
        "RCP_GetDefaultNetCap", DfxUtils::NetManagerFunctions::GET_NET_CAP);
    if (ret == NetManagerStandard::NETMANAGER_SUCCESS) {
        FillNetTypeAndCap(realInfo, netAllCapabilities);
    }
    NetManagerStandard::NetLinkInfo netLinkInfo;
    ret = DfxUtils::CallNetManagerFunctionSync(
        [&netHandle, &netLinkInfo]() -> int32_t {
            return NetManagerStandard::NetConnClient::GetInstance().GetConnectionProperties(netHandle, netLinkInfo);
        },
        "RCP_GetDefaultNetLinkInfo", DfxUtils::NetManagerFunctions::GET_NET_LINK_INFO);
    if (ret == NetManagerStandard::NETMANAGER_SUCCESS) {
        FillNetLinkInfo(realInfo->ip, realInfo->dns, realInfo->route, netLinkInfo);
    }

    std::lock_guard lock(mutex_);
    defaultNetworkInfo_ = std::move(realInfo);
    return defaultNetworkInfo_;
}

std::optional<NetworkInfo> DefaultNetworkListener::GetDefaultNetworkInfoInListenedResult()
{
    if (registerStatus_ == REGISTER_SUCCESS) {
        std::shared_lock lock(mutex_);
        if (registerStatus_ == REGISTER_SUCCESS) {
            return defaultNetworkInfo_;
        }
    }
    return {};
}

void DefaultNetworkListener::NotifyNetIdChange(int32_t netId)
{
    std::unordered_map<uint64_t, std::shared_ptr<Session>> tempSessions;
    {
        std::shared_lock lock(mutex_);
        if (defaultNetworkInfo_ && defaultNetworkInfo_->netId != netId) {
            for (const auto &[id, session] : defaultNetworkListenerSessions_) {
                tempSessions.emplace(id, session.lock());
            }
        }
    }
    for (const auto &[id, session] : tempSessions) {
        if (session) {
            session->ReCreate();
        } else {
            UnregisterDefaultNetworkListenerForSession(id);
        }
    }
}

int32_t DefaultNetworkListener::NetAvailable(sptr<NetManagerStandard::NetHandle> &netHandle)
{
    if (netHandle == nullptr) {
        RCP_LOGE("DefaultNetworkListener NetAvailable netHandle nullptr");
        return NetManagerStandard::NETMANAGER_SUCCESS;
    }
    NotifyNetIdChange(netHandle->GetNetId());
    std::lock_guard lock(mutex_);
    if (defaultNetworkInfo_ == std::nullopt) {
        defaultNetworkInfo_.emplace();
    }
    defaultNetworkInfo_->netId = netHandle->GetNetId();
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

int32_t DefaultNetworkListener::NetUnavailable()
{
    std::lock_guard lock(mutex_);
    defaultNetworkInfo_.emplace();
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

void DefaultNetworkListener::NotifyNetIdLost(int32_t netId)
{
    std::unordered_map<uint64_t, std::shared_ptr<Session>> tempSessions;
    {
        std::shared_lock lock(mutex_);
        if (defaultNetworkInfo_ && defaultNetworkInfo_->netId == netId) {
            for (const auto &[id, session] : defaultNetworkListenerSessions_) {
                tempSessions.emplace(id, session.lock());
            }
        }
    }
    for (const auto &[id, session] : tempSessions) {
        if (session) {
            session->ReCreate();
        } else {
            UnregisterDefaultNetworkListenerForSession(id);
        }
    }
}

int32_t DefaultNetworkListener::NetLost(sptr<NetManagerStandard::NetHandle> &netHandle)
{
    if (netHandle) {
        NotifyNetIdLost(netHandle->GetNetId());
    }
    std::lock_guard lock(mutex_);
    defaultNetworkInfo_.emplace();
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

int32_t DefaultNetworkListener::NetCapabilitiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                                      const sptr<NetManagerStandard::NetAllCapabilities> &netAllCap)
{
    if (netHandle == nullptr) {
        RCP_LOGE("DefaultNetworkListener NetCapabilitiesChange netHandle nullptr");
        return NetManagerStandard::NETMANAGER_SUCCESS;
    }

    std::lock_guard lock(mutex_);
    if (defaultNetworkInfo_ == std::nullopt) {
        defaultNetworkInfo_.emplace();
    }
    defaultNetworkInfo_->netId = netHandle->GetNetId();

    if (netAllCap == nullptr) {
        RCP_LOGE("DefaultNetworkListener NetCapabilitiesChange netAllCap nullptr");
        return NetManagerStandard::NETMANAGER_SUCCESS;
    }

    FillNetTypeAndCap(defaultNetworkInfo_, *netAllCap);
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

int32_t DefaultNetworkListener::NetConnectionPropertiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                                              const sptr<NetManagerStandard::NetLinkInfo> &info)
{
    if (netHandle == nullptr) {
        RCP_LOGE("DefaultNetworkListener NetConnectionPropertiesChange netHandle nullptr");
        return NetManagerStandard::NETMANAGER_SUCCESS;
    }

    {
        std::lock_guard lock(mutex_);
        if (defaultNetworkInfo_ == std::nullopt) {
            defaultNetworkInfo_.emplace();
        }
        defaultNetworkInfo_->netId = netHandle->GetNetId();
    }

    if (info == nullptr) {
        RCP_LOGE("DefaultNetworkListener NetConnectionPropertiesChange info nullptr");
        return NetManagerStandard::NETMANAGER_SUCCESS;
    }

    std::set<std::string> tempIp;
    std::set<std::string> tempDns;
    std::set<std::string> tempRoute;
    FillNetLinkInfo(tempIp, tempDns, tempRoute, *info);

    {
        std::lock_guard lock(mutex_);
        if (defaultNetworkInfo_ == std::nullopt) {
            defaultNetworkInfo_.emplace();
        }
        defaultNetworkInfo_->ip.swap(tempIp);
        defaultNetworkInfo_->dns.swap(tempDns);
        defaultNetworkInfo_->route.swap(tempRoute);
        defaultNetworkInfo_->ifaceName = info->ifaceName_;
        defaultNetworkInfo_->ident = info->ident_;
    }
    return NetManagerStandard::NETMANAGER_SUCCESS;
}

void DefaultNetworkListener::SetDefaultNetworkInfoByFd(int fd, uint64_t now)
{
    std::lock_guard lock(mutex_);
    networkInfoBoundToStream_[fd] = {defaultNetworkInfo_, now};
}

NetworkInfoAndClockTimeS DefaultNetworkListener::GetDefaultNetworkInfoByFd(int fd)
{
    std::shared_lock lock(DefaultNetworkListener::mutex_);
    auto it = networkInfoBoundToStream_.find(fd);
    if (it != networkInfoBoundToStream_.end()) {
        return it->second;
    }
    return {};
}

void DefaultNetworkListener::DeleteDefaultNetworkInfoByFd(int fd)
{
    std::lock_guard lock(mutex_);
    networkInfoBoundToStream_.erase(fd);
}

void DefaultNetworkListener::FillNetTypeAndCap(std::optional<NetworkInfo> &netInfo,
                                               const NetManagerStandard::NetAllCapabilities &netAllCap)
{
    if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_CELLULAR) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_CELLULAR;
    } else if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_WIFI) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_WIFI;
    } else if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_ETHERNET) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_ETHERNET;
    } else if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_VPN) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_VPN;
    } else if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_WIFI_AWARE) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_WIFI_AWARE;
    } else if (netAllCap.bearerTypes_.find(NetManagerStandard::BEARER_BLUETOOTH) != netAllCap.bearerTypes_.end()) {
        netInfo->type = NetManagerStandard::BEARER_BLUETOOTH;
    } else {
        netInfo->type = NetManagerStandard::BEARER_DEFAULT;
    }

    if (netAllCap.netCaps_.find(NetManagerStandard::NET_CAPABILITY_PORTAL) != netAllCap.netCaps_.end()) {
        netInfo->cap = NetCapability::NET_PROBE_PORTAL;
    } else if (netAllCap.netCaps_.find(NetManagerStandard::NET_CAPABILITY_VALIDATED) == netAllCap.netCaps_.end()) {
        netInfo->cap = NetCapability::NET_PROBE_FAILED;
    } else {
        netInfo->cap = NetCapability::NET_PROBE_OK;
    }
}

void DefaultNetworkListener::FillNetLinkInfo(std::set<std::string> &tempIp, std::set<std::string> &tempDns,
                                             std::set<std::string> &tempRoute,
                                             const NetManagerStandard::NetLinkInfo &info)
{
    for (const auto &ip : info.netAddrList_) {
        tempIp.insert(ip.address_ + "|" + std::to_string(ip.prefixlen_));
    }
    for (const auto &ip : info.dnsList_) {
        tempDns.insert(ip.address_ + "|" + std::to_string(ip.prefixlen_));
    }
    for (const auto &route : info.routeList_) {
        tempRoute.insert(route.destination_.address_ + "|" + std::to_string(route.destination_.prefixlen_) +
                         "==" + route.gateway_.address_ + "|" + std::to_string(route.gateway_.prefixlen_));
    }
}

bool DefaultNetworkListener::HasRegistered()
{
    // code is needed to ensure atomic
    auto code = registerStatus_.load();
    return code == REGISTER_SUCCESS || code == REGISTER_PERMISSION_DENIED;
}

uint64_t DefaultNetworkListener::RegisterDefaultNetworkListenerForSession(const std::shared_ptr<Session> &session)
{
    static std::atomic_uint64_t id = 0;
    uint64_t newId = ++id;
    std::lock_guard lock(mutex_);
    auto it = defaultNetworkListenerSessions_.find(newId);
    if (it != defaultNetworkListenerSessions_.end()) {
        return newId;
    }
    defaultNetworkListenerSessions_.emplace(newId, session);
    return newId;
}

void DefaultNetworkListener::UnregisterDefaultNetworkListenerForSession(uint64_t id)
{
    std::lock_guard lock(mutex_);
    defaultNetworkListenerSessions_.erase(id);
}
} // namespace OHOS::NetStackExt::Rcp
#endif
