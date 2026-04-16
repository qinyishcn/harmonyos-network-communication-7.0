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

#ifndef REMOTE_COMMUNICATION_NAPI_PARSER_H
#define REMOTE_COMMUNICATION_NAPI_PARSER_H

#include <cstdint>
#include <memory>
#include <string>

#include "fetch_context.h"
#include "rcp/error.h"
#include "rcp/http_options.h"
#include "rcp/interceptor.h"
#include "rcp/request.h"
#include "rcp/response.h"
#include "rcp/session.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr const char *const RCP_MULTIPART_FORM = "RCP_CLASS_MultipartForm";
static constexpr const char *const RCP_FORM = "RCP_CLASS_Form";
static constexpr const char *const RCP_RESPONSE = "RCP_CLASS_HttpResponse";
static constexpr const char *const RCP_REQUEST = "RCP_CLASS_Request";
static constexpr const char *const RCP_HTTP_SESSION = "RCP_CLASS_HttpSession";
static constexpr const char *const RCP_CLASS_NAME_PREFIX = "RCP_CLASS_";

template <typename CppClass> struct TsToCppNapiParser {
    explicit TsToCppNapiParser(CppClass &cppObject) : cppObject(cppObject) {}
    virtual uint32_t Parse(napi_env env, napi_value arg) = 0;
    virtual ~TsToCppNapiParser() = default;
    CppClass &cppObject;
};

struct FetchContextNapiParser : TsToCppNapiParser<std::shared_ptr<FetchContext>> {
    explicit FetchContextNapiParser(std::shared_ptr<FetchContext> &context)
        : TsToCppNapiParser<std::shared_ptr<FetchContext>>(context)
    {
    }
    [[nodiscard]] uint32_t Parse(napi_env env, napi_value arg) override;
    ~FetchContextNapiParser() override = default;
};

struct SessionConfigurationNapiParser : TsToCppNapiParser<SessionConfiguration> {
    explicit SessionConfigurationNapiParser(SessionConfiguration &configuration)
        : TsToCppNapiParser<SessionConfiguration>(configuration)
    {
    }
    [[nodiscard]] uint32_t Parse(napi_env env, napi_value arg) override;
    ~SessionConfigurationNapiParser() override = default;
};

template <typename T> struct CppToTsNapiParser {
    explicit CppToTsNapiParser(T &t) : cppObject(t) {}
    virtual uint32_t Parse(napi_env env, napi_value &result) = 0;
    virtual ~CppToTsNapiParser() = default;
    const T &cppObject;
};

struct ResponseNapiParser : CppToTsNapiParser<std::shared_ptr<Response>> {
    explicit ResponseNapiParser(std::shared_ptr<Response> &response)
        : CppToTsNapiParser<std::shared_ptr<Response>>(response)
    {
    }
    [[nodiscard]] uint32_t Parse(napi_env env, napi_value &result) override;
    ~ResponseNapiParser() override = default;
};

std::shared_ptr<Headers> ParseNapiHeaders(napi_env env, napi_value arg, bool allowEmpty,
                                          uint32_t *parseStatus = nullptr);
std::string ParseNapiUrl(napi_env env, napi_value arg, bool allowUndefined, Error *parseStatus);
napi_value CreateNapiRcpError(napi_env env, uint32_t errorCode, const std::string &errorMessage,
                              const std::string &details = {});
napi_value ThrowNapiError(napi_env env, Error error, const std::string &details = {});
napi_value MakeResponseCookies(napi_env env, const std::list<ResponseCookies> &cookies);
napi_value CreateChallengeObject(napi_env env, const std::unordered_map<std::string, std::string>& info);
napi_value NapiAuthChallengeInfo(napi_env env, std::vector<std::unordered_map<std::string, std::string>>& challenges);

void GetResponseCookiesFromValue(napi_env env, napi_value cookiesListNapi, std::list<ResponseCookies> &cookies);
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_NAPI_PARSER_H */
