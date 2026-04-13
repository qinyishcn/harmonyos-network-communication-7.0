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

#include "rcp/curl/response_headers_handler.h"

#include "rcp/response.h"

#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {

static std::string GetReasonPhraseFromHeaders(const std::string &headers);
static bool IsHeadersReceived(const std::string &str);

std::string ResponseHeadersHandler::GetReasonPhrase() const
{
    return GetReasonPhraseFromHeaders(headers_.raw);
}

std::shared_ptr<Headers> ResponseHeadersHandler::GetHeaders() const
{
    return headers_.parsed;
}

std::list<ResponseCookies> ResponseHeadersHandler::GetCookie() const
{
    return headers_.cookies;
}

bool ResponseHeadersHandler::ReportHeaders(const void *data, size_t length, std::optional<StatusCode> transferStatus)
{
    if (onRawHeaderReceive_) {
        std::string rawHeader;
        rawHeader.append(reinterpret_cast<const char *>(data), length);
        onRawHeaderReceive_(rawHeader);
    }

    if (IsHeadersReceived(headers_.raw)) {
        headers_.raw.clear();
    }
    headers_.raw.append(reinterpret_cast<const char *>(data), length);

    if (!IsHeadersReceived(headers_.raw)) {
        return true;
    }

    UpdateHeaderData();

    if (!onHeadersReceive_) {
        return true;
    }

    if (!transferStatus.has_value()) {
        RCP_LOGE("No status code");
        return false;
    }

    auto code = static_cast<long>(transferStatus.value());
    if (code < static_cast<long>(StatusCode::MULT_CHOICE) ||
        code >= static_cast<long>(StatusCode::BAD_REQUEST)) { // not a redirect
        headers_.isCallbackCalled = true;
        RCP_LOGD("Report headers");
        (void)onHeadersReceive_(GetHeaders());
    }

    return true;
}

void ResponseHeadersHandler::UpdateHeaderData()
{
    headers_.parsed = Headers::ParseFromString(headers_.raw);
    headers_.cookies.clear();
    for (const auto &it : *headers_.parsed) {
        if (CommonUtils::ToLower(it.first) != "set-cookie") {
            continue;
        }
        for (const auto &value : it.second) {
            if (!value.empty()) {
                headers_.cookies.emplace_back(ResponseCookies::ParseFromString(value));
            }
        }
    }
}

void ResponseHeadersHandler::ReportHeaders()
{
    if (onHeadersReceive_ && !headers_.isCallbackCalled && IsHeadersReceived(headers_.raw)) {
        headers_.isCallbackCalled = true;
        RCP_LOGD("Report headers");
        (void)onHeadersReceive_(GetHeaders());
    }
}

bool IsHeadersReceived(const std::string &str)
{
    return CommonUtils::EndsWith(str, CommonUtils::HTTP_RESPONSE_HEADER_SEPARATOR);
}

std::string GetReasonPhraseFromHeaders(const std::string &headers)
{
    static constexpr const size_t STATUS_LINE_SIZE = 3;

    std::vector<std::string> vec = CommonUtils::Split(headers, "\r\n");
    if (vec.empty()) {
        return {};
    }
    std::vector<std::string> resVec;
    for (const auto &s : vec) {
        if (s.find(":") != std::string::npos) {
            continue;
        }
        auto temp = CommonUtils::Split(s, " ");
        if (temp.size() < STATUS_LINE_SIZE) {
            continue;
        }
        if (temp.size() == STATUS_LINE_SIZE) {
            resVec.emplace_back(temp[STATUS_LINE_SIZE - 1]);
        }
        std::string res;
        for (size_t i = STATUS_LINE_SIZE - 1; i < temp.size(); ++i) {
            res += temp[i] + " ";
        }
        if (!res.empty()) {
            res.pop_back();
        }
        resVec.emplace_back(res);
    }
    if (resVec.empty()) {
        return {};
    }
    return *(resVec.end() - 1);
}

} // namespace OHOS::NetStackExt::Rcp
