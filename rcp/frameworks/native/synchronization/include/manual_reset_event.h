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

#ifndef REMOTE_COMMUNICATION_MANUAL_RESET_EVENT_H
#define REMOTE_COMMUNICATION_MANUAL_RESET_EVENT_H

#include <sys/epoll.h>
#include <sys/eventfd.h>

#include <unistd.h>
#include <mutex>
#include <atomic>

#include "epoller.h"
#include "rcp_dfx.h"
#include "rcp_native_common_utils.h"

namespace OHOS::NetStackExt::Synchronization {

struct ManualResetEvent {
private:
    void Init()
    {
        // On success, eventfd() returns a new eventfd file descriptor.
        // On error, -1 is returned and errno is set to indicate the error.
        underlying_ = DfxUtils::CallKernelFunctionSync([]() -> int32_t { return eventfd(0, 0); }, "RCP_EventFd",
                                                       DfxUtils::KernelFunctions::EVENTFD);
        if (underlying_ < 0) {
            RCP_LOGE("eventfd error, errno: %{public}d", errno);
            return;
        }
        DfxUtils::CallKernelFunctionSync(
            [this]() -> int32_t {
                CommonUtils::FdsanSetOwnerTag(underlying_);
                return 0;
            },
            "RCP_EventFdsanSetOwnerTag", DfxUtils::KernelFunctions::FDSAN_EVENT_SET_OWNER);
    }

public:
    ManualResetEvent()
    {
        Init();
    }

    ~ManualResetEvent()
    {
        // close returns zero on success.  On error, -1 is returned, and errno is set appropriately.
        auto func = [this]() -> int32_t { return CommonUtils::FdsanCloseWithTag(underlying_); };
        if (DfxUtils::CallKernelFunctionSync(func, "RCP_EventFdsanCloseWithTag",
                                             DfxUtils::KernelFunctions::FDSAN_EVENT_CLOSE) < 0) {
            RCP_LOGE("eventfd %{public}d close error, errno: %{public}d", underlying_.load(), errno);
        }
    }

    ManualResetEvent(const ManualResetEvent &) = delete;
    ManualResetEvent(ManualResetEvent &&) = delete;
    ManualResetEvent &operator=(const ManualResetEvent &) = delete;
    ManualResetEvent &operator=(ManualResetEvent &&) = delete;

    void RegisterForPolling(const std::shared_ptr<Synchronization::Epoller> &poller)
    {
        poller->RegisterMe(underlying_);
        std::lock_guard lock(pollerMutex_);
        poller_ = poller;
    }

    [[nodiscard]] bool IsItYours(FileDescriptor descriptor) const
    {
        return descriptor == underlying_;
    }

    void Set()
    {
        uint64_t u = 1;
        auto ret = DfxUtils::CallKernelFunctionSync(
            [this, &u]() -> int32_t { return static_cast<int32_t>(write(underlying_, &u, sizeof(uint64_t))); },
            "RCP_SetEvent", DfxUtils::KernelFunctions::EVENT_WRITE);
        if (ret < 0 && errno == EBADF) {
            Init();
            ReRegister();
            DfxUtils::CallKernelFunctionSync(
                [this, &u]() -> int32_t { return static_cast<int32_t>(write(underlying_, &u, sizeof(uint64_t))); },
                "RCP_SetEventAgain", DfxUtils::KernelFunctions::EVENT_WRITE);
        }
    }

    void Reset()
    {
        uint64_t u;
        auto ret = DfxUtils::CallKernelFunctionSync(
            [this, &u]() -> int32_t { return static_cast<int32_t>(read(underlying_, &u, sizeof(uint64_t))); },
            "RCP_ResetEvent", DfxUtils::KernelFunctions::EVENT_READ);
        if (ret < 0 && errno == EBADF) {
            Init();
            ReRegister();
        }
    }

private:
    std::shared_ptr<Synchronization::Epoller> GetPoller()
    {
        std::lock_guard lock(pollerMutex_);
        return poller_.lock();
    }

    void ReRegister()
    {
        auto poller = GetPoller();
        if (poller) {
            poller->RegisterMe(underlying_);
        }
    }

    std::mutex pollerMutex_;
    std::atomic_int underlying_ = 0;
    std::weak_ptr<Synchronization::Epoller> poller_;
};

} // namespace OHOS::NetStackExt::Synchronization

#endif // REMOTE_COMMUNICATION_MANUAL_RESET_EVENT_H
