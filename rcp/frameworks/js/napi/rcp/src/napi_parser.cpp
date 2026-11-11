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

#include "napi_parser.h"
#include "js_native_api_types.h"
#include "napi_callback_parser.h"
#include "napi_manager.h"
#include "napi_utils.h"
#include "rcp_native_log.h"
#include "rcp_error_utils.h"
#include "rcp/connection_configuration.h"
#include "rcp/http_options.h"
#include <cstdint>
#include <memory>
#include <string>

#define SET_STR_FROM_VALUE(setter, strNapi, allowEmpty)               \
    do {                                                              \
        auto str = NapiUtils::GetStringFromValueUtf8(env, (strNapi)); \
        if ((allowEmpty) || !str.empty()) {                           \
            (setter)(str);                                            \
        }                                                             \
    } while (0)

#define SET_STR_FROM_PROPERTY(setter, valueNapi, name)                         \
    do {                                                                       \
        auto str = NapiUtils::GetStringPropertyUtf8(env, (valueNapi), (name)); \
        if (!str.empty()) {                                                    \
            (setter)(str);                                                     \
        }                                                                      \
    } while (0)

#define SET_RESPONSE_COOKIE_FIELD(fieldName)                                                     \
    do {                                                                                         \
        if (!cookie.fieldName.empty()) {                                                         \
            NapiUtils::SetStringPropertyUtf8(env, cookieItemNapi, #fieldName, cookie.fieldName); \
        }                                                                                        \
    } while (0)

#define SET_RESPONSE_COOKIE_STR_FIELD()      \
    do {                                     \
        SET_RESPONSE_COOKIE_FIELD(name);     \
        SET_RESPONSE_COOKIE_FIELD(value);    \
        SET_RESPONSE_COOKIE_FIELD(domain);   \
        SET_RESPONSE_COOKIE_FIELD(path);     \
        SET_RESPONSE_COOKIE_FIELD(expires);  \
        SET_RESPONSE_COOKIE_FIELD(sameSite); \
    } while (0)

#define SET_INT32_FROM_PROPERTY(setter, valueNapi, name)                      \
    do {                                                                      \
        auto numNapi = NapiUtils::GetNamedProperty(env, (valueNapi), (name)); \
        if (NapiUtils::GetValueType(env, numNapi) == napi_number) {           \
            auto num = NapiUtils::GetInt32FromValue(env, numNapi);            \
            (setter)(num);                                                    \
        }                                                                     \
    } while (0)

#define SET_INT64_FROM_PROPERTY(setter, valueNapi, name)                      \
    do {                                                                      \
        auto numNapi = NapiUtils::GetNamedProperty(env, (valueNapi), (name)); \
        if (NapiUtils::GetValueType(env, numNapi) == napi_number) {           \
            auto num = NapiUtils::GetInt64FromNumberValue(env, numNapi);      \
            (setter)(num);                                                    \
        }                                                                     \
    } while (0)

#define SET_INFO_EVENTS_TO_COLLECT(handle, name) \
    (handle).name = NapiUtils::GetBooleanProperty(env, infoToCollectNapi, #name)

#define DEFINE_CLASS_PTR_NAPI_PARSER(className, parserName)                                                   \
    struct parserName : TsToCppNapiParserForFetchContext<std::shared_ptr<className>> {                        \
        explicit parserName(std::shared_ptr<className> &t, std::shared_ptr<FetchContext> &context)            \
            : TsToCppNapiParserForFetchContext<std::shared_ptr<className>>(t, context)                        \
        {                                                                                                     \
        }                                                                                                     \
        uint32_t Parse(napi_env env, napi_value arg) override;                                                \
        ~parserName() override = default;                                                                     \
    }

#define DEFINE_CLASS_NAPI_PARSER(className, parserName)                                       \
    struct parserName : public TsToCppNapiParserForFetchContext<className> {                  \
        explicit parserName(className &t, std::shared_ptr<FetchContext> &context)             \
            : TsToCppNapiParserForFetchContext<className>(t, context)                         \
        {                                                                                     \
        }                                                                                     \
        uint32_t Parse(napi_env env, napi_value arg) override;                                \
        ~parserName() override = default;                                                     \
    }

#define DEFINE_CLASS_NAPI_PARSER_RENAME(className, parserName)                             \
    struct parserName : public TsToCppNapiParserForFetchContext<className> {               \
        explicit parserName(className &t, std::shared_ptr<FetchContext> &context)          \
            : TsToCppNapiParserForFetchContext<className>(t, context)                      \
        {                                                                                  \
        }                                                                                  \
        uint32_t Parse(napi_env env, napi_value arg) override;                             \
        ~parserName() override = default;                                                  \
    }

#define ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, napiValue, propertyName, parserName, cppFiled) \
    do {                                                                                   \
        auto property = NapiUtils::GetNamedProperty((env), (napiValue), (propertyName));   \
        auto ret = parserName(cppFiled, cppObject).Parse((env), property);                 \
        if (ret != 0) {                                                                    \
            return ret;                                                                    \
        }                                                                                  \
    } while (0)

#define PARSE_TO_CPP_CALL_WRAPPER(env, napiValue, propertyName, parserName, cppFiled)    \
    do {                                                                                 \
        auto property = NapiUtils::GetNamedProperty((env), (napiValue), (propertyName)); \
        auto ret = parserName(cppFiled, fetchContext).Parse((env), property);            \
        if (ret != 0) {                                                                  \
            return ret;                                                                  \
        }                                                                                \
    } while (0)

#define PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, napiValue, parserName, cppFiled) \
    do {                                                                        \
        auto ret = parserName(cppFiled, fetchContext).Parse((env), napiValue);  \
        if (ret != 0) {                                                         \
            return ret;                                                         \
        }                                                                       \
    } while (0)

#define SET_RESPONSE_HANDLER_FOR_FIELD(name, maker, fieldName)                              \
    do {                                                                                    \
        auto funcNapi = NapiUtils::GetNamedProperty(env, httpEventsHandlerNapi, fieldName); \
        if (NapiUtils::GetValueType(env, funcNapi) == napi_function) {                      \
            auto ref = NapiUtils::CreateReference(env, funcNapi);                           \
            cppObject.httpEventsHandler.name = maker(env, ref, fetchContext->fetchId);      \
            fetchContext->callbackRef.emplace_back(ref);                                    \
        }                                                                                   \
    } while (0)

#define SET_RESPONSE_HANDLER(name, maker) SET_RESPONSE_HANDLER_FOR_FIELD(name, maker, #name)

namespace OHOS::NetStackExt::Rcp {
template <typename CppClass> struct TsToCppNapiParserForFetchContext : TsToCppNapiParser<CppClass> {
    explicit TsToCppNapiParserForFetchContext(CppClass &cppObject, std::shared_ptr<FetchContext> &fetchContext)
        : TsToCppNapiParser<CppClass>(cppObject), fetchContext(fetchContext)
    {
    }
    ~TsToCppNapiParserForFetchContext() override = default;
    std::shared_ptr<FetchContext> &fetchContext;
};

DEFINE_CLASS_NAPI_PARSER(Url, UrlNapiParser);
DEFINE_CLASS_NAPI_PARSER(TlsOption, TlsOptionNapiParser);
DEFINE_CLASS_NAPI_PARSER(MultipartFormFieldValue, MultipartFormFieldValueNapiParser);
DEFINE_CLASS_NAPI_PARSER(RequestCookies, RequestCookiesNapiParser);
DEFINE_CLASS_NAPI_PARSER(Configuration, ConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(TransferConfiguration, TransferConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(TracingConfiguration, TracingConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(ProxyConfiguration, ProxyConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(DnsConfiguration, DnsConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(SecurityConfiguration, SecurityConfigurationNapiParser);
DEFINE_CLASS_NAPI_PARSER(TransferRange, TransferRangeNapiParser);
DEFINE_CLASS_NAPI_PARSER(PausePolicy, PausePolicyNapiParser);
DEFINE_CLASS_NAPI_PARSER(Timeout, TimeoutNapiParser);
DEFINE_CLASS_NAPI_PARSER(WebProxy, WebProxyNapiParser);
DEFINE_CLASS_NAPI_PARSER(ProxyType, ProxyTypeNapiParser);
DEFINE_CLASS_NAPI_PARSER(FormFieldFileValue, FormFieldFileValueNapiParser);
DEFINE_CLASS_NAPI_PARSER(FileContent, FileContentNapiParser);
DEFINE_CLASS_NAPI_PARSER(AuthenticationType, AuthenticationTypeNapiParser);
DEFINE_CLASS_NAPI_PARSER(Credential, CredentialNapiParser);
DEFINE_CLASS_NAPI_PARSER(ServerAuthentication, ServerAuthenticationNapiParser);
DEFINE_CLASS_NAPI_PARSER(CertificateAuthority, CertificateAuthorityNapiParser);
DEFINE_CLASS_NAPI_PARSER(ClientCertificate, ClientCertificateNapiParser);
DEFINE_CLASS_NAPI_PARSER(DnsOverHttps, DnsOverHttpsNapiParser);
DEFINE_CLASS_NAPI_PARSER(Exclusions, ExclusionsNapiParser);
DEFINE_CLASS_NAPI_PARSER(ProxyTunnelMode, ProxyTunnelModeNapiParser);
DEFINE_CLASS_NAPI_PARSER(TcpConfiguration, TcpConfigurationNapiParser);

DEFINE_CLASS_PTR_NAPI_PARSER(Headers, HeadersNapiParser);
DEFINE_CLASS_PTR_NAPI_PARSER(RequestContent, RequestContentNapiParser);
DEFINE_CLASS_PTR_NAPI_PARSER(Form, FormNapiParser);
DEFINE_CLASS_PTR_NAPI_PARSER(MultipartForm, MultipartFormNapiParser);
DEFINE_CLASS_PTR_NAPI_PARSER(DnsRule, DnsRuleNapiParser);

using ContentString = std::shared_ptr<std::string>;
DEFINE_CLASS_NAPI_PARSER_RENAME(ContentString, ContentStringNapiParser);
using ContentArrayBuffer = std::shared_ptr<std::string>;
DEFINE_CLASS_NAPI_PARSER_RENAME(ContentArrayBuffer, ContentArrayBufferNapiParser);
using ContentJson = std::shared_ptr<std::string>;
DEFINE_CLASS_NAPI_PARSER_RENAME(ContentJson, ContentJsonNapiParser);
using Method = std::string;
DEFINE_CLASS_NAPI_PARSER_RENAME(Method, MethodNapiParser);
using BaseAddressUrl = std::optional<Url>;
DEFINE_CLASS_NAPI_PARSER_RENAME(BaseAddressUrl, BaseAddressUrlNapiParser);
using SessionRequestCookies = std::optional<RequestCookies>;
DEFINE_CLASS_NAPI_PARSER_RENAME(SessionRequestCookies, SessionRequestCookiesNapiParser);
using CertificatePinningArray = std::vector<CertificatePinning>;
DEFINE_CLASS_NAPI_PARSER_RENAME(CertificatePinningArray, CertificatePinningArrayNapiParser);
using TlsRange = std::optional<TlsVersionRangeOptions>;
DEFINE_CLASS_NAPI_PARSER_RENAME(TlsRange, TlsRangeNapiParser);
using CertificateDecompressSet = std::set<CertificateDecompress>;
DEFINE_CLASS_NAPI_PARSER_RENAME(CertificateDecompressSet, CertificateDecompressSetNapiParser);

struct ConnectionConfigurationNapiParser : TsToCppNapiParser<ConnectionConfiguration> {
    explicit ConnectionConfigurationNapiParser(ConnectionConfiguration &configuration)
        : TsToCppNapiParser<ConnectionConfiguration>(configuration)
    {
    }
    [[nodiscard]] uint32_t Parse(napi_env env, napi_value arg) override;
    ~ConnectionConfigurationNapiParser() override = default;
};

uint32_t FetchContextNapiParser::Parse(napi_env env, napi_value arg)
{
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "url", UrlNapiParser, cppObject->request->url_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "method", MethodNapiParser, cppObject->request->method_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "headers", HeadersNapiParser, cppObject->request->headers_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "content", RequestContentNapiParser, cppObject->request->content_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "cookies", RequestCookiesNapiParser, cppObject->request->cookies_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "transferRange", TransferRangeNapiParser,
                                   cppObject->request->transferRange_);
    ROOT_PARSE_TO_CPP_CALL_WRAPPER(env, arg, "configuration", ConfigurationNapiParser,
                                   cppObject->request->configuration_);
    auto connectOnlyNapi = NapiUtils::GetNamedProperty(env, arg, "connectOnly");
    if (NapiUtils::GetValueType(env, connectOnlyNapi) == napi_boolean) {
        cppObject->request->SetConnectOnly(NapiUtils::GetBooleanFromValue(env, connectOnlyNapi));
    }
    return 0;
}

std::string ParseNapiUrl(napi_env env, napi_value arg, bool allowUndefined, Error *parseStatus)
{
    auto napiType = NapiUtils::GetValueType(env, arg);
    if (napiType == napi_undefined) {
        *parseStatus = allowUndefined ? static_cast<Error>(0) : Error::Parameter;
        return "";
    }

    if (napiType == napi_string) {
        *parseStatus = static_cast<Error>(0);
        return NapiUtils::GetStringFromValueUtf8(env, arg);
    }

    *parseStatus = Error::Parameter;
    if (napiType != napi_object) {
        return {};
    }

    auto toStringFuncNapi = NapiUtils::GetNamedProperty(env, arg, "toString");
    if (NapiUtils::GetValueType(env, toStringFuncNapi) != napi_function) {
        return {};
    }

    auto urlStrNapi = NapiUtils::CallFunction(env, arg, toStringFuncNapi, 0, nullptr);
    auto urlStr = NapiUtils::GetStringFromValueUtf8(env, urlStrNapi);
    if (urlStr.empty()) {
        return {};
    }
    *parseStatus = static_cast<Error>(0);
    return urlStr;
}

uint32_t UrlNapiParser::Parse(napi_env env, napi_value arg)
{
    Error parseStatus;
    cppObject = ParseNapiUrl(env, arg, false, &parseStatus);
    return parseStatus;
}

uint32_t MethodNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0; // use "GET"
    }
    auto method = NapiUtils::GetStringFromValueUtf8(env, arg);
    cppObject = method;
    return 0;
}

napi_value CreateNapiRcpError(napi_env env, uint32_t errorCode, const std::string &errorMessage,
                              const std::string &details)
{
    napi_value napiError = nullptr;
    auto napiErrorCode = NapiUtils::CreateStringUtf8(env, std::to_string(errorCode));
    auto napiErrorMessage = NapiUtils::CreateStringUtf8(env, details.empty() ? errorMessage : details);
    if (napi_create_error(env, napiErrorCode, napiErrorMessage, &napiError) != napi_ok) {
        RCP_LOGE("Failed to create napi error");
        return NapiUtils::GetUndefined(env);
    }

    NapiUtils::SetNamedProperty(env, napiError, "code", NapiUtils::CreateUint32(env, errorCode));
    NapiUtils::SetNamedProperty(env, napiError, "data", NapiUtils::CreateStringUtf8(env, errorMessage));

    return napiError;
}

napi_value ThrowNapiError(napi_env env, Error error, const std::string &details)
{
    auto napiError = CreateNapiRcpError(env, error, CommonUtils::GetStringifiedRcpError(error), details);
    napi_throw(env, napiError);
    return NapiUtils::GetUndefined(env);
}

std::shared_ptr<Headers> ParseNapiHeaders(napi_env env, napi_value arg, bool allowEmpty, uint32_t *parseStatus)
{
    if (parseStatus) {
        *parseStatus = 0;
    }
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return nullptr;
    }
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        if (parseStatus) {
            *parseStatus = Error::Parameter;
        }
        return nullptr;
    }
    auto headers = std::make_shared<Headers>();
    auto names = NapiUtils::GetPropertyNames(env, arg);
    for (const auto &name : names) {
        auto setter = [&headers, &name](const std::string &s) { headers->operator[](name).emplace_back(s); };
        auto headerValueNapi = NapiUtils::GetNamedProperty(env, arg, name);
        if (NapiUtils::IsArray(env, headerValueNapi)) {
            auto length = NapiUtils::GetArrayLength(env, headerValueNapi);
            for (uint32_t i = 0; i < length; ++i) {
                auto headerValueNapiElem = NapiUtils::GetArrayElement(env, headerValueNapi, i);
                SET_STR_FROM_VALUE(setter, headerValueNapiElem, allowEmpty);
            }
        } else {
            SET_STR_FROM_VALUE(setter, headerValueNapi, allowEmpty);
        }
    }

    return headers;
}

uint32_t HeadersNapiParser::Parse(napi_env env, napi_value arg)
{
    uint32_t result;
    cppObject = ParseNapiHeaders(env, arg, false, &result);
    if (!cppObject) {
        return result;
    }
    return 0;
}

static FormFieldValue GetSimpleValueFromNapi(napi_env env, napi_value simpleValueNapi)
{
    FormFieldValue simpleValue;
    switch (NapiUtils::GetValueType(env, simpleValueNapi)) {
        case napi_boolean:
            simpleValue.SetBool(NapiUtils::GetBooleanFromValue(env, simpleValueNapi));
            break;
        case napi_number:
            simpleValue.SetInt32(NapiUtils::GetInt32FromValue(env, simpleValueNapi));
            break;
        case napi_string:
            // the caller set it to "" is OK
            simpleValue.SetString(NapiUtils::GetStringFromValueUtf8(env, simpleValueNapi));
            break;
        case napi_bigint:
            simpleValue.SetInt64(NapiUtils::GetInt64FromValue(env, simpleValueNapi));
            break;
        default:
            break;
    }
    return simpleValue;
}

static void SetFormArray(napi_env env, napi_value simpleValueNapi, const std::string &name,
                         const std::shared_ptr<Form> &cppObject)
{
    auto length = NapiUtils::GetArrayLength(env, simpleValueNapi);
    for (uint32_t i = 0; i < length; ++i) {
        auto simpleValueNapiElem = NapiUtils::GetArrayElement(env, simpleValueNapi, i);
        FormFieldValue simpleValue = GetSimpleValueFromNapi(env, simpleValueNapiElem);
        if (simpleValue.has_value()) {
            // use operator[] to generate vector
            cppObject->fields[name].emplace_back(simpleValue);
        }
    }
}

void ParseFormKeys(napi_env env, std::optional<std::vector<std::string>> &keys, napi_value napiKeys, uint32_t arrayLen)
{
    keys.emplace(std::vector<std::string>());
    for (uint32_t i = 0; i < arrayLen; i++) {
        auto element = NapiUtils::GetArrayElement(env, napiKeys, i);
        if (NapiUtils::GetValueType(env, element) == napi_string) {
            keys->emplace_back(NapiUtils::GetStringFromValueUtf8(env, element));
        }
    }
}

uint32_t FormNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see RequestContentNapiParser
    auto formNapi = arg;
    napi_value napiKeys = NapiUtils::GetNamedProperty(env, formNapi, "keys");
    if (NapiUtils::IsArray(env, napiKeys)) {
        auto length = NapiUtils::GetArrayLength(env, napiKeys);
        if (length != 0) {
            ParseFormKeys(env, cppObject->keys, napiKeys, length);
        }
    }

    auto fields = NapiUtils::GetNamedProperty(env, formNapi, "fields");
    auto names = NapiUtils::GetPropertyNames(env, fields);
    for (const auto &name : names) {
        auto simpleValueNapi = NapiUtils::GetNamedProperty(env, fields, name);
        if (NapiUtils::IsArray(env, simpleValueNapi)) {
            SetFormArray(env, simpleValueNapi, name, cppObject);
        } else {
            FormFieldValue simpleValue = GetSimpleValueFromNapi(env, simpleValueNapi);
            if (simpleValue.has_value()) {
                // use operator[] to generate vector
                cppObject->fields[name].emplace_back(simpleValue);
            }
        }
    }
    return 0;
}

uint32_t FormFieldFileValueNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see SetComplexValue
    auto complexValueNapi = arg;
    auto &fileValue = cppObject;
    fileValue.contentOrPath = std::make_shared<ContentOrPathOrGetDataCallback>();
    auto contentTypeSetter = [&fileValue](const std::string &contentType) { fileValue.contentType = contentType; };
    auto remoteFileNameSetter = [&fileValue](const std::string &remoteFileName) {
        fileValue.remoteFileName = remoteFileName;
    };
    SET_STR_FROM_PROPERTY(contentTypeSetter, complexValueNapi, "contentType");
    SET_STR_FROM_PROPERTY(remoteFileNameSetter, complexValueNapi, "remoteFileName");
    auto contentNapi = NapiUtils::GetNamedProperty(env, complexValueNapi, "contentOrPath");
    if (NapiUtils::GetValueType(env, contentNapi) == napi_string) {
        // content = "" has no meanings
        SET_STR_FROM_VALUE(fileValue.contentOrPath->SetPath, contentNapi, false);
    } else if (NapiUtils::GetValueType(env, contentNapi) == napi_object) {
        FileContent content;
        PARSE_TO_CPP_CALL_WRAPPER(env, contentNapi, "content", FileContentNapiParser, content);
        if (content && !content->empty()) {
            fileValue.contentOrPath->SetFileContent(content);
        }
    } else if (NapiUtils::GetValueType(env, contentNapi) == napi_function) {
        auto ref = NapiUtils::CreateReference(env, contentNapi);
        auto callback = MakeGetDataCallback(env, ref, fetchContext->fetchId);
        if (callback) {
            fileValue.contentOrPath->SetGetDataExtCallback(callback);
            fetchContext->callbackRef.emplace_back(ref);
        }
    }
    return 0;
}

static uint32_t SetComplexValue(napi_env env, napi_value complexValueNapi,
                                std::vector<MultipartFormFieldValue> &formFieldValues,
                                std::shared_ptr<FetchContext> &fetchContext)
{
    FormFieldValue simpleValue = GetSimpleValueFromNapi(env, complexValueNapi);
    if (simpleValue.has_value()) {
        MultipartFormFieldValue value;
        value.SetFormFieldSimpleValue(simpleValue);
        formFieldValues.emplace_back(value);
        return 0;
    }

    FormFieldFileValue fileValue;
    if (NapiUtils::GetValueType(env, complexValueNapi) == napi_object) {
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, complexValueNapi, FormFieldFileValueNapiParser, fileValue);
        if (fileValue.contentOrPath && fileValue.contentOrPath->has_value()) {
            // if contentOrPath is a function napi_callback_parser will parse it
            MultipartFormFieldValue value;
            value.SetFormFieldFileValue(fileValue);
            formFieldValues.emplace_back(value);
        }
        return 0;
    }
    return Error::Parameter;
}

static uint32_t SetComplexValueArray(napi_env env, napi_value complexValueNapi,
                                     std::vector<MultipartFormFieldValue> &formFieldValues,
                                     std::shared_ptr<FetchContext> &fetchContext)
{
    auto length = NapiUtils::GetArrayLength(env, complexValueNapi);
    for (uint32_t i = 0; i < length; ++i) {
        auto complexValueNapiElem = NapiUtils::GetArrayElement(env, complexValueNapi, i);
        auto ret = SetComplexValue(env, complexValueNapiElem, formFieldValues, fetchContext);
        if (ret != 0) {
            return ret;
        }
    }
    return 0;
}

uint32_t MultipartFormNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see RequestContentNapiParser
    auto contentNapi = arg;
    auto multipartForm = std::make_shared<MultipartForm>();
    auto boundaryNapi = NapiUtils::GetStringPropertyUtf8(env, contentNapi, "boundary");
    if (!boundaryNapi.empty()) {
        multipartForm->boundary = boundaryNapi;
    }
    napi_value napiKeys = NapiUtils::GetNamedProperty(env, contentNapi, "keys");
    if (NapiUtils::IsArray(env, napiKeys)) {
        auto length = NapiUtils::GetArrayLength(env, napiKeys);
        if (length != 0) {
            ParseFormKeys(env, multipartForm->keys, napiKeys, length);
        }
    }

    auto fields = NapiUtils::GetNamedProperty(env, contentNapi, "fields");
    auto names = NapiUtils::GetPropertyNames(env, fields);
    for (const auto &name : names) {
        auto complexValueNapi = NapiUtils::GetNamedProperty(env, fields, name);
        if (NapiUtils::InstanceOfFromName(env, complexValueNapi, RCP_MULTIPART_FORM)) {
            // This can not happen for now.
            continue;
        }

        std::vector<MultipartFormFieldValue> formFieldValues;
        if (NapiUtils::IsArray(env, complexValueNapi)) {
            auto ret = SetComplexValueArray(env, complexValueNapi, formFieldValues, fetchContext);
            if (ret != 0) {
                return ret;
            }
        } else {
            auto ret = SetComplexValue(env, complexValueNapi, formFieldValues, fetchContext);
            if (ret != 0) {
                return ret;
            }
        }
        if (!formFieldValues.empty()) {
            multipartForm->fields.emplace(name, formFieldValues);
        }
    }
    if (!multipartForm->fields.empty()) {
        cppObject = multipartForm;
    }
    return 0;
}

uint32_t RequestContentNapiParser::Parse(napi_env env, napi_value contentNapi)
{
    if (NapiUtils::GetValueType(env, contentNapi) == napi_undefined) {
        return 0; // no content, it is ok
    }
    auto content = std::make_shared<RequestContent>();
    if (NapiUtils::InstanceOfFromName(env, contentNapi, RCP_FORM)) {
        auto form = std::make_shared<Form>();
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, contentNapi, FormNapiParser, form);
        if (!form->fields.empty()) {
            content->SetForm(form);
            cppObject = content;
        }
        return 0;
    }
    if (NapiUtils::InstanceOfFromName(env, contentNapi, RCP_MULTIPART_FORM)) {
        std::shared_ptr<MultipartForm> multipartForm = std::make_shared<MultipartForm>();
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, contentNapi, MultipartFormNapiParser, multipartForm);
        if (!multipartForm->fields.empty()) {
            content->SetMultipartForm(multipartForm);
            cppObject = content;
        }
        return 0;
    }
    if (NapiUtils::GetValueType(env, contentNapi) == napi_function) {
        auto ref = NapiUtils::CreateReference(env, contentNapi);
        auto callback = MakeGetDataCallback(env, ref, fetchContext->fetchId);
        if (callback) {
            content->SetGetDataExtCallback(callback);
            cppObject = content;
            fetchContext->callbackRef.emplace_back(ref);
        }
        return 0;
    }
    auto str = std::make_shared<std::string>();
    if (NapiUtils::GetValueType(env, contentNapi) == napi_string) {
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, contentNapi, ContentStringNapiParser, str);
    } else if (NapiUtils::ValueIsArrayBuffer(env, contentNapi)) {
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, contentNapi, ContentArrayBufferNapiParser, str);
    } else if (NapiUtils::GetValueType(env, contentNapi) == napi_object) {
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, contentNapi, ContentJsonNapiParser, str);
    }
    if (str) {
        content->SetString(str);
        cppObject = content;
        return 0;
    }
    // undefined | string | ArrayBuffer | object | Form | MultipartForm | GetDataCallback
    return Error::Parameter;
}

uint32_t ConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "transfer", TransferConfigurationNapiParser, cppObject.transferConfiguration);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "tracing", TracingConfigurationNapiParser, cppObject.tracingConfiguration);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "proxy", ProxyConfigurationNapiParser, cppObject.proxyConfiguration);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "dns", DnsConfigurationNapiParser, cppObject.dnsConfiguration);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "security", SecurityConfigurationNapiParser, cppObject.securityConfiguration);
    return 0;
}

void SetConnectionReusePolicy(napi_env env, napi_value arg, TransferConfiguration& cppObject)
{
    auto connectionReusePolicy = NapiUtils::GetStringPropertyUtf8(env, arg, "connectionReusePolicy");
    if (connectionReusePolicy == "balanced") {
        cppObject.connectionReusePolicy = ConnectionReusePolicy::BALANCED;
    } else if (connectionReusePolicy == "forbidden") {
        cppObject.connectionReusePolicy = ConnectionReusePolicy::FORBIDDEN;
    } else if (connectionReusePolicy == "naive") {
        cppObject.connectionReusePolicy = ConnectionReusePolicy::NAIVE;
    }
}

void SetHttpVersionToSelect(napi_env env, napi_value arg, TransferConfiguration &cppObject)
{
    auto httpVersionToSelect = NapiUtils::GetNamedProperty(env, arg, "httpVersionToSelect");
    if (NapiUtils::GetValueType(env, httpVersionToSelect) == napi_string) {
        auto httpVersionToSelectValue = NapiUtils::GetStringFromValueUtf8(env, httpVersionToSelect);
        if (httpVersionToSelectValue.empty()) {
            return;
        }
        if (httpVersionToSelectValue == "1.0") {
            cppObject.httpVersionToSelect = HttpVersionToSelect::HTTP1_0;
        } else if (httpVersionToSelectValue == "1.1") {
            cppObject.httpVersionToSelect = HttpVersionToSelect::HTTP1_1;
        } else if (httpVersionToSelectValue == "2") {
            cppObject.httpVersionToSelect = HttpVersionToSelect::HTTP2;
        } else if (httpVersionToSelectValue == "3") {
            cppObject.httpVersionToSelect = HttpVersionToSelect::HTTP3;
        } else {
            cppObject.httpVersionToSelect = HttpVersionToSelect::AUTO;
        }
    }
}
uint32_t TransferConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "timeout", TimeoutNapiParser, cppObject.timeout);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "pausePolicy", PausePolicyNapiParser, cppObject.pausePolicy);

    auto &transferConfiguration = cppObject;
    auto autoRedirectNapi = NapiUtils::GetNamedProperty(env, arg, "autoRedirect");
    if (NapiUtils::GetValueType(env, autoRedirectNapi) == napi_boolean) {
        // autoRedirect need to be true by default
        transferConfiguration.autoRedirect = NapiUtils::GetBooleanFromValue(env, autoRedirectNapi);
    }

    auto maxAutoRedirectsNapi = NapiUtils::GetNamedProperty(env, arg, "maxAutoRedirects");
    if (NapiUtils::GetValueType(env, maxAutoRedirectsNapi) == napi_number) {
        transferConfiguration.maxAutoRedirects = NapiUtils::GetUint32FromValue(env, maxAutoRedirectsNapi);
    }

    cppObject.assumesHTTP3Capable = NapiUtils::GetBooleanProperty(env, arg, "assumesHTTP3Capable");
    auto pathPreference = NapiUtils::GetStringPropertyUtf8(env, arg, "pathPreference");
    if (pathPreference == "auto") {
        cppObject.pathPreference = PathPreference::AUTO;
    } else if (pathPreference == "wifi") {
        cppObject.pathPreference = PathPreference::WIFI;
    } else if (pathPreference == "cellular") {
        cppObject.pathPreference = PathPreference::CELLULAR;
    }

    auto setDefaultHTTPHeadersNapi = NapiUtils::GetNamedProperty(env, arg, "setDefaultHTTPHeaders");
    if (NapiUtils::GetValueType(env, setDefaultHTTPHeadersNapi) == napi_boolean) {
        transferConfiguration.setDefaultHTTPHeaders = NapiUtils::GetBooleanFromValue(env, setDefaultHTTPHeadersNapi);
    }

    SetConnectionReusePolicy(env, arg, cppObject);

    SetHttpVersionToSelect(env, arg, cppObject);
    // Here emplace some default value to TcpConfiguration
    // When value is -1, they would not be set to kernel
    TcpConfiguration tcp{
        .keepIdle = -1,
        .keepCnt = -1,
        .keepInterval = -1,
        .userTimeout = -1,
    };
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "tcp", TcpConfigurationNapiParser, tcp);
    if (tcp.userTimeout == -1) {
        // Here to set default userTimeout with transferMs value.
        // This means if a request did not receive any packet, reset the connection.
        static constexpr int maxUserTimeoutMs = 3600000;
        if (cppObject.timeout.transferMs >= maxUserTimeoutMs) {
            tcp.userTimeout = maxUserTimeoutMs;
        } else if (cppObject.timeout.transferMs > 0) {
            tcp.userTimeout = static_cast<int>(cppObject.timeout.transferMs);
        }
    }
    cppObject.tcpConfiguration.emplace(tcp);
    auto throwCellularErrorValueNapi = NapiUtils::GetNamedProperty(env, arg, "throwErrorWhenEnableCellularFailed");
    if (NapiUtils::GetValueType(env, throwCellularErrorValueNapi) == napi_boolean) {
        transferConfiguration.throwErrorWhenEnableCellularFailed =
            NapiUtils::GetBooleanFromValue(env, throwCellularErrorValueNapi);
    }

    return 0;
}

uint32_t TcpConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0;
    }

    auto &tcp = cppObject;
    auto tcpNapi = arg;

    auto keepIdleSecNapi = NapiUtils::GetNamedProperty(env, tcpNapi, "keepIdleSec");
    if (NapiUtils::GetValueType(env, keepIdleSecNapi) == napi_number) {
        tcp.keepIdle = NapiUtils::GetInt32FromValue(env, keepIdleSecNapi);
    }

    auto userTimeoutMsNapi = NapiUtils::GetNamedProperty(env, tcpNapi, "userTimeoutMs");
    if (NapiUtils::GetValueType(env, userTimeoutMsNapi) == napi_number) {
        tcp.userTimeout = NapiUtils::GetInt32FromValue(env, userTimeoutMsNapi);
    }

    auto keepCntNapi = NapiUtils::GetNamedProperty(env, tcpNapi, "keepCnt");
    if (NapiUtils::GetValueType(env, keepCntNapi) == napi_number) {
        tcp.keepCnt = NapiUtils::GetInt32FromValue(env, keepCntNapi);
    }

    auto keepIntervalSecNapi = NapiUtils::GetNamedProperty(env, tcpNapi, "keepIntervalSec");
    if (NapiUtils::GetValueType(env, keepIntervalSecNapi) == napi_number) {
        tcp.keepInterval = NapiUtils::GetInt32FromValue(env, keepIntervalSecNapi);
    }
    return 0;
}

uint32_t TimeoutNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0; // optional
    }

    auto connectMsSetter = [this](int32_t connectMs) {
        if (connectMs >= 0) {
            cppObject.connectMs = static_cast<int64_t>(connectMs);
        }
    };
    auto transferMsSetter = [this](int32_t transferMs) {
        if (transferMs >= 0) {
            cppObject.transferMs = static_cast<int64_t>(transferMs);
        }
    };
    auto inactivityMsSetter = [this](int32_t inactivityMs) {
        if (inactivityMs >= 0) {
            cppObject.inactivityMs.emplace(static_cast<int64_t>(inactivityMs));
        }
    };
    SET_INT32_FROM_PROPERTY(connectMsSetter, arg, "connectMs");
    SET_INT32_FROM_PROPERTY(transferMsSetter, arg, "transferMs");
    SET_INT32_FROM_PROPERTY(inactivityMsSetter, arg, "inactivityMs");
    return 0;
}

uint32_t PausePolicyNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0; // optional
    }

    auto sendingPolicyNapi = NapiUtils::GetNamedProperty(env, arg, "sending");
    if (NapiUtils::GetValueType(env, sendingPolicyNapi) == napi_object) {
        auto setter = [this](int32_t valueMs) { cppObject.sending.timeoutMs = valueMs; };
        SET_INT32_FROM_PROPERTY(setter, sendingPolicyNapi, "timeoutMs");
    }

    auto receivingPolicyNapi = NapiUtils::GetNamedProperty(env, arg, "receiving");
    if (NapiUtils::GetValueType(env, receivingPolicyNapi) == napi_object) {
        auto timeoutSetter = [this](int32_t valueMs) { cppObject.receiving.timeoutMs = valueMs; };
        auto sizeSetter = [this](int32_t sizeBytes) { cppObject.receiving.cacheSize = sizeBytes; };
        SET_INT32_FROM_PROPERTY(timeoutSetter, receivingPolicyNapi, "timeoutMs");
        SET_INT32_FROM_PROPERTY(sizeSetter, receivingPolicyNapi, "size");
    }

    return 0;
}

static void SetTransferConfigurationRangeValue(napi_env env, napi_value transferRangeNapi, TransferRange &transferRange)
{
    std::optional<int64_t> fromOption;
    std::optional<int64_t> toOption;
    auto setterFrom = [&fromOption](int64_t from) { fromOption = from; };
    auto setterTo = [&toOption](int64_t to) { toOption = to; };
    SET_INT64_FROM_PROPERTY(setterFrom, transferRangeNapi, "from");
    SET_INT64_FROM_PROPERTY(setterTo, transferRangeNapi, "to");
    TransferRangeItem range = {fromOption, toOption};
    transferRange.emplace_back(range);
}

uint32_t TransferRangeNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0; // optional
    }
    auto transferRangeNapi = arg;
    if (NapiUtils::IsArray(env, transferRangeNapi)) {
        auto length = NapiUtils::GetArrayLength(env, transferRangeNapi);
        for (uint32_t i = 0; i < length; ++i) {
            auto transferRangeNapiElem = NapiUtils::GetArrayElement(env, transferRangeNapi, i);
            SetTransferConfigurationRangeValue(env, transferRangeNapiElem, cppObject);
        }
    } else {
        SetTransferConfigurationRangeValue(env, transferRangeNapi, cppObject);
    }
    return 0;
}

uint32_t TracingConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    cppObject.verbose = NapiUtils::GetBooleanProperty(env, arg, "verbose");
    cppObject.plaintextInException = NapiUtils::GetBooleanProperty(env, arg, "plaintextInException");
    auto collectTimeInfoNapi = NapiUtils::GetNamedProperty(env, arg, "collectTimeInfo");
    if (NapiUtils::GetValueType(env, collectTimeInfoNapi) == napi_boolean) {
        cppObject.collectTimeInfo = NapiUtils::GetBooleanFromValue(env, collectTimeInfoNapi);
    }
    auto infoToCollectNapi = NapiUtils::GetNamedProperty(env, arg, "infoToCollect");
    if (NapiUtils::GetValueType(env, infoToCollectNapi) != napi_undefined) {
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, textual);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, incomingHeader);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, outgoingHeader);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, incomingData);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, outgoingData);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, incomingSslData);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, outgoingSslData);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, srcAddr);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, dstAddr);
        SET_INFO_EVENTS_TO_COLLECT(cppObject.infoToCollect, redirectCount);
    }

    auto httpEventsHandlerNapi = NapiUtils::GetNamedProperty(env, arg, "httpEventsHandler");
    if (NapiUtils::GetValueType(env, httpEventsHandlerNapi) == napi_undefined) {
        return 0;
    }
    SET_RESPONSE_HANDLER_FOR_FIELD(onDataReceiveExt, MakeOnDataReceiveCallback, "onDataReceive");
    SET_RESPONSE_HANDLER(onDownloadProgress, MakeOnProgressCallback);
    SET_RESPONSE_HANDLER(onUploadProgress, MakeOnProgressCallback);
    SET_RESPONSE_HANDLER(onHeaderReceive, MakeOnHeaderReceiveCallback);
    SET_RESPONSE_HANDLER(onDataEnd, MakeOnVoidCallback);
    SET_RESPONSE_HANDLER(onTimeInfo, MakeOnTimeInfoCallback);
    SET_RESPONSE_HANDLER(onStatusCodeReceive, MakeOnStatusCodeReceiveCallback);
    return 0;
}

uint32_t ProxyConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    auto valueType = NapiUtils::GetValueType(env, arg);
    if (valueType == napi_undefined) {
        return 0; // optional
    }

    if (valueType == napi_string) {
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, arg, ProxyTypeNapiParser, cppObject.proxyType);
        return 0;
    }

    if (valueType == napi_object) {
        cppObject.proxyType = ProxyType::CUSTOM;
        PARSE_TO_CPP_CALL_WRAPPER_NO_NAME(env, arg, WebProxyNapiParser, cppObject.customProxy);
        return 0;
    }
    return Error::Parameter;
}

uint32_t ProxyTypeNapiParser::Parse(napi_env env, napi_value arg)
{
    auto proxyType = ProxyType::SYSTEM;
    auto proxyTypeStr = NapiUtils::GetStringFromValueUtf8(env, arg);
    if (proxyTypeStr == "system") {
        proxyType = ProxyType::SYSTEM;
    } else if (proxyTypeStr == "no-proxy") {
        proxyType = ProxyType::NO_PROXY;
    } else {
        return Error::Parameter;
    }
    cppObject = proxyType;
    return 0;
}

uint32_t WebProxyNapiParser::Parse(napi_env env, napi_value arg)
{
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "url", UrlNapiParser, cppObject.url);
    if (cppObject.url.empty()) {
        return Error::Parameter;
    }
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "createTunnel", ProxyTunnelModeNapiParser, cppObject.createTunnel);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "exclusions", ExclusionsNapiParser, cppObject.exclusions);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "security", SecurityConfigurationNapiParser, cppObject.securityConfiguration);
    return 0;
}

uint32_t ProxyTunnelModeNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0; // optional
    }
    auto proxyTunnelMode = ProxyTunnelMode::AUTO;
    auto proxyTunnelModeStr = NapiUtils::GetStringFromValueUtf8(env, arg);
    if (proxyTunnelModeStr == "auto") {
        proxyTunnelMode = ProxyTunnelMode::AUTO;
    } else if (proxyTunnelModeStr == "always") {
        proxyTunnelMode = ProxyTunnelMode::ALWAYS;
    } else if (!proxyTunnelModeStr.empty()) {
        return Error::Parameter;
    }
    cppObject = proxyTunnelMode;
    return 0;
}

static void SetProxyExclusion(napi_env env, napi_value exclusionNapi, Exclusions &exclusions)
{
    if (NapiUtils::GetValueType(env, exclusionNapi) == napi_string) {
        auto setter = [&exclusions](const std::string &exclusion) {
            if (exclusion.empty()) {
                return;
            }
            if (exclusions.GetType() == typeid(UrlVec)) {
                auto vec = exclusions.ToUrlVec();
                vec.emplace_back(exclusion);
                exclusions.SetUrlVec(vec);
            } else {
                UrlVec vec;
                vec.emplace_back(exclusion);
                exclusions.SetUrlVec(vec);
            }
        };
        setter(NapiUtils::GetStringFromValueUtf8(env, exclusionNapi));
    }
}

uint32_t ExclusionsNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto exclusionNapi = arg;
    if (NapiUtils::IsArray(env, exclusionNapi)) {
        auto length = NapiUtils::GetArrayLength(env, exclusionNapi);
        for (uint32_t i = 0; i < length; ++i) {
            auto exclusionNapiElem = NapiUtils::GetArrayElement(env, exclusionNapi, i);
            SetProxyExclusion(env, exclusionNapiElem, cppObject);
        }
    } else if (NapiUtils::GetValueType(env, exclusionNapi) == napi_function) {
        auto ref = NapiUtils::CreateReference(env, exclusionNapi);
        auto callback = MakeExclusionFunction(env, ref, fetchContext->fetchId);
        if (callback) {
            cppObject.SetExclusionFunction(callback);
            fetchContext->callbackRef.emplace_back(ref);
        }
        // add empty function, need fetchContext to parse it
    } else {
        SetProxyExclusion(env, exclusionNapi, cppObject);
    }
    return 0;
}

uint32_t SecurityConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }

    auto remoteValidationNapi = NapiUtils::GetNamedProperty(env, arg, "remoteValidation");
    if (NapiUtils::GetValueType(env, remoteValidationNapi) == napi_function) {
        auto ref = NapiUtils::CreateReference(env, remoteValidationNapi);
        auto callback = MakeValidationCallback(env, ref, fetchContext->fetchId);
        if (callback) {
            cppObject.validationCallback = callback;
            fetchContext->callbackRef.emplace_back(ref);
        }
    } else if (NapiUtils::GetValueType(env, remoteValidationNapi) == napi_object) {
        PARSE_TO_CPP_CALL_WRAPPER(env, arg, "remoteValidation", CertificateAuthorityNapiParser,
                                  cppObject.certificateAuthority);
    } else if (NapiUtils::GetValueType(env, remoteValidationNapi) == napi_string) {
        auto remoteValidationMode = NapiUtils::GetStringFromValueUtf8(env, remoteValidationNapi);
        if (remoteValidationMode == "skip") {
            cppObject.skipCertificatesValidation = true;
        } else if (remoteValidationMode != "system") {
            return Error::Parameter;
        }
    }

    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "certificate", ClientCertificateNapiParser, cppObject.certificate);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "certificateEnc", ClientCertificateNapiParser, cppObject.certificateEnc);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "serverAuthentication", ServerAuthenticationNapiParser,
                              cppObject.serverAuthentication);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "tlsRange", TlsRangeNapiParser, cppObject.tlsRangeOptions);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "tlsOptions", TlsOptionNapiParser, cppObject.tlsOption);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "certificatePinning", CertificatePinningArrayNapiParser,
                              cppObject.certificatePinning);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "certificateDecompress", CertificateDecompressSetNapiParser,
                              cppObject.certificateDecompress);
    if (NapiUtils::HasNamedProperty(env, arg, "securityLayerType")) {
        auto securityLayerType =
            NapiUtils::GetStringFromValueUtf8(env, NapiUtils::GetNamedProperty(env, arg, "securityLayerType"));
        if (securityLayerType == "tlcp") {
            cppObject.securityLayerType = SecurityLayerType::TLCP;
        }
    }
    return 0;
}

void SetCertificatePinning(napi_env env, napi_value certificatePinningElem, CertificatePinningArray &certificatePinning)
{
    auto hashAlgorithmNapi = NapiUtils::GetNamedProperty(env, certificatePinningElem, "hashAlgorithm");
    if (NapiUtils::GetValueType(env, hashAlgorithmNapi) != napi_string) {
        return;
    }
    auto hashAlgorithmString = NapiUtils::GetStringFromValueUtf8(env, hashAlgorithmNapi);
    auto hashAlgorithm = GetHashAlgorithm(hashAlgorithmString);
    if (hashAlgorithm == HashAlgorithm::INVALID) {
        return;
    }

    auto publicKeyHashNapi = NapiUtils::GetNamedProperty(env, certificatePinningElem, "publicKeyHash");
    if (NapiUtils::GetValueType(env, publicKeyHashNapi) != napi_string) {
        return;
    }
    auto publicKeyHash = NapiUtils::GetStringFromValueUtf8(env, publicKeyHashNapi);
    if (publicKeyHash.empty()) {
        return;
    }

    CertificatePinning pinning = {
        .hashAlgorithm = hashAlgorithm,
        .publicKeyHash = publicKeyHash,
    };
    certificatePinning.emplace_back(pinning);
}

uint32_t CertificatePinningArrayNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0;
    }
    if (NapiUtils::IsArray(env, arg)) {
        auto length = NapiUtils::GetArrayLength(env, arg);
        for (uint32_t i = 0; i < length; ++i) {
            auto certificatePinningElem = NapiUtils::GetArrayElement(env, arg, i);
            SetCertificatePinning(env, certificatePinningElem, cppObject);
        }
    } else {
        SetCertificatePinning(env, arg, cppObject);
    }
    return 0;
}
uint32_t CertificateDecompressSetNapiParser::Parse(napi_env env, napi_value arg)
{
    auto insertAlg = [this, env](napi_value element) {
        if (NapiUtils::GetValueType(env, element) == napi_string) {
            auto decompressAlg = NapiUtils::GetStringFromValueUtf8(env, element);
            if (decompressAlg == "zlib") {
                cppObject.insert(CertificateDecompress::ZLIB);
            } else if (decompressAlg == "brotli") {
                cppObject.insert(CertificateDecompress::BROTLI);
            }
        }
    };
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    if (NapiUtils::GetValueType(env, arg) == napi_string) {
        insertAlg(arg);
    } else if (NapiUtils::GetValueType(env, arg) == napi_object) {
        if (NapiUtils::IsArray(env, arg)) {
            auto length = NapiUtils::GetArrayLength(env, arg);
            for (uint32_t i = 0; i < length; i++) {
                auto element = NapiUtils::GetArrayElement(env, arg, i);
                insertAlg(element);
            }
        }
    }
    return 0;
}

uint32_t TlsOptionNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0;
    }

    auto setCipher = [env, this](napi_value cipherSuiteNapi) {
        auto length = NapiUtils::GetArrayLength(env, cipherSuiteNapi);
        for (uint32_t i = 0; i < length; ++i) {
            auto standardNameNapi = NapiUtils::GetArrayElement(env, cipherSuiteNapi, i);
            auto cipherSuite = GetCipherSuiteFromStandardName(NapiUtils::GetStringFromValueUtf8(env, standardNameNapi));
            if (cipherSuite != CipherSuite::INVALID) {
                cppObject.cipherSuite.emplace(cipherSuite);
            }
        }
    };

    if (NapiUtils::IsArray(env, arg)) {
        setCipher(arg);
        return 0;
    }

    auto tlsVersionNapi = NapiUtils::GetNamedProperty(env, arg, "tlsVersion");
    cppObject.tlsVersion = ConvertTlsVersion(NapiUtils::GetStringFromValueUtf8(env, tlsVersionNapi));

    auto cipherSuiteNapi = NapiUtils::GetNamedProperty(env, arg, "cipherSuite");
    if (!NapiUtils::IsArray(env, cipherSuiteNapi)) {
        return 0;
    }

    setCipher(cipherSuiteNapi);

    return 0;
}

uint32_t TlsRangeNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) != napi_object) {
        return 0;
    }
    auto setCipher = [env, this](napi_value cipherSuiteNapi) {
        auto length = NapiUtils::GetArrayLength(env, cipherSuiteNapi);
        for (uint32_t i = 0; i < length; ++i) {
            auto standardNameNapi = NapiUtils::GetArrayElement(env, cipherSuiteNapi, i);
            auto cipherSuite = GetCipherSuiteFromStandardName(NapiUtils::GetStringFromValueUtf8(env, standardNameNapi));
            if (cipherSuite != CipherSuite::INVALID) {
                cppObject->cipherSuite.emplace(cipherSuite);
            }
        }
    };
    cppObject.emplace();
    if (NapiUtils::HasNamedProperty(env, arg, "min")) {
        auto minTlsVersion = NapiUtils::GetNamedProperty(env, arg, "min");
        cppObject->min = ConvertTlsVersion(NapiUtils::GetStringFromValueUtf8(env, minTlsVersion));
    }
    if (NapiUtils::HasNamedProperty(env, arg, "max")) {
        auto maxTlsVersion = NapiUtils::GetNamedProperty(env, arg, "max");
        cppObject->max = ConvertTlsVersion(NapiUtils::GetStringFromValueUtf8(env, maxTlsVersion));
    }

    auto cipherSuiteNapi = NapiUtils::GetNamedProperty(env, arg, "cipherSuite");
    if (!NapiUtils::IsArray(env, cipherSuiteNapi)) {
        return 0;
    }
    setCipher(cipherSuiteNapi);
    return 0;
}

uint32_t CertificateAuthorityNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto certificatesNapi = arg;
    auto &certificates = cppObject;

    auto contentNapi = NapiUtils::GetNamedProperty(env, certificatesNapi, "content");
    if (NapiUtils::GetValueType(env, contentNapi) == napi_string) {
        certificates.content = NapiUtils::GetStringFromValueUtf8(env, contentNapi);
    } else if (NapiUtils::ValueIsArrayBuffer(env, contentNapi)) {
        size_t length = 0;
        auto data = NapiUtils::GetInfoFromArrayBufferValue(env, contentNapi, length);
        if (data && length > 0) {
            certificates.content.append(reinterpret_cast<char *>(data), length);
        }
    }

    certificates.filePath = NapiUtils::GetStringPropertyUtf8(env, certificatesNapi, "filePath");
    certificates.folderPath = NapiUtils::GetStringPropertyUtf8(env, certificatesNapi, "folderPath");
    return 0;
}

uint32_t ClientCertificateNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto certificatesNapi = arg;
    auto &certificates = cppObject;

    auto contentNapi = NapiUtils::GetNamedProperty(env, certificatesNapi, "content");
    if (NapiUtils::GetValueType(env, contentNapi) == napi_string) {
        certificates.content = NapiUtils::GetStringFromValueUtf8(env, contentNapi);
    } else if (NapiUtils::ValueIsArrayBuffer(env, contentNapi)) {
        size_t length = 0;
        auto data = NapiUtils::GetInfoFromArrayBufferValue(env, contentNapi, length);
        if (data && length > 0) {
            certificates.content.append(reinterpret_cast<char *>(data), length);
        }
    }

    certificates.filePath = NapiUtils::GetStringPropertyUtf8(env, certificatesNapi, "filePath");
    auto type = NapiUtils::GetStringPropertyUtf8(env, certificatesNapi, "type");
    if (type == "PEM") {
        certificates.type = CertType::PEM;
    } else if (type == "DER") {
        certificates.type = CertType::DER;
    } else if (type == "P12") {
        certificates.type = CertType::P12;
    }

    NapiUtils::GetSecureDataPropertyUtf8(env, certificatesNapi, "key", certificates.key);
    NapiUtils::GetSecureDataPropertyUtf8(env, certificatesNapi, "keyPassword", certificates.keyPassword);
    return 0;
}

uint32_t ServerAuthenticationNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto &serverAuthentication = cppObject;
    auto serverAuthenticationNapi = arg;
    auto credentialNapi = NapiUtils::GetNamedProperty(env, serverAuthenticationNapi, "credential");
    NapiUtils::GetSecureDataPropertyUtf8(env, credentialNapi, "username", serverAuthentication.credential.username);
    NapiUtils::GetSecureDataPropertyUtf8(env, credentialNapi, "password", serverAuthentication.credential.password);
    auto authenticationType = NapiUtils::GetStringPropertyUtf8(env, serverAuthenticationNapi, "authenticationType");
    if (authenticationType == "basic") {
        serverAuthentication.authenticationType = AuthenticationType::BASIC;
    } else if (authenticationType == "ntlm") {
        serverAuthentication.authenticationType = AuthenticationType::NTLM;
    } else if (authenticationType == "digest") {
        serverAuthentication.authenticationType = AuthenticationType::DIGEST;
    }
    return 0;
}

uint32_t DnsConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "dnsRules", DnsRuleNapiParser, cppObject.dnsRules);
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "dnsOverHttps", DnsOverHttpsNapiParser, cppObject.dnsOverHttps);
    auto happyEyeballOnDnsRuleNapi = NapiUtils::GetNamedProperty(env, arg, "happyEyeballOnDnsRule");
    if (NapiUtils::GetValueType(env, happyEyeballOnDnsRuleNapi) == napi_boolean) {
        cppObject.happyEyeballOnDnsRule = NapiUtils::GetBooleanFromValue(env, happyEyeballOnDnsRuleNapi);
    }
    return 0;
}

static void SetDnsServers(napi_env env, napi_value dnsRulesNapi, uint32_t length, std::shared_ptr<DnsRule> &dnsRule)
{
    DnsServers dnsServers;
    for (uint32_t i = 0; i < length; ++i) {
        IpAndPort ipAndPort;
        auto dnsRulesNapiElem = NapiUtils::GetArrayElement(env, dnsRulesNapi, i);
        ipAndPort.ip = NapiUtils::GetStringPropertyUtf8(env, dnsRulesNapiElem, "ip");
        auto port = NapiUtils::GetInt32Property(env, dnsRulesNapiElem, "port");
        if (port > 0) {
            ipAndPort.port = static_cast<uint16_t>(port);
        }
        if (!ipAndPort.ip.empty()) {
            dnsServers.emplace_back(ipAndPort);
        }
    }
    if (!dnsServers.empty()) {
        if (!dnsRule) {
            dnsRule = std::make_shared<DnsRule>();
        }
        dnsRule->SetDnsServers(dnsServers);
    }
}

static void SetStaticDnsRule(napi_env env, napi_value dnsRulesNapi, uint32_t length, std::shared_ptr<DnsRule> &dnsRule)
{
    StaticDnsRule staticDnsRule;
    for (uint32_t i = 0; i < length; ++i) {
        StaticDnsRuleItem item;
        auto dnsRulesNapiElem = NapiUtils::GetArrayElement(env, dnsRulesNapi, i);
        item.host = NapiUtils::GetStringPropertyUtf8(env, dnsRulesNapiElem, "host");
        auto port = NapiUtils::GetInt32Property(env, dnsRulesNapiElem, "port");
        if (port > 0) {
            item.port = static_cast<uint16_t>(port);
        }
        auto ipAddressesNapi = NapiUtils::GetNamedProperty(env, dnsRulesNapiElem, "ipAddresses");
        if (item.host.empty() || item.port == 0 || !NapiUtils::IsArray(env, ipAddressesNapi)) {
            continue;
        }
        auto ipAddressesLength = NapiUtils::GetArrayLength(env, ipAddressesNapi);
        for (uint32_t j = 0; j < ipAddressesLength; ++j) {
            auto ipAddressNapi = NapiUtils::GetArrayElement(env, ipAddressesNapi, j);
            auto ipAddress = NapiUtils::GetStringFromValueUtf8(env, ipAddressNapi);
            if (!ipAddress.empty()) {
                item.ipAddresses.emplace_back(ipAddress);
            }
        }
        if (!item.ipAddresses.empty()) {
            staticDnsRule.emplace_back(item);
        }
    }
    if (!staticDnsRule.empty()) {
        if (!dnsRule) {
            dnsRule = std::make_shared<DnsRule>();
        }
        dnsRule->SetStaticDnsRule(staticDnsRule);
    }
}

uint32_t DnsRuleNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto dnsRulesNapi = arg;
    if (NapiUtils::GetValueType(env, dnsRulesNapi) == napi_function) {
        auto ref = NapiUtils::CreateReference(env, dnsRulesNapi);
        auto callback = MakeDynamicDnsRule(env, ref, fetchContext->fetchId);
        if (callback) {
            cppObject = std::make_shared<DnsRule>();
            cppObject->SetDynamicDnsRule(callback);
            fetchContext->callbackRef.emplace_back(ref);
        }
        // add empty function, need fetchContext to parse it
        return 0;
    }
    if (!NapiUtils::IsArray(env, dnsRulesNapi)) {
        return 0;
    }
    uint32_t length = NapiUtils::GetArrayLength(env, dnsRulesNapi);
    if (length == 0) {
        return 0;
    }
    auto firstDnsRulesNapiElem = NapiUtils::GetArrayElement(env, dnsRulesNapi, 0);
    if (NapiUtils::HasNamedProperty(env, firstDnsRulesNapiElem, "ip")) {
        // As DnsServers
        SetDnsServers(env, dnsRulesNapi, length, cppObject);
        return 0;
    }
    if (NapiUtils::HasNamedProperty(env, firstDnsRulesNapiElem, "host")) {
        // As StaticDnsRules
        SetStaticDnsRule(env, dnsRulesNapi, length, cppObject);
        return 0;
    }
    return Error::Parameter;
}

uint32_t DnsOverHttpsNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    PARSE_TO_CPP_CALL_WRAPPER(env, arg, "url", UrlNapiParser, cppObject.url);
    cppObject.skipCertificatesValidation = NapiUtils::GetBooleanProperty(env, arg, "skipCertificatesValidation");
    return 0;
}

uint32_t SessionConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    auto connectionConfigurationNapi = NapiUtils::GetNamedProperty(env, arg, "connectionConfiguration");
    (void)ConnectionConfigurationNapiParser(cppObject.connectionConfiguration).Parse(env, connectionConfigurationNapi);
    auto sessionPathPreference = NapiUtils::GetStringPropertyUtf8(env, arg, "sessionPathPreference");
    if (!sessionPathPreference.empty()) {
        if (sessionPathPreference == "auto") {
            cppObject.sessionPathPreference = SessionPathPreference::AUTO;
        } else if (sessionPathPreference == "cellular-if-could") {
            cppObject.sessionPathPreference = SessionPathPreference::CELLULAR_IF_COULD;
        } else if (sessionPathPreference == "mptcp") {
            cppObject.sessionPathPreference = SessionPathPreference::MPTCP;
        } else {
            RCP_LOGE("Ignore this Branch, sessionPathPreference type is invalid");
        }
    }
    return 0;
}

uint32_t ConnectionConfigurationNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0; // optional
    }

    const char *maxConnectionsPerHostPropName = "maxConnectionsPerHost";
    if (NapiUtils::HasNamedProperty(env, arg, maxConnectionsPerHostPropName)) {
        cppObject.maxConnectionsPerHost = NapiUtils::GetUint32Property(env, arg, maxConnectionsPerHostPropName);
    }

    const char *maxTotalConnectionsPropName = "maxTotalConnections";
    if (NapiUtils::HasNamedProperty(env, arg, maxTotalConnectionsPropName)) {
        cppObject.maxTotalConnections = NapiUtils::GetUint32Property(env, arg, maxTotalConnectionsPropName);
    }

    return 0;
}

uint32_t BaseAddressUrlNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    Url url;
    (void)UrlNapiParser(url, fetchContext).Parse(env, arg);
    if (!url.empty()) {
        cppObject = url;
    }
    return 0;
}

uint32_t SessionRequestCookiesNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    RequestCookies cookies;
    (void)RequestCookiesNapiParser(cookies, fetchContext).Parse(env, arg);
    if (!cookies.empty()) {
        cppObject = cookies;
    }
    return 0;
}

uint32_t ContentArrayBufferNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see RequestContentNapiParser
    auto data = std::make_shared<std::string>();
    size_t length = 0;
    auto buffer = NapiUtils::GetInfoFromArrayBufferValue(env, arg, length);
    if (buffer && length > 0) {
        data->append(reinterpret_cast<char *>(buffer), length);
        cppObject = data;
    }
    return 0;
}

uint32_t ContentStringNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see RequestContentNapiParser
    auto str = NapiUtils::GetStringSharedPtrFromValueUtf8(env, arg);
    if (str) {
        cppObject = str;
    }
    return 0;
}

uint32_t ContentJsonNapiParser::Parse(napi_env env, napi_value arg)
{
    // judge the type in caller, see RequestContentNapiParser
    auto str = NapiUtils::JsonStringifyToSharedPtrString(env, arg);
    if (str && !str->empty()) {
        cppObject = str;
    }
    return 0;
}

uint32_t FileContentNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    if (NapiUtils::GetValueType(env, arg) == napi_string) {
        auto str = NapiUtils::GetStringSharedPtrFromValueUtf8(env, arg);
        if (str && !str->empty()) {
            cppObject = str;
        }
        return 0;
    } else if (NapiUtils::ValueIsArrayBuffer(env, arg)) {
        size_t length = 0;
        auto data = NapiUtils::GetInfoFromArrayBufferValue(env, arg, length);
        if (data && length > 0) {
            cppObject = std::make_shared<std::string>();
            cppObject->append(reinterpret_cast<char *>(data), length);
        }
        return 0;
    }
    return Error::Parameter;
}

static void SetDebugType(DebugEvent type, std::string &typeStr)
{
    switch (type) {
        case DebugEvent::TEXT:
            typeStr = "text";
            break;
        case DebugEvent::HEADER_IN:
            typeStr = "headerIn";
            break;
        case DebugEvent::HEADER_OUT:
            typeStr = "headerOut";
            break;
        case DebugEvent::DATA_IN:
            typeStr = "dataIn";
            break;
        case DebugEvent::DATA_OUT:
            typeStr = "dataOut";
            break;
        case DebugEvent::SSL_DATA_IN:
            typeStr = "sslDataIn";
            break;
        case DebugEvent::SSL_DATA_OUT:
            typeStr = "sslDataOut";
            break;
        case DebugEvent::SRC_ADDR:
            typeStr = "srcAddr";
            break;
        case DebugEvent::DST_ADDR:
            typeStr = "dstAddr";
            break;
        case DebugEvent::REDIRECT_COUNT:
            typeStr = "redirectCount";
            break;
        default:
            break;
    }
}

static napi_value MakeDebugInfo(napi_env env, const std::vector<DebugInfo> &debugInfo)
{
    if (debugInfo.empty()) {
        return NapiUtils::GetUndefined(env);
    }
    size_t realLength = 0;
    for (const auto &v : debugInfo) {
        if (v.data.empty()) {
            continue;
        }
        ++realLength;
    }
    napi_value debugInfoNapi = NapiUtils::CreateArray(env, realLength);
    size_t index = 0;
    for (const auto &v : debugInfo) {
        if (v.data.empty()) {
            continue;
        }
        napi_value debugItemNapi = NapiUtils::CreateObject(env);
        std::string typeStr = "text";
        SetDebugType(v.type, typeStr);
        NapiUtils::SetStringPropertyUtf8(env, debugItemNapi, "type", typeStr);
        NapiUtils::SetNamedProperty(env, debugItemNapi, "data", NapiUtils::CreateArrayBufferFromString(env, v.data));
        NapiUtils::SetArrayElement(env, debugInfoNapi, index, debugItemNapi);
        ++index;
    }
    return debugInfoNapi;
}

napi_value MakeResponseCookies(napi_env env, const std::list<ResponseCookies> &cookies)
{
    if (cookies.empty()) {
        return NapiUtils::GetUndefined(env);
    }
    size_t realLength = 0;
    for (const auto &cookie : cookies) {
        if (!cookie.name.empty()) {
            ++realLength;
        }
    }
    napi_value cookiesNapi = NapiUtils::CreateArray(env, realLength);
    size_t index = 0;
    for (const auto &cookie : cookies) {
        if (cookie.name.empty()) {
            continue;
        }
        napi_value cookieItemNapi = NapiUtils::CreateObject(env);
        SET_RESPONSE_COOKIE_STR_FIELD();
        if (cookie.maxAge.has_value()) {
            NapiUtils::SetUint32Property(env, cookieItemNapi, "maxAge", cookie.maxAge.value());
        }
        if (cookie.secure.has_value() && cookie.secure.value()) {
            NapiUtils::SetBooleanProperty(env, cookieItemNapi, "isSecure", true);
        }
        if (cookie.httpOnly.has_value() && cookie.httpOnly.value()) {
            NapiUtils::SetBooleanProperty(env, cookieItemNapi, "httpOnly", true);
        }
        if (cookie.rawSize) {
            NapiUtils::SetUint32Property(env, cookieItemNapi, "rawSize", cookie.rawSize);
        }

        size_t leftSize = 0;
        for (const auto &[k, v] : cookie.cookieAttributes) {
            (void)v;
            if (!k.empty()) {
                ++leftSize;
            }
        }
        if (leftSize) {
            napi_value cookieAttributesNapi = NapiUtils::CreateObject(env);
            NapiUtils::SetNamedProperty(env, cookieItemNapi, "cookieAttributes", cookieAttributesNapi);
            for (const auto &[k, v] : cookie.cookieAttributes) {
                NapiUtils::SetStringPropertyUtf8(env, cookieAttributesNapi, k, v);
            }
        }
        NapiUtils::SetArrayElement(env, cookiesNapi, index, cookieItemNapi);
        ++index;
    }
    return cookiesNapi;
}

static napi_value MakeHttpVersion(napi_env env, const std::string &httpVersion)
{
    return httpVersion.empty() ? NapiUtils::GetUndefined(env) : NapiUtils::CreateStringUtf8(env, httpVersion);
}

static napi_value MakeReasonPhrase(napi_env env, const std::string &reasonPhrase)
{
    return reasonPhrase.empty() ? NapiUtils::GetUndefined(env) : NapiUtils::CreateStringUtf8(env, reasonPhrase);
}

uint32_t ResponseNapiParser::Parse(napi_env env, napi_value &result)
{
    napi_value responseConstructor = NapiUtils::GetValueFromGlobal(env, RCP_RESPONSE);
    if (NapiUtils::GetValueType(env, responseConstructor) != napi_function) {
        return Error::Internal;
    }
    auto requestNapi = NapiManager::GetInstance(env)->GetRequestNapiById(cppObject->request_->GetId());
    auto responseCodeNapi = NapiUtils::CreateUint32(env, static_cast<uint32_t>(cppObject->statusCode_));
    auto headersNapi = MakeResponseHeaders(env, cppObject->headers_);
    auto effectiveHeadersNapi = MakeResponseHeaders(env, cppObject->GetEffectiveHeaders());
    auto effectiveUrlNapi = NapiUtils::CreateStringUtf8(env, cppObject->effectiveUrl_);
    auto responseBodyNapi = NapiUtils::CreateArrayBufferFromString(env, cppObject->body_.data);
    auto debugInfoNapi = MakeDebugInfo(env, cppObject->debugInfo_);
    auto timeInfoNapi = MakeTimeInfo(env, cppObject->timeInfo_);
    auto cookiesNapi = MakeResponseCookies(env, cppObject->cookies_);
    auto httpVersionNapi = MakeHttpVersion(env, cppObject->httpVersion_);
    auto reasonPhraseNapi = MakeReasonPhrase(env, cppObject->reasonPhrase_);
    napi_value argv[] = {requestNapi,   responseCodeNapi, headersNapi, effectiveUrlNapi, responseBodyNapi,
                         debugInfoNapi, timeInfoNapi,     cookiesNapi, httpVersionNapi,  reasonPhraseNapi};
    result = NapiUtils::NewInstance(env, responseConstructor, sizeof(argv) / sizeof(argv[0]), argv);
    NapiUtils::SetNamedProperty(env, result, "effectiveHeaders", effectiveHeadersNapi);
    return 0;
}

uint32_t RequestCookiesNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    RequestCookies cookies;
    auto names = NapiUtils::GetPropertyNames(env, arg);
    for (const auto &name : names) {
        auto setter = [&cookies, &name](const std::string &v) { cookies.emplace(name, v); };
        SET_STR_FROM_PROPERTY(setter, arg, name);
    }
    cppObject = cookies;
    return 0;
}

napi_value CreateChallengeObject(napi_env env, const std::unordered_map<std::string, std::string>& info)
{
    napi_value authInfoNapi = NapiUtils::CreateObject(env);
    for (const auto& pair : info) {
        NapiUtils::SetNamedProperty(env, authInfoNapi, pair.first, NapiUtils::CreateStringUtf8(env, pair.second));
    }
    return authInfoNapi;
}

napi_value NapiAuthChallengeInfo(napi_env env, std::vector<std::unordered_map<std::string, std::string>>& challenges)
{
    size_t arrayLength = challenges.size();
    napi_value authChallengeArrayNapi = NapiUtils::CreateArray(env, arrayLength);
    for (size_t index = 0; index < arrayLength; ++index) {
        const auto& challenge = challenges[index];
        if (challenge.empty()) {
            continue;
        }
        NapiUtils::SetArrayElement(env, authChallengeArrayNapi, index, CreateChallengeObject(env, challenge));
    }
    return authChallengeArrayNapi;
}

ResponseCookies GetResponseCookieFromValue(napi_env env, napi_value cookiesNapi)
{
    ResponseCookies responseCookie;
    responseCookie.name = NapiUtils::GetStringPropertyUtf8(env, cookiesNapi, "name");
    responseCookie.value = NapiUtils::GetStringPropertyUtf8(env, cookiesNapi, "value");
    responseCookie.domain = NapiUtils::GetStringPropertyUtf8(env, cookiesNapi, "domain");
    responseCookie.path = NapiUtils::GetStringPropertyUtf8(env, cookiesNapi, "path");
    responseCookie.expires = NapiUtils::GetStringPropertyUtf8(env, cookiesNapi, "expires");
    if (NapiUtils::HasNamedProperty(env, cookiesNapi, "isSecure")) {
        responseCookie.secure = NapiUtils::GetBooleanProperty(env, cookiesNapi, "isSecure");
    }
    if (NapiUtils::HasNamedProperty(env, cookiesNapi, "httpOnly")) {
        responseCookie.httpOnly = NapiUtils::GetBooleanProperty(env, cookiesNapi, "httpOnly");
    }
    return responseCookie;
}

void GetResponseCookiesFromValue(napi_env env, napi_value cookiesListNapi, std::list<ResponseCookies> &cookies)
{
    uint32_t arrayLength = NapiUtils::GetArrayLength(env, cookiesListNapi);
    for (uint32_t i = 0; i < arrayLength; ++i) {
        napi_value cookieObj = NapiUtils::GetArrayElement(env, cookiesListNapi, i);
        if (NapiUtils::GetValueType(env, cookieObj) != napi_object) {
            continue;
        }
        cookies.emplace_back(GetResponseCookieFromValue(env, cookieObj));
    }
}
} // namespace OHOS::NetStackExt::Rcp
