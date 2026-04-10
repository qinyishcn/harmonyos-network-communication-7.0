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

#ifndef REMOTE_COMMUNICATION_TIMEOUT_TIMER_H
#define REMOTE_COMMUNICATION_TIMEOUT_TIMER_H

#include <sys/epoll.h>
#include <sys/timerfd.h>

#include <cstring>
#include <unistd.h>

#include "rcp_dfx.h"
#include "rcp_native_common_utils.h"
#include "epoller.h"
#include "file_descriptor.h"
#include "securec.h"

namespace OHOS::NetStackExt::Rcp {
class EpollMultiDriver;
}
namespace OHOS::NetStackExt::Synchronization {
static constexpr long MILLISECONDS_IN_SECOND = 1000;
static constexpr long NANOSECONDS_IN_MILLISECOND = 1000 * 1000;
struct TimeoutTimer {
    friend class Rcp::EpollMultiDriver;

private:
    void Init()
    {
        // On success, timerfd_create returns a new file descriptor.
        // On error, -1 is returned and errno is set to indicate the error.
        underlying_ = DfxUtils::CallKernelFunctionSync(
            []() -> int32_t { return timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC); }, "RCP_CreateTimer",
            DfxUtils::KernelFunctions::TIMERFD_CREATE);
        if (underlying_ < 0) {
            RCP_LOGE("timerfd_create error, errno: %{public}d", errno);
            return;
        }
        DfxUtils::CallKernelFunctionSync(
            [this]() -> int32_t {
                CommonUtils::FdsanSetOwnerTag(underlying_);
                return 0;
            },
            "RCP_TimerFdsanSetOwnerTag", DfxUtils::KernelFunctions::FDSAN_TIMER_SET_OWNER);
    }

public:
    TimeoutTimer()
    {
        Init();
    }

    ~TimeoutTimer()
    {
        auto func = [this]() -> int32_t { return CommonUtils::FdsanCloseWithTag(underlying_); };
        if (DfxUtils::CallKernelFunctionSync(func, "RCP_TimerFdsanCloseWithTag",
                                             DfxUtils::KernelFunctions::FDSAN_TIMER_CLOSE) < 0) {
            RCP_LOGE("timerfd %{public}d close error, errno: %{public}d", underlying_, errno);
        }
    }

    TimeoutTimer(const TimeoutTimer &) = delete;
    TimeoutTimer(TimeoutTimer &&) = delete;
    TimeoutTimer &operator=(const TimeoutTimer &) = delete;
    TimeoutTimer &operator=(TimeoutTimer &&) = delete;

    void RegisterForPolling(const std::shared_ptr<Synchronization::Epoller> &poller)
    {
        poller->RegisterMe(underlying_);
        poller_ = poller;
    }

    void UnregisterFromPolling()
    {
        auto poller = poller_.lock();
        if (poller) {
            poller->UnregisterMe(underlying_);
        }
        poller_.reset();
    }

    [[nodiscard]] bool IsItYours(FileDescriptor descriptor) const
    {
        return descriptor == underlying_;
    }

    void Stop()
    {
        SetTimeoutMs(0);
    }

    void SetTimeoutNs(long timeoutNs)
    {
        itimerspec its{};
        if (timeoutNs > 0) {
            its.it_value.tv_nsec = timeoutNs;
        }

        auto ret = DfxUtils::CallKernelFunctionSync(
            [this, &its]() -> int32_t { return timerfd_settime(underlying_, 0, &its, nullptr); }, "RCP_SetTimeoutNs",
            DfxUtils::KernelFunctions::TIMERFD_SETTIME);
        if (ret < 0 && errno == EBADF) {
            Init();
            auto poller = poller_.lock();
            if (poller) {
                RegisterForPolling(poller);
            }
            DfxUtils::CallKernelFunctionSync(
                [this, &its]() -> int32_t { return timerfd_settime(underlying_, 0, &its, nullptr); },
                "RCP_SetTimeoutNsAgain", DfxUtils::KernelFunctions::TIMERFD_SETTIME);
        }
    }

    void SetTimeoutMs(long timeoutMs)
    {
        itimerspec its{};
        if (timeoutMs > 0) {
            its.it_value.tv_sec = timeoutMs / MILLISECONDS_IN_SECOND;
            its.it_value.tv_nsec = (timeoutMs % MILLISECONDS_IN_SECOND) * NANOSECONDS_IN_MILLISECOND;
        }

        auto ret = DfxUtils::CallKernelFunctionSync(
            [this, &its]() -> int32_t { return timerfd_settime(underlying_, 0, &its, nullptr); }, "SetTimeoutMs",
            DfxUtils::KernelFunctions::TIMERFD_SETTIME);
        if (ret < 0 && errno == EBADF) {
            Init();
            auto poller = poller_.lock();
            if (poller) {
                RegisterForPolling(poller);
            }
            DfxUtils::CallKernelFunctionSync(
                [this, &its]() -> int32_t { return timerfd_settime(underlying_, 0, &its, nullptr); },
                "SetTimeoutMsAgain", DfxUtils::KernelFunctions::TIMERFD_SETTIME);
        }
    }

    void ResetEvent()
    {
        uint64_t count = 0;
        auto ret = DfxUtils::CallKernelFunctionSync(
            [this, &count]() -> int32_t { return static_cast<int32_t>(read(underlying_, &count, sizeof(uint64_t))); },
            "RCP_ResetTimer", DfxUtils::KernelFunctions::TIMER_READ);
        if (ret < 0 && errno == EBADF) {
            Init();
            auto poller = poller_.lock();
            if (poller) {
                RegisterForPolling(poller);
            }
        }
    }

private:
    FileDescriptor underlying_ = 0;
    std::weak_ptr<Synchronization::Epoller> poller_;
};

} // namespace OHOS::NetStackExt::Synchronization

#endif // REMOTE_COMMUNICATION_TIMEOUT_TIMER_H
