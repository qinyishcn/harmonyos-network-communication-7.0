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

#include <unistd.h>

#include "net_conn_client.h"
#include "hisysevent.h"
#include "hitrace/hitracechain.h"

#include "rcp_dfx.h"

#include <rcp_native_log.h>

namespace OHOS::NetStackExt::DfxUtils {
void HiSysEvent::ReportResponseError(std::string &&errorInfo, uint64_t errorCode)
{
    if (errorInfo.empty()) {
        return;
    }
    HiSysEventWrite(HiviewDFX::HiSysEvent::Domain::REMOTE_COMMUNICATION, "FAILED_RESPONSE_INFO",
                    HiviewDFX::HiSysEvent::EventType::BEHAVIOR, "RESPONSE_INFO", std::move(errorInfo),
                    "RESPONSE_ERROR_CODE", errorCode);
}

void HiSysEvent::ReportKernelError(KernelFunctions funcCode, int32_t errorCode)
{
    if (funcCode == KernelFunctions::INVALID || errorCode == 0 || errorCode == EINTR || errorCode == EAGAIN) {
        return;
    }
    ReportLocalError(funcCode, errorCode, NetManagerFunctions::INVALID, 0);
}

void HiSysEvent::ReportNetManagerError(NetManagerFunctions funcCode, int32_t errorCode)
{
    if (funcCode == NetManagerFunctions::INVALID || errorCode == NetManagerStandard::NETMANAGER_SUCCESS) {
        return;
    }
    ReportLocalError(KernelFunctions::INVALID, 0, funcCode, errorCode);
}

void HiSysEvent::ReportLocalError(KernelFunctions kernelFuncCode, int32_t kernelErrorCode,
                                  NetManagerFunctions netmanagerFuncCode, int32_t netmanagerErrorCode)
{
    HiSysEventWrite(HiviewDFX::HiSysEvent::Domain::REMOTE_COMMUNICATION, "LOCAL_ERROR",
                    HiviewDFX::HiSysEvent::EventType::FAULT, "KERNEL_FUNCTION_CODE",
                    static_cast<int64_t>(kernelFuncCode), "KERNEL_ERROR_CODE", kernelErrorCode,
                    "NETMANAGER_FUNCTION_CODE", static_cast<int64_t>(netmanagerFuncCode), "NETMANAGER_ERROR_CODE",
                    netmanagerErrorCode);
}

class HiTraceChain {
public:
    HiTraceChain(const HiTraceChain &) = delete;
    HiTraceChain(HiTraceChain &&) = delete;
    HiTraceChain &operator=(const HiTraceChain &) = delete;
    HiTraceChain &operator=(HiTraceChain &&) = delete;

    // HITRACE_FLAG_INCLUDE_ASYNC: Tracking synchronous and asynchronous calls
    // HITRACE_FLAG_NO_BE_INFO: Do not output start and end information
    // HITRACE_FLAG_DONOT_CREATE_SPAN: Do not create span
    static constexpr int RCP_HI_TRACE_FLAG = HiTraceFlag::HITRACE_FLAG_INCLUDE_ASYNC |
                                             HiTraceFlag::HITRACE_FLAG_NO_BE_INFO |
                                             HiTraceFlag::HITRACE_FLAG_DONOT_CREATE_SPAN;

    explicit HiTraceChain(std::string &&eventName) : eventName_(eventName)
    {
        // Get the HiTraceId of the current thread
        const HiviewDFX::HiTraceId currentId = HiviewDFX::HiTraceChain::GetId();

        // The current ID is valid, indicating that the ID was created upstream.
        if (currentId.IsValid()) {
            RCP_LOGD("Currently, there is an existing valid ID, name:%{public}s", eventName_.c_str());
        } else {
            // If the ID is invalid, you need to execute begin to initialize.
            chainId_ = HiviewDFX::HiTraceChain::Begin(eventName_, RCP_HI_TRACE_FLAG);
            RCP_LOGD("HiTraceBegin name:%{public}s flags:0x%{public}.2x", eventName_.c_str(), RCP_HI_TRACE_FLAG);
        }
    }

    ~HiTraceChain()
    {
        // Only the id initialized by this thread needs to be ended in this thread.
        if (chainId_.has_value()) {
            RCP_LOGD("HiTraceEnd name:%{public}s flags:0x%{public}.2x", eventName_.c_str(), RCP_HI_TRACE_FLAG);
            HiviewDFX::HiTraceChain::End(chainId_.value());
        }
    }

private:
    std::string eventName_;
    std::optional<HiviewDFX::HiTraceId> chainId_;
};

int32_t CallNetManagerFunctionSyncWithHiTraceChain(std::function<int32_t()> &&func, std::string &&eventName)
{
    HiTraceChain chain(std::move(eventName));
    return func();
}

int CallNetManagerFunctionSync(std::function<int32_t()> &&func, std::string &&eventName, NetManagerFunctions funcCode)
{
    auto ret = CallNetManagerFunctionSyncWithHiTraceChain(std::move(func), std::move(eventName));
    HiSysEvent::ReportNetManagerError(funcCode, ret);
    return ret;
}

int32_t CallKernelFunctionSyncWithHiTraceChain(std::function<int32_t()> &&func, std::string &&eventName)
{
    HiTraceChain chain(std::move(eventName));
    return TEMP_FAILURE_RETRY(func());
}

int CallKernelFunctionSync(std::function<int32_t()> &&func, std::string &&eventName, KernelFunctions funcCode)
{
    auto ret = CallKernelFunctionSyncWithHiTraceChain(std::move(func), std::move(eventName));
    // cache errno here
    auto err = errno;
    if (ret < 0) {
        // errno maybe changed during this function
        HiSysEvent::ReportKernelError(funcCode, err);
    }
    // set errno to err, which is really generated by func
    errno = err;
    return ret;
}
} // namespace OHOS::NetStackExt::DfxUtils