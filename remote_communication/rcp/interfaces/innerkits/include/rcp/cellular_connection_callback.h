/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
