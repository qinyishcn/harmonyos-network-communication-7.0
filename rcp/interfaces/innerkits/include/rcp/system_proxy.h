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