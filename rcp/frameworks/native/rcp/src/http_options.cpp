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

#include "rcp_native_common_utils.h"

#include "rcp/http_options.h"

namespace OHOS::NetStackExt::Rcp {
// https://curl.se/libcurl/c/CURLOPT_COOKIE.html
// something like: "tool=curl; fun=yes;"
std::string RequestCookies::ToString()
{
    std::string s;
    for (const auto &[key, value] : *this) {
        s.append(key).append("=").append(value).append("; ");
    }
    if (!s.empty()) {
        s.pop_back(); // pop last " "
    }
    return s;
}

void ResponseCookies::SetField(const std::string &keyValue)
{
    std::string key;
    std::string val;
    auto pos = keyValue.find('=');
    if (pos == std::string::npos) {
        key = keyValue;
    } else {
        key = keyValue.substr(0, pos);
        val = keyValue.substr(pos + 1); // 1 == "=".length()
    }
    if (CommonUtils::ToLower(key) == "domain") {
        domain = val;
        return;
    }
    if (CommonUtils::ToLower(key) == "path") {
        path = val;
        return;
    }
    if (CommonUtils::ToLower(key) == "expires") {
        expires = val;
        return;
    }
    if (CommonUtils::ToLower(key) == "max-age") {
        char *error = nullptr;
        constexpr int LONG_BASE = 10;
        maxAge.emplace(std::strtoull(val.c_str(), &error, LONG_BASE));
        return;
    }
    if (CommonUtils::ToLower(key) == "httponly") {
        httpOnly.emplace(true);
        return;
    }
    if (CommonUtils::ToLower(key) == "secure") {
        secure.emplace(true);
        return;
    }
    if (CommonUtils::ToLower(key) == "samesite") {
        sameSite = val;
        return;
    }
    cookieAttributes.emplace(key, val);
}

ResponseCookies ResponseCookies::ParseFromString(const std::string &cookieString)
{
    ResponseCookies cookies;
    cookies.rawSize = cookieString.size();
    cookies.originString = cookieString;
    auto vec = CommonUtils::Split(cookieString, "; ");
    // then the nameValue should be "name=value" or "name"
    if (vec.empty()) {
        return cookies;
    }

    // The first one is name=value
    auto nameValue = *vec.begin();
    auto pos = nameValue.find('=');
    if (pos == std::string::npos) {
        cookies.name = nameValue;
    } else {
        cookies.name = nameValue.substr(0, pos);
        cookies.value = nameValue.substr(pos + 1); // 1 == "=".length()
    }

    // first one is name and value
    for (auto it = vec.begin() + 1; it != vec.end(); ++it) {
        cookies.SetField(*it);
    }
    return cookies;
}

uint32_t Headers::ParseStatusCodeFromString(const std::string &headerString)
{
    uint32_t statusCode = 0;
    if (CommonUtils::Strip(headerString).empty()) {
        return statusCode;
    }
    std::vector<std::string> tmpVec = CommonUtils::Split(headerString, " ");
    if (tmpVec.size() <= 1) {
        return statusCode;
    }
    char *endptr = nullptr;
    std::string tmpStr = tmpVec[1];
    constexpr int DECIMAL_BASE = 10;
    uint32_t tmpCode = static_cast<uint32_t>(std::strtol(CommonUtils::Strip(tmpStr).c_str(), &endptr, DECIMAL_BASE));
    if (endptr && *endptr == '\0') {
        statusCode = tmpCode;
    }
    return statusCode;
}

std::shared_ptr<Headers> Headers::ParseFromString(const std::string &headerString)
{
    auto headers = std::make_shared<Headers>();
    // Follow RFC
    std::vector<std::string> vec = CommonUtils::Split(headerString, "\r\n");
    for (const auto &header : vec) {
        if (CommonUtils::Strip(header).empty()) {
            continue;
        }
        // Follow RFC
        auto index = header.find(':');
        if (index == std::string::npos) {
            // Ignore status line and bad headers
            continue;
        }
        auto key = CommonUtils::ToLower(CommonUtils::Strip(header.substr(0, index)));
        auto value = CommonUtils::Strip(header.substr(index + 1));
        auto it = headers->find(key);
        if (it != headers->end()) {
            it->second.emplace_back(value);
        } else {
            std::vector<std::string> valueVec;
            valueVec.emplace_back(value);
            headers->emplace(key, valueVec);
        }
    }
    return headers;
}
} // namespace OHOS::NetStackExt::Rcp
