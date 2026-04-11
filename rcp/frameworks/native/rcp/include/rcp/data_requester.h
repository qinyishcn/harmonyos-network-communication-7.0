/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTECOMMUNICATIONKIT_DATA_REQUESTER_H
#define REMOTECOMMUNICATIONKIT_DATA_REQUESTER_H

#include <memory>
#include <string>
#include "rcp/request_content.h"

namespace OHOS::NetStackExt::Rcp {
class DataRequester {
public:
    DataRequester() = delete;
    explicit DataRequester(GetDataCallback getDataCallback);
    DataRequestResult RequestData(size_t bytesRequested, long timeoutMs,
                                  const DeferredDataRequestResultCallback& doneCallback);

private:
    GetDataCallback getDataCallback_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTECOMMUNICATIONKIT_DATA_REQUESTER_H
