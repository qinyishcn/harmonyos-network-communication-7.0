/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_TRANSFER_PAUSE_STATE_H
#define REMOTE_COMMUNICATION_TRANSFER_PAUSE_STATE_H

#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {

struct TransferPauseState {
    bool sendingPaused = false;
    bool receivingPaused = false;
};

TransferPauseState *GetPauseState(CURL *easyHandle);
void SetPauseState(CURL *easyHandle, const TransferPauseState &stateToSet);
void SetSendPauseState(CURL *easyHandle);
void FreePauseState(CURL *easyHandle);

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_TRANSFER_PAUSE_STATE_H