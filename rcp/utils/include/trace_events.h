/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_TRACE_EVENTS_H
#define REMOTE_COMMUNICATION_TRACE_EVENTS_H

namespace OHOS::NetStackExt::Rcp {
struct TraceEvents {
    static constexpr const char *FETCH = "RcpRequest::FetchBySession";
    static constexpr const char *QUEUE = "RcpRequest::QUEUE";
    static constexpr const char *DNS = "RcpRequest::DNS";
    static constexpr const char *TCP = "RcpRequest::TCP";
    static constexpr const char *TLS = "RcpRequest::TLS";
    static constexpr const char *SENDING = "RcpRequest::SENDING";
    static constexpr const char *RECEIVING = "RcpRequest::RECEIVING";
    static constexpr const char *POST_PROCESSING = "RcpRequest::POST_PROCESSING";
    static constexpr const char *NAPI_QUEUE = "RcpRequest::NAPI_QUEUE";
    static constexpr const char *SEPARATOR = "::";
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_TRACE_EVENTS_H
