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