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

#ifndef REMOTE_COMMUNICATION_EPOLLER_H
#define REMOTE_COMMUNICATION_EPOLLER_H

#include <sys/epoll.h>

#include <cstring>
#include <unistd.h>
#include <unordered_set>

#include "file_descriptor.h"
#include "rcp_native_common_utils.h"
#include "rcp_dfx.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Synchronization {

struct Epoller {
    Epoller()
    {
        // On success, these system calls return a file descriptor (a nonnegative integer).
        // On error, -1 is returned, and errno is set to indicate the error.
        underlying_ = DfxUtils::CallKernelFunctionSync([]() -> int32_t { return epoll_create1(EPOLL_CLOEXEC); },
                                                       "RCP_EpollCreate", DfxUtils::KernelFunctions::EPOLL_CREATE);
        if (underlying_ < 0) {
            RCP_LOGE("epoll_create1 error, errno: %{public}d", errno);
            return;
        }
        DfxUtils::CallKernelFunctionSync(
            [this]() -> int32_t {
                CommonUtils::FdsanSetOwnerTag(underlying_);
                return 0;
            },
            "RCP_EpollFdsanSetOwnerTag", DfxUtils::KernelFunctions::FDSAN_EPOLL_SET_OWNER);
    }

    ~Epoller()
    {
        // close returns zero on success.  On error, -1 is returned, and errno is set appropriately.
        auto func = [this]() -> int32_t { return CommonUtils::FdsanCloseWithTag(underlying_); };
        if (DfxUtils::CallKernelFunctionSync(func, "RCP_EpollFdsanCloseWithTag",
                                             DfxUtils::KernelFunctions::FDSAN_EPOLL_CLOSE) < 0) {
            RCP_LOGE("epollfd %{public}d close error, errno: %{public}d", underlying_, errno);
        }
    }

    Epoller(const Epoller &) = delete;
    Epoller(Epoller &&) = delete;
    Epoller &operator=(const Epoller &) = delete;
    Epoller &operator=(Epoller &&) = delete;

    void RegisterMe(FileDescriptor descriptor) const
    {
        RegisterMe(descriptor, EPOLLIN);
    }

    void RegisterMe(FileDescriptor descriptor, uint32_t flags) const
    {
        epoll_event ev{};
        ev.events = flags;
        ev.data.fd = descriptor;
        auto func = [this, &descriptor, &ev]() -> int32_t {
            return epoll_ctl(underlying_, EPOLL_CTL_ADD, descriptor, &ev);
        };
        if (DfxUtils::CallKernelFunctionSync(func, "RCP_EpollRegister", DfxUtils::KernelFunctions::EPOLL_CTL) < 0) {
            RCP_LOGE("epoll add fail, epollFd:%{public}d, addFd:%{public}d, event:%{public}d, errno:%{public}d",
                     underlying_, descriptor, flags, errno);
        }
        epollInterestList_.insert(descriptor);
        lastEpollActionMap_[descriptor] = flags;
    }

    void UnregisterMe(FileDescriptor descriptor) const
    {
        if (descriptor > 0 && epollInterestList_.count(descriptor)) {
            auto func = [this, &descriptor]() -> int32_t {
                return epoll_ctl(underlying_, EPOLL_CTL_DEL, descriptor, nullptr);
            };
            if (DfxUtils::CallKernelFunctionSync(func, "RCP_EpollUnregister", DfxUtils::KernelFunctions::EPOLL_CTL) <
                0) {
                RCP_LOGE("epoll del fail, epollFd:%{public}d, delFd:%{public}d, errno:%{public}d", underlying_,
                         descriptor, errno);
            }
            epollInterestList_.erase(descriptor);
        }
    }

    int Wait(epoll_event *events, int maxEvents, int timeout) const
    {
        return DfxUtils::CallKernelFunctionSync(
            [this, &events, maxEvents, timeout]() -> int32_t {
                return epoll_wait(underlying_, events, maxEvents, timeout);
            },
            "RCP_EpollWait", DfxUtils::KernelFunctions::EPOLL_WAIT);
    }

    int GetLastEpollAction(FileDescriptor sock)
    {
        auto it = lastEpollActionMap_.find(sock);
        if (it != lastEpollActionMap_.end()) {
            auto action = it->second;
            lastEpollActionMap_.erase(it);
            return static_cast<int>(action);
        }
        return 0;
    }

private:
    FileDescriptor underlying_;
    mutable std::unordered_set<FileDescriptor> epollInterestList_;
    mutable std::unordered_map<FileDescriptor, uint32_t> lastEpollActionMap_;
};

} // namespace OHOS::NetStackExt::Synchronization

#endif // REMOTE_COMMUNICATION_EPOLLER_H
