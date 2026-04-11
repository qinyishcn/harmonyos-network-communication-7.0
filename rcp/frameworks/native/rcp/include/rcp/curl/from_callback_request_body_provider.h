/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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