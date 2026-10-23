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

#ifndef REMOTE_COMMUNICATION_RCP_DFX_H
#define REMOTE_COMMUNICATION_RCP_DFX_H

#include <string>
#include <mutex>
#include <variant>
#include <functional>
#include <map>

namespace OHOS::NetStackExt::DfxUtils {
/*
 * HiSysEvent format
 *
 * "REMOTE_COMM": {
 *     "FAILED_RESPONSE_INFO": {
 *         "__BASE": {
 *             "type": "BEHAVIOR",
 *             "level": "CRITICAL",
 *             "privacy": 4,
 *             "preserve": true,
 *             "collect": true
 *         },
 *         "RESPONSE_INFO": {
 *             "type": "STRING"
 *         }
 *     },
 *     "LOCAL_ERROR": {
 *         "__BASE": {
 *             "type": "FAULT",
 *             "level": "CRITICAL",
 *             "privacy": 4,
 *             "preserve": true,
 *             "collect": true
 *         },
 *         "KERNEL_FUNCTION_CODE": {
 *             "type": "INT64"
 *         },
 *         "KERNEL_ERROR_CODE": {
 *             "type": "INT32"
 *         },
 *         "NETMANAGER_FUNCTION_CODE": {
 *             "type": "INT64"
 *         },
 *         "NETMANAGER_ERROR_CODE": {
 *             "type": "INT32"
 *         }
 *     }
 * },
 * */

enum class NetManagerFunctions : int64_t {
    INVALID = 0,
    DEFAULT_REGISTER_NET_CONN_CALLBACK = 1,
    DEFAULT_UNREGISTER_NET_CONN_CALLBACK = 2,
    VPN_REGISTER_NET_CONN_CALLBACK = 3,
    VPN_UNREGISTER_NET_CONN_CALLBACK = 4,
    CELLULAR_UNREGISTER_NET_CONN_CALLBACK = 5,
    GET_DEFAULT_NET = 6,
    CELLULAR_GET_DEFAULT_NET = 7,
    GET_NET_CAP = 8,
    GET_NET_LINK_INFO = 9,
    CELLULAR_GET_NET_LINK_INFO = 10,
    GET_DEFAULT_HTTP_PROXY = 11,
    UPDATE_DEFAULT_HTTP_PROXY = 12,
    GET_APP_NET = 13,
    REQUEST_NET_CONNECTION = 14,
    IS_PREFER_CELLULAR_URL = 15,
    USE_HTTP3 = 16,
    UPDATE_HTTP_INFO = 17,
    GET_NET_CAPABILITIE = 18,
};

enum class KernelFunctions : int64_t {
    INVALID = 0,
    EPOLL_WAIT = 1,
    EPOLL_CREATE = 2,
    FDSAN_EPOLL_CLOSE = 3,
    FDSAN_EVENT_CLOSE = 4,
    FDSAN_TIMER_CLOSE = 5,
    FDSAN_EPOLL_SET_OWNER = 6,
    FDSAN_EVENT_SET_OWNER = 7,
    FDSAN_TIMER_SET_OWNER = 8,
    EPOLL_CTL = 9,
    TIMERFD_CREATE = 10,
    TIMERFD_SETTIME = 11,
    EVENT_READ = 12,
    TIMER_READ = 13,
    EVENTFD = 14,
    EVENT_WRITE = 15,
};

class HiSysEvent {
public:
    static void ReportResponseError(std::string &&errorInfo, uint64_t errorCode);
    static void ReportKernelError(KernelFunctions funcCode, int32_t errorCode);
    static void ReportNetManagerError(NetManagerFunctions funcCode, int32_t errorCode);

private:
    static void ReportLocalError(KernelFunctions kernelFuncCode, int32_t kernelErrorCode,
                                 NetManagerFunctions netmanagerFuncCode, int32_t netmanagerErrorCode);
};

int CallNetManagerFunctionSync(std::function<int32_t()> &&func, std::string &&eventName, NetManagerFunctions funcCode);
int CallKernelFunctionSync(std::function<int32_t()> &&func, std::string &&eventName, KernelFunctions funcCode);
} // namespace OHOS::NetStackExt::DfxUtils
#endif // REMOTE_COMMUNICATION_RCP_DFX_H
