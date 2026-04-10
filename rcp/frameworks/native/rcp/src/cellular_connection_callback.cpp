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

#ifndef NODE_RCP
#include "rcp_dfx.h"
#include "rcp/cellular_connection_callback.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp_native_log.h"
#include "curl/curl.h"
#include "net_conn_client.h"

namespace OHOS::NetStackExt::Rcp {
int32_t CellularNetconnCallback::NetAvailable(sptr<NetManagerStandard::NetHandle> &netHandle)
{
    std::lock_guard locker(callbackMutex_);
    if (processDone_) {
        RCP_LOGD("CellularNetconnCallback NetAvailable done");
        return 0;
    }
    RCP_LOGD("CellularNetconnCallback NetAvailable in");
    if (netHandle == nullptr) {
        RCP_LOGE("netHandle or netAllCap is null");
        if (curlCallback_) {
            (*curlCallback_)(nullptr, CURLE_OPERATION_TIMEDOUT);
        }
    } else {
        if (curlCallback_) {
            (*curlCallback_)(netHandle, 0);
        }
    }
    CompleteCellular();
    return 0;
}

int32_t CellularNetconnCallback::NetCapabilitiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                                       const sptr<NetManagerStandard::NetAllCapabilities> &netAllCap)
{
    std::lock_guard locker(callbackMutex_);
    if (processDone_) {
        RCP_LOGD("CellularNetconnCallback NetCapabilitiesChange done");
        return 0;
    }
    RCP_LOGD("CellularNetconnCallback NetCapabilitiesChange in");
    if (netHandle == nullptr || netAllCap == nullptr) {
        RCP_LOGE("netHandle or netAllCap is null");
        (*curlCallback_)(nullptr, CURLE_OPERATION_TIMEDOUT);
    } else {
        (*curlCallback_)(netHandle, 0);
    }
    CompleteCellular();
    return 0;
}

int32_t CellularNetconnCallback::NetUnavailable()
{
    std::lock_guard locker(callbackMutex_);
    if (processDone_) {
        RCP_LOGD("CellularNetconnCallback NetUnavailable done");
        return 0;
    }
    RCP_LOGE("CellularNetconnCallback NetUnavailable");
    (*curlCallback_)(nullptr, CURLE_OPERATION_TIMEDOUT);
    CompleteCellular();
    return 0;
}

void CellularNetconnCallback::CompleteCellular()
{
    processDone_ = true;
    curlCallback_ = nullptr;
}

int32_t GetDefaultNetId()
{
    NetManagerStandard::NetHandle defaultNetHandle;
    auto result = DfxUtils::CallNetManagerFunctionSync(
        [&defaultNetHandle]() -> int32_t {
            return NetManagerStandard::NetConnClient::GetInstance().GetDefaultNet(defaultNetHandle);
        },
        "RCP_OneStepLogInGetDefaultNet", DfxUtils::NetManagerFunctions::CELLULAR_GET_DEFAULT_NET);
    if (result != NetManagerStandard::NETMANAGER_SUCCESS) {
        RCP_LOGE("net manager GetDefaultNet fail, result: %{public}d", result);
        return 0;
    }
    return defaultNetHandle.GetNetId();
}
} // namespace OHOS::NetStackExt::Rcp
#endif