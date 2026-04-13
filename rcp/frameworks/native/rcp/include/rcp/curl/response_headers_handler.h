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

#ifndef REMOTE_COMMUNICATION_RESPONSE_HEADERS_HANDLER_H
#define REMOTE_COMMUNICATION_RESPONSE_HEADERS_HANDLER_H

#include <list>
#include <string>
#include <optional>

#include "rcp/configuration.h"
#include "rcp/http_options.h"
#include "rcp/response.h"

namespace OHOS::NetStackExt::Rcp {

class ResponseHeadersHandler {
public:
    ResponseHeadersHandler() = default;
    explicit ResponseHeadersHandler(const HttpEventsHandler &eventsHandler)
        : onHeadersReceive_(eventsHandler.onHeaderReceive), onRawHeaderReceive_(eventsHandler.onRawHeaderReceive)
    {
    }

    bool ReportHeaders(const void *data, size_t length, std::optional<StatusCode> transferStatus);
    void ReportHeaders();

    [[nodiscard]] std::string GetReasonPhrase() const;
    [[nodiscard]] std::shared_ptr<Headers> GetHeaders() const;
    [[nodiscard]] std::list<ResponseCookies> GetCookie() const;

private:
    void UpdateHeaderData();

    struct {
        std::string raw;
        bool isCallbackCalled = false;
        std::shared_ptr<Headers> parsed;
        std::list<ResponseCookies> cookies;
    } headers_;

    OnHeaderReceiveCallback onHeadersReceive_ = nullptr;
    OnRawHeaderReceiveCallback onRawHeaderReceive_ = nullptr;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_RESPONSE_HEADERS_HANDLER_H
