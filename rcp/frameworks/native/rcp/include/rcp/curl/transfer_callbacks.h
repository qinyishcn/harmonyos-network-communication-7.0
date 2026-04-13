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

#ifndef REMOTE_COMMUNICATION_TRANSFER_CALLBACKS_H
#define REMOTE_COMMUNICATION_TRANSFER_CALLBACKS_H

#include <functional>

#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {
struct TransferDoneInfo {
    int sock = 0;
    int lastEpollAction = 0;
};

using TransferId = std::string;
using TransferDoneCallback =
    std::function<void(TransferId transferId, CURLcode resultCode, CURL *easyHandle, const TransferDoneInfo &info)>;
using TransferStartedCallback = std::function<void(TransferId transferId, CURL *easyHandle)>;
using TransferCanceledCallback = std::function<void(TransferId transferId, CURL *easyHandle)>;
using TransferReadWriteTimeoutCallback = std::function<void(TransferId transferId, CURL *easyHandle)>;
using TransferAbortedCallback = std::function<void(TransferId transferId, CURL *easyHandle)>;
using ResumedCallback = std::function<void(TransferId transferId, CURL *easyHandle)>;
using TransferErrorCallback = std::function<void(CURL *easyHandle)>;
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_TRANSFER_CALLBACKS_H
