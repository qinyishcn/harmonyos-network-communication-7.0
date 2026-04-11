/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/curl/transfer_pause_state.h"

namespace OHOS::NetStackExt::Rcp {

TransferPauseState *GetPauseState(CURL *easyHandle)
{
    TransferPauseState *state = nullptr;
    curl_easy_getinfo(easyHandle, CURLINFO_PRIVATE, &state);

    return state;
}

void SetPauseState(CURL *easyHandle, const TransferPauseState &stateToSet)
{
    auto currentState = GetPauseState(easyHandle);
    if (currentState == nullptr) {
        currentState = new TransferPauseState();
        curl_easy_setopt(easyHandle, CURLOPT_PRIVATE, currentState);
    }
    currentState->sendingPaused = stateToSet.sendingPaused;
    currentState->receivingPaused = stateToSet.receivingPaused;
}

void SetSendPauseState(CURL *easyHandle)
{
    auto currentState = GetPauseState(easyHandle);
    if (currentState == nullptr) {
        currentState = new TransferPauseState();
        curl_easy_setopt(easyHandle, CURLOPT_PRIVATE, currentState);
    }
    currentState->sendingPaused = true;
}

void FreePauseState(CURL *easyHandle)
{
    auto currentState = GetPauseState(easyHandle);
    delete currentState;
}

} // namespace OHOS::NetStackExt::Rcp