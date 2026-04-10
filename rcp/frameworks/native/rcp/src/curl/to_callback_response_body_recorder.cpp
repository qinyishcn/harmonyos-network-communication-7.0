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

#include <utility>

#include "rcp/curl/epoll_request_handler.h"
#include "rcp/curl/response_body_recorder.h"
#include "rcp/curl/curl_error_convertor.h"

#include "rcp/response.h"
#include "rcp/request.h"

#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {

ToCallbackResponseBodyRecorder::ToCallbackResponseBodyRecorder(std::shared_ptr<Response> response, CURL *curl,
                                                               OnDataReceiveExtCallback dataReceiveCallback,
                                                               const PausePolicy::Receiving &pausePolicy)
    : response_(std::move(response)), dataReceiveCallback_(std::move(dataReceiveCallback)), pausePolicy_(pausePolicy)
{
    (void)curl;
}

size_t ToCallbackResponseBodyRecorder::RecordIncomingData(const void *buffer, size_t bufferSize)
{
    std::lock_guard lock(accessMutex_);
    if (state_.deferredResult.has_value()) {
        auto result = std::move(state_.deferredResult.value());
        state_.deferredResult = {};
        if (result.abort) {
            RCP_LOGE("Abort request. Reason=%{public}s", result.ToString());
            state_.abort = true;
            response_->errCode_ = CurlErrorConvertor::ConvertErrorCode(CURLE_WRITE_ERROR);
            auto transferId = std::any_cast<TransferId>(response_->request_->GetAssociatedData());
            response_->myHandler_->Abort(transferId); // force abort the transfer
            return CURL_WRITEFUNC_ERROR;
        }
    }

    if (state_.waitingResultFromUser) {
        auto nextSize = state_.reminder.size() + bufferSize;
        auto callbackWorkDuration = std::chrono::steady_clock::now() - state_.callbackStart;
        if (pausePolicy_.timeoutMs.has_value() &&
            callbackWorkDuration > std::chrono::milliseconds(pausePolicy_.timeoutMs.value())) {
            RCP_LOGD("Pause request due to timeout");
            state_.paused = true;
            response_->AppendTraceEvent("Pause receiving due to timeout");
            return CURL_WRITEFUNC_PAUSE;
        }
        if (!pausePolicy_.timeoutMs.has_value() && pausePolicy_.cacheSize.has_value() &&
            (nextSize > pausePolicy_.cacheSize.value())) {
            RCP_LOGD("Pause request due to cache size");
            state_.paused = true;
            response_->AppendTraceEvent("Pause receiving due to cache size");
            return CURL_WRITEFUNC_PAUSE;
        }
        state_.reminder.append(reinterpret_cast<const char *>(buffer), bufferSize);
        return bufferSize;
    }
    state_.reminder.append(reinterpret_cast<const char *>(buffer), bufferSize);
    DataRcvJsCallback();
    return bufferSize;
}

void ToCallbackResponseBodyRecorder::DataRcvJsCallback()
{
    auto partialContent = std::make_shared<std::string>(std::move(state_.reminder));
    state_.reminder = {};
    state_.waitingResultFromUser = true;
    state_.callbackStart = std::chrono::steady_clock::now();
    state_.lastCallbackCallDataSize = partialContent->size();
    auto weak = weak_from_this();
    dataReceiveCallback_(partialContent, [weak](const DataReceiveCallbackResult &result) {
        auto strong = weak.lock();
        if (strong) {
            strong->DataReceiveCallbackResultCallback(result);
        }
    });
}

void ToCallbackResponseBodyRecorder::OnCancel()
{
    std::lock_guard lock(accessMutex_);
    state_.canceled = true;
}

void ToCallbackResponseBodyRecorder::HandleContinueRcv()
{
    if (state_.reminder.empty()) {
        return;
    }
    DataRcvJsCallback();
}

void ToCallbackResponseBodyRecorder::DataReceiveCallbackResultCallback(const DataReceiveCallbackResult &result)
{
    std::lock_guard lock(accessMutex_);

    if (state_.canceled) {
        RCP_LOGD("Request %{public}s canceled. Do nothing", response_->request_->GetId().c_str());
        return;
    }

    state_.recordedBytesCounter += state_.lastCallbackCallDataSize;

    state_.deferredResult = result;
    state_.waitingResultFromUser = false;

    if (state_.paused) {
        auto transferId = std::any_cast<TransferId>(response_->request_->GetAssociatedData());
        auto weak = weak_from_this();
        auto transferResumed = [weak](const TransferId &, CURL *) {
            auto strong = weak.lock();
            if (!strong) {
                return;
            }
            strong->state_.paused = false;
            if (strong->response_) {
                strong->response_->AppendTraceEvent("Resume receiving");
            }
        };

        response_->myHandler_->ResumeReceiving(transferId, transferResumed);
    }

    if (!state_.done) {
        HandleContinueRcv();
        return;
    }

    if (state_.operationResult != CURLE_OK || state_.reminder.empty() || result.abort) {
        if (result.abort) {
            RCP_LOGE("Abort transfer");
            state_.recordingFinishedCallback(CURLE_WRITE_ERROR);
        } else {
            state_.recordingFinishedCallback(state_.operationResult);
        }
        return;
    }

    state_.lastCallbackCallDataSize = state_.reminder.size();
    auto weak = weak_from_this();
    dataReceiveCallback_(std::make_shared<std::string>(state_.reminder),
                         [weak](const DataReceiveCallbackResult &result) {
                             auto strong = weak.lock();
                             if (strong) {
                                 strong->LastDataReceiveCallbackResultCallback(result);
                             }
                         });
}

void ToCallbackResponseBodyRecorder::LastDataReceiveCallbackResultCallback(const DataReceiveCallbackResult &result)
{
    std::lock_guard lock(accessMutex_);

    if (state_.canceled) {
        RCP_LOGD("Request %{public}s canceled. Do nothing", response_->request_->GetId().c_str());
        return;
    }

    state_.recordedBytesCounter += state_.lastCallbackCallDataSize;

    if (result.abort) {
        RCP_LOGE("Abort transfer");
        state_.recordingFinishedCallback(CURLE_WRITE_ERROR);
    } else {
        state_.recordingFinishedCallback(CURLE_OK);
    }
}

void ToCallbackResponseBodyRecorder::TransferDone(CURLcode operationResult,
                                                  OnRecordingFinishedCallback recordingFinishedCallback)
{
    std::lock_guard lock(accessMutex_);
    RCP_LOGD("Get access from curl done callback operationResult %{public}d", operationResult);

    state_.operationResult = operationResult;
    state_.recordingFinishedCallback = recordingFinishedCallback;
    state_.done = true;

    if (state_.waitingResultFromUser) {
        RCP_LOGD("Postpone finalization until user callback result");
        return;
    }

    if (operationResult != CURLE_OK || state_.reminder.empty()) {
        recordingFinishedCallback(operationResult);
        return;
    }

    RCP_LOGD("Notify about reminder");
    state_.lastCallbackCallDataSize = state_.reminder.size();
    auto weak = weak_from_this();
    dataReceiveCallback_(std::make_shared<std::string>(state_.reminder),
                         [weak](const DataReceiveCallbackResult &result) {
                             auto strong = weak.lock();
                             if (strong) {
                                 strong->LastDataReceiveCallbackResultCallback(result);
                             }
                         });
}

size_t ToCallbackResponseBodyRecorder::GetRecordedBytesCount()
{
    return state_.recordedBytesCounter;
}

} // namespace OHOS::NetStackExt::Rcp