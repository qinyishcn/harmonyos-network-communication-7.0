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