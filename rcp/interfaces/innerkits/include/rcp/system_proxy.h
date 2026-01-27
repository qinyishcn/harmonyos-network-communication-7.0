/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_SYSTEM_PROXY_H
#define REMOTE_COMMUNICATION_SYSTEM_PROXY_H

#ifdef USE_NETMANAGER_PROXY
#include <memory>
#include <atomic>
#include <mutex>
#include <cstdint>

#include "http_proxy.h"

namespace OHOS::NetStackExt::Rcp {
class SystemProxyReceiver {
public:
    virtual ~SystemProxyReceiver() = default;
    virtual std::optional<NetManagerStandard::HttpProxy> GetProxy() = 0;
    virtual uint64_t GetProxyUpdateTime();
    static SystemProxyReceiver &GetProxyReceiver();
    static int GetErrCode();
    static void SetErrCode(int errCode);

private:
    static std::shared_ptr<SystemProxyReceiver> CreateProxyReceiver();
    static inline std::atomic_int errCode_;
    static inline std::mutex mutex_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif
#endif // REMOTE_COMMUNICATION_SYSTEM_PROXY_H