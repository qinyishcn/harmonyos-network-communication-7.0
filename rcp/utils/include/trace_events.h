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
