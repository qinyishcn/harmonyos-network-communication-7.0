/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
