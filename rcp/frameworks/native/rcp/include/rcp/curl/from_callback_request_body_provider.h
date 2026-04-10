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

#ifndef REMOTE_COMMUNICATION_FROM_CALLBACK_REQUEST_BODY_PROVIDER_H
#define REMOTE_COMMUNICATION_FROM_CALLBACK_REQUEST_BODY_PROVIDER_H

#include <memory>

#include "rcp/configuration.h"
#include "rcp/request_content.h"
#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {

class Response;

class FromCallbackRequestBodyProvider : public std::enable_shared_from_this<FromCallbackRequestBodyProvider> {
public:
    FromCallbackRequestBodyProvider(std::shared_ptr<Response> response, CURL *curl,
                                    GetDataExtCallback dataRequestCallback, const PausePolicy::Sending &pausePolicy);
    FromCallbackRequestBodyProvider() = delete;

    size_t ProvideOutgoingData(char *buffer, size_t bufferSize);
    std::function<void(DataRequestResult result)> MakeDeferredResultCallback();
    void OnCancel();

    static size_t OnReadData(char *buffer, size_t itemSize, size_t items, void *userdata);

    ~FromCallbackRequestBodyProvider();

private:
    struct {
        std::optional<DataRequestResult> deferredResult;
        bool paused = false;
        bool canceled = false;
    } state_;

    std::shared_ptr<Response> response_;
    CURL *curl_;
    GetDataExtCallback dataRequestCallback_;
    PausePolicy::Sending pausePolicy_;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_FROM_CALLBACK_REQUEST_BODY_PROVIDER_H