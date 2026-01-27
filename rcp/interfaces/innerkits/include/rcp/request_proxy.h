/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_REQUEST_PROXY_H
#define REMOTE_COMMUNICATION_REQUEST_PROXY_H

#include "error.h"
#include "request.h"
#include "response.h"

namespace OHOS::NetStackExt::Rcp {
using CallbackRunner = std::function<void(const std::function<void()> &)>;

class RequestProxy {
public:
    virtual void RunRequest(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) = 0;
    [[nodiscard]] virtual std::shared_ptr<Response> SyncRunRequest(const std::shared_ptr<Request> &request,
                                                                   uint32_t &errCode) = 0;
    [[nodiscard]] virtual std::shared_ptr<Response> SyncRunRequest(const std::shared_ptr<Request> &request,
                                                                   uint32_t &errCode,
                                                                   std::optional<ExtendResponseInfo> &info) = 0;
    virtual void Cancel(const std::shared_ptr<Request> &request) = 0;
    virtual void Cancel(const std::list<std::shared_ptr<Request>> &requests) = 0;
    virtual void Cancel() = 0;
    virtual void Close() = 0;
    virtual void ReCreate() = 0;
    virtual void SetAsyncRunnerFlag() = 0;
    virtual ~RequestProxy() = default;

protected:
    std::shared_ptr<RequestParser> requestParser_;
    std::shared_ptr<ResponseParser> responseParser_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_REQUEST_PROXY_H
