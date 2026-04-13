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