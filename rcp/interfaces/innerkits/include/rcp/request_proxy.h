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
    virtual void SetDefaultSessionFlag() = 0;
    virtual void SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                            SetCookiesCallback &&setCookiesCallback) = 0;
    virtual void GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback) = 0;
    virtual ~RequestProxy() = default;

protected:
    std::shared_ptr<RequestParser> requestParser_;
    std::shared_ptr<ResponseParser> responseParser_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_REQUEST_PROXY_H
