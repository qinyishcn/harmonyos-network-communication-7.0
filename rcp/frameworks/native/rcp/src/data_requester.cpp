/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/data_requester.h"

namespace OHOS::NetStackExt::Rcp {
DataRequester::DataRequester(GetDataCallback getDataCallback) : getDataCallback_(std::move(getDataCallback)) {}

DataRequestResult DataRequester::RequestData(size_t bytesRequested, long timeoutMs,
                                             const DeferredDataRequestResultCallback &doneCallback)
{
    (void)timeoutMs;
    (void)doneCallback;
    if (getDataCallback_ == nullptr) {
        return DataRequestResult::CreateNegative("get nullptr callback");
    }
    // innerAPI use call GetDataCallback in a sync way.
    auto data = getDataCallback_(bytesRequested);
    if (!data) {
        return DataRequestResult::CreateNegative("get nullptr string");
    }
    if (data->empty()) {
        return DataRequestResult::CreateEmptyPositive();
    }
    return DataRequestResult::CreatePositive(data);
}
} // namespace OHOS::NetStackExt::Rcp