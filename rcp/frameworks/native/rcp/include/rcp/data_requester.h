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
