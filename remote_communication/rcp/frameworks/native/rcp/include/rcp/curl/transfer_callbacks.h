/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
