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

#ifndef REMOTE_COMMUNICATION_HTTP_OPTIONS_H
#define REMOTE_COMMUNICATION_HTTP_OPTIONS_H

#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "request_content.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr const char *CONTENT_TYPE = "content-type";

struct PredefinedContentType {
    static constexpr const char *const APPLICATION_JSON = "application/json";
    static constexpr const char *const TEXT_PLAIN = "text/plain";
    static constexpr const char *const MULTIPART_FORM_DATA = "multipart/form-data";
    static constexpr const char *const APPLICATION_OCTET_STREAM = "application/octet-stream";
    static constexpr const char *const APPLICATION_X_WWW_URL_ENCODED = "application/x-www-form-urlencoded";
};

struct HttpMethod {
    static constexpr const char *const GET = "GET";
    static constexpr const char *const HEAD = "HEAD";
    static constexpr const char *const OPTIONS = "OPTIONS";
    static constexpr const char *const TRACE = "TRACE";
    static constexpr const char *const DELETE = "DELETE";
    static constexpr const char *const POST = "POST";
    static constexpr const char *const PUT = "PUT";
    static constexpr const char *const PATCH = "PATCH";
};

/*
 * export interface HttpOptions {
 *     method?: HttpMethod;
 *     assumesHTTP3Capable?: boolean;
 *     content?: RequestContent;
 *     headers?: Headers;
 * }
 *
 * export type Headers = {
 *     [k: string]: string | string[];
 *     accept?: ContentType | ContentType[];
 *     'content-type'?: ContentType;
 *     location?: string;
 * };
 * */
struct Headers : public std::unordered_map<std::string, std::vector<std::string>> {
    [[nodiscard]] static std::shared_ptr<Headers> MakeDefaultHeadersForGet()
    {
        return nullptr; // let the http library to decide
    }
    [[nodiscard]] static std::shared_ptr<Headers> MakeDefaultHeadersForPost()
    {
        return nullptr; // let the http library to decide
    }
    [[nodiscard]] static std::shared_ptr<Headers> MakeDefaultHeadersForPut()
    {
        return nullptr; // let the http library to decide
    }
    [[nodiscard]] static std::shared_ptr<Headers> MakeDefaultHeadersForHead()
    {
        return nullptr; // let the http library to decide
    }
    [[nodiscard]] static std::shared_ptr<Headers> MakeDefaultHeadersForDelete()
    {
        return nullptr; // let the http library to decide
    }
    [[nodiscard]] static std::shared_ptr<Headers> ParseFromString(const std::string &headerString);
    [[nodiscard]] static uint32_t ParseStatusCodeFromString(const std::string &headerString);
};

/*
 * export interface HttpCookie {
 *   name: string;
 *   value?: string;
 *   domain: string;
 *   path: string;
 *   expires?: string;
 *   maxAge?: number;
 *   isSecure?: boolean;
 *   httpOnly?: boolean;
 *   sameSite?: string;
 *   partitionKey?: string;
 *   priority?: string;
 *   size?: number;
 *   cookieAttributes?: CookieAttributes;
 * }
 *
 * export type CookieAttributes = {
 *   [k: string]: string | undefined;
 * };
 * */

struct ResponseCookies {
    std::string name;
    std::string value;
    std::string domain;
    std::string path;
    std::string expires;
    std::optional<uint64_t> maxAge; // key = "max-age"
    std::optional<bool> secure;
    std::optional<bool> httpOnly;
    std::string sameSite;
    size_t rawSize = 0;
    std::unordered_map<std::string, std::string> cookieAttributes;
    // actually, most time, callers do not need to use this field
    std::string originString;
    [[nodiscard]] static ResponseCookies ParseFromString(const std::string &cookieString);

private:
    void SetField(const std::string &keyValue);
};

struct RequestCookies : public std::unordered_map<std::string, std::string> {
    [[nodiscard]] std::string ToString();
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_HTTP_OPTIONS_H
