/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/data_recorder.h"

namespace OHOS::NetStackExt::Rcp {
DataRecorder::DataRecorder(OHOS::NetStackExt::Rcp::OnDataReceiveCallback onDataReceive)
    : onDataReceive_(std::move(onDataReceive))
{
}

void DataRecorder::RecordData(const std::shared_ptr<std::string> &data,
                              const DeferredDataReceiveCallbackResultCallback &deferredResultCallback)
{
    if (deferredResultCallback == nullptr) {
        return;
    }
    if (!onDataReceive_) {
        deferredResultCallback(DataReceiveCallbackResult::CreateNegative("empty callback"));
        return;
    }
    if (data == nullptr) {
        deferredResultCallback(DataReceiveCallbackResult::CreateNegative("empty data"));
        return;
    }
    auto size = onDataReceive_(data);
    if (size == data->size()) {
        deferredResultCallback(DataReceiveCallbackResult::CreatePositive());
    } else {
        deferredResultCallback(DataReceiveCallbackResult::CreateNegative("return size does not equal to data size"));
    }
}
} // namespace OHOS::NetStackExt::Rcp