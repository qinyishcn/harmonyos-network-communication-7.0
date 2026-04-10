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

#ifndef REMOTE_COMMUNICATION_RESPONSE_BODY_RECORDER_H
#define REMOTE_COMMUNICATION_RESPONSE_BODY_RECORDER_H

#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <memory>
#ifdef ENABLE_FFRT_IF_NOT_SDK
#include <ffrt.h>
#endif

#include "rcp/configuration.h"
#include "rcp/request_content.h"
#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {

class Response;

using OnRecordingFinishedCallback = std::function<void(CURLcode operationResult)>;

class ResponseBodyRecorder {
public:
    virtual size_t RecordIncomingData(const void *buffer, size_t bufferSize)
    {
        (void)bufferSize;
        (void)buffer;
        return 0;
    };

    virtual void TransferDone(CURLcode operationResult, OnRecordingFinishedCallback recordingFinishedCallback)
    {
        recordingFinishedCallback(operationResult);
    }

    virtual void OnCancel() = 0;
    virtual size_t GetRecordedBytesCount() = 0;
    virtual ~ResponseBodyRecorder() = default;

private:
};

class ToMemoryResponseBodyRecorder : public ResponseBodyRecorder {
public:
    ToMemoryResponseBodyRecorder() = delete;
    explicit ToMemoryResponseBodyRecorder(std::shared_ptr<Response> response);

    size_t RecordIncomingData(const void *buffer, size_t bufferSize) override;
    void OnCancel() override;

    size_t GetRecordedBytesCount() override;

private:
    std::shared_ptr<Response> response_;
};

class ToSimpleCallbackResponseBodyRecorder : public ResponseBodyRecorder {
public:
    ToSimpleCallbackResponseBodyRecorder() = delete;
    explicit ToSimpleCallbackResponseBodyRecorder(std::shared_ptr<Response> response);

    size_t RecordIncomingData(const void *buffer, size_t bufferSize) override;
    void OnCancel() override;

    size_t GetRecordedBytesCount() override;

private:
    OnDataReceiveCallback simpleCallback_;
    std::atomic_size_t recordedSize_;
};

class ToCallbackResponseBodyRecorder : public ResponseBodyRecorder,
                                       public std::enable_shared_from_this<ToCallbackResponseBodyRecorder> {
public:
    ToCallbackResponseBodyRecorder(std::shared_ptr<Response> response, CURL *curl,
                                   OnDataReceiveExtCallback dataReceiveCallback,
                                   const PausePolicy::Receiving &pausePolicy);
    ~ToCallbackResponseBodyRecorder() override { std::lock_guard lock(accessMutex_); }
    size_t RecordIncomingData(const void *buffer, size_t bufferSize) override;

    void TransferDone(CURLcode operationResult, OnRecordingFinishedCallback recordingFinishedCallback) override;
    void OnCancel() override;

    size_t GetRecordedBytesCount() override;

private:
#ifdef ENABLE_FFRT_IF_NOT_SDK
    ffrt::recursive_mutex accessMutex_;
#else
    std::recursive_mutex accessMutex_;
#endif
    struct {
        std::atomic<size_t> recordedBytesCounter = 0;
        size_t lastCallbackCallDataSize = 0;
        std::chrono::steady_clock::time_point callbackStart;
        std::optional<DataReceiveCallbackResult> deferredResult;
        std::string reminder;
        bool waitingResultFromUser = false;
        bool paused = false;
        bool abort = false;
        bool done = false;
        bool canceled = false;
        CURLcode operationResult = CURLE_OK;
        OnRecordingFinishedCallback recordingFinishedCallback = nullptr;
    } state_;

    std::shared_ptr<Response> response_;
    OnDataReceiveExtCallback dataReceiveCallback_;
    PausePolicy::Receiving pausePolicy_;

    void DataReceiveCallbackResultCallback(const DataReceiveCallbackResult &result);
    void LastDataReceiveCallbackResultCallback(const DataReceiveCallbackResult &result);
    void HandleContinueRcv();
    void DataRcvJsCallback();
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_RESPONSE_BODY_RECORDER_H