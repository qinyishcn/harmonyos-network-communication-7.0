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

#ifndef REMOTE_COMMUNICATION_CELLULAR_CONNECTION_CALLBACK_H
#define REMOTE_COMMUNICATION_CELLULAR_CONNECTION_CALLBACK_H

#ifndef NODE_RCP
#include <functional>

#include "net_conn_callback_stub.h"

namespace OHOS::NetStackExt::Rcp {
class CellularNetconnCallback : public NetManagerStandard::NetConnCallbackStub,
                                public std::enable_shared_from_this<CellularNetconnCallback> {
public:
    using CallbackWithCellular =
        std::shared_ptr<std::function<void(const sptr<NetManagerStandard::NetHandle> &, const int32_t)>>;
    constexpr static int32_t MAX_REGISTER_TIME_OUT = 10000;

private:
    volatile bool processDone_;
    std::mutex callbackMutex_;
    CallbackWithCellular curlCallback_;

public:
    explicit CellularNetconnCallback(CallbackWithCellular &callback) : processDone_(false), curlCallback_(callback){};
    int32_t NetAvailable(sptr<NetManagerStandard::NetHandle> &netHandle) override;
    int32_t NetCapabilitiesChange(sptr<NetManagerStandard::NetHandle> &netHandle,
                                  const sptr<NetManagerStandard::NetAllCapabilities> &netAllCap) override;
    int32_t NetUnavailable() override;

private:
    void CompleteCellular();
};

[[nodiscard]] int32_t GetDefaultNetId();
} // namespace OHOS::NetStackExt::Rcp
#endif
#endif // REMOTE_COMMUNICATION_CELLULAR_CONNECTION_CALLBACK_H
