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

#include "rcp/curl/from_callback_request_body_provider.h"

#include "rcp/curl/epoll_request_handler.h"
#include "rcp/curl/transfer_pause_state.h"
#include "rcp/curl/curl_easy_helper.h"

#include "rcp/request.h"
#include "rcp/response.h"

#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {

FromCallbackRequestBodyProvider::FromCallbackRequestBodyProvider(std::shared_ptr<Response> response, CURL *curl,
                                                                 GetDataExtCallback dataRequestCallback,
                                                                 const PausePolicy::Sending &pausePolicy)
    : response_(std::move(std::move(response))),
      curl_(curl),
      dataRequestCallback_(std::move(dataRequestCallback)),
      pausePolicy_(pausePolicy)
{
}

FromCallbackRequestBodyProvider::~FromCallbackRequestBodyProvider()
{
    RCP_LOGD("~FromCallbackRequestBodyProvider");
}

void FromCallbackRequestBodyProvider::OnCancel()
{
    state_.canceled = true;
}

size_t FromCallbackRequestBodyProvider::OnReadData(char *buffer, size_t itemSize, size_t items, void *userdata)
{
    auto dataProvider = reinterpret_cast<FromCallbackRequestBodyProvider *>(userdata);
    return dataProvider ? dataProvider->ProvideOutgoingData(buffer, itemSize * items) : CURL_READFUNC_ABORT;
}

std::function<void(DataRequestResult)> FromCallbackRequestBodyProvider::MakeDeferredResultCallback()
{
    auto weak = weak_from_this();
    return [weak](DataRequestResult result) {
        auto strong = weak.lock();
        if (!strong) {
            return;
        }
        if (strong->state_.canceled) {
            return;
        }

        strong->state_.deferredResult = std::move(result);
        RCP_LOGD("Going to resume sending");

        auto transferId = std::any_cast<TransferId>(strong->response_->request_->GetAssociatedData());
        auto transferResumed = [weak](const TransferId &, CURL *) {
            auto strong = weak.lock();
            if (strong) {
                strong->state_.paused = false;
                RCP_LOGD("Sending resumed");
                strong->response_->AppendTraceEvent("Resume sending");
            }
        };

        strong->response_->myHandler_->ResumeSending(transferId, transferResumed);
    };
}

size_t FromCallbackRequestBodyProvider::ProvideOutgoingData(char *buffer, size_t bufferSize)
{
    DataRequestResult result;

    if (state_.deferredResult.has_value()) {
        result = std::move(state_.deferredResult.value());
        state_.deferredResult = {};
    } else {
        result = dataRequestCallback_(bufferSize, pausePolicy_.timeoutMs, MakeDeferredResultCallback());
    }

    if (result.abort) {
        if (!result.data || result.data.use_count() == 0) {
            RCP_LOGE("Abort request");
        } else {
            RCP_LOGE("Abort request due to %{public}s", result.data->c_str());
        }
        return CURL_READFUNC_ABORT;
    }

    if (result.pause) {
        RCP_LOGD("Pause sending");
        SetSendPauseState(curl_);
        state_.paused = true;
        response_->AppendTraceEvent("Pause sending");
        return CURL_READFUNC_PAUSE;
    }

    state_.paused = false;
    if (!result.data || result.data.use_count() == 0) {
        RCP_LOGD("Return 0 bytes of data to curl");
        return 0;
    }
    RCP_LOGD("Return %{public}zu bytes of data to curl", result.data->size());
    if (bufferSize > std::numeric_limits<size_t>::max()) {
        RCP_LOGE("bufferSize is too large, %{public}zu", bufferSize);
        return CURL_READFUNC_ABORT;
    }
    auto toFill = std::min(bufferSize, result.data->size());
    auto ret = memcpy_s(buffer, bufferSize, result.data->c_str(), toFill);
    if (ret != EOK) {
        return CURL_READFUNC_ABORT;
    }

    return toFill;
}

} // namespace OHOS::NetStackExt::Rcp