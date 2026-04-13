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

#include "sendable_parser.h"
#include "napi/native_common.h"

namespace OHOS::NetStackExt::Rcp {
napi_value SendableParser::MakeUrlSendable(napi_env env, napi_value arg)
{
    auto toStringFuncNapi = NapiUtils::GetNamedProperty(env, arg, "toString");
    if (NapiUtils::GetValueType(env, toStringFuncNapi) == napi_function) {
        auto urlStrNapi = NapiUtils::CallFunction(env, arg, toStringFuncNapi, 0, nullptr);
        return urlStrNapi;
    }
    return NapiUtils::GetUndefined(env);
}

napi_value SendableParser::MakeBodySendable(napi_env env, napi_value arg)
{
    auto responseBodyNapi = NapiUtils::GetNamedProperty(env, arg, "body");
    auto byteLength = NapiUtils::GetNamedProperty(env, responseBodyNapi, "byteLength");
    int32_t length = NapiUtils::GetInt32FromValue(env, byteLength);
    return NapiUtils::CreateSendableArrayBuffer(env, responseBodyNapi, static_cast<size_t>(length));
}

napi_value SendableParser::MakeTimeInfoSendable(napi_env env, napi_value arg)
{
    auto timeInfoNapi = NapiUtils::GetNamedProperty(env, arg, "timeInfo");
    if (NapiUtils::GetValueType(env, timeInfoNapi) == napi_undefined) {
        return NapiUtils::GetUndefined(env);
    }
    auto nameLookupTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "nameLookupTimeMs");
    auto connectTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "connectTimeMs");
    auto tlsHandshakeTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "tlsHandshakeTimeMs");
    auto preTransferTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "preTransferTimeMs");
    auto startTransferTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "startTransferTimeMs");
    auto totalTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "totalTimeMs");
    auto redirectTimeMsNapi = NapiUtils::GetNamedProperty(env, timeInfoNapi, "redirectTimeMs");
    std::vector<napi_property_descriptor> desc;
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("nameLookupTimeMs", nameLookupTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("connectTimeMs", connectTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("tlsHandshakeTimeMs", tlsHandshakeTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("preTransferTimeMs", preTransferTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("startTransferTimeMs", startTransferTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("totalTimeMs", totalTimeMsNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("redirectTimeMs", redirectTimeMsNapi));
    return NapiUtils::CreateSendableObjectWithProperties(env, desc);
}

napi_value SendableParser::MakeDownloadedToSendable(napi_env env, napi_value arg)
{
    auto debugInfoNapi = NapiUtils::GetNamedProperty(env, arg, "downloadedTo");
    auto pathNapi = NapiUtils::GetNamedProperty(env, debugInfoNapi, "path");
    auto pathStr = NapiUtils::GetStringFromValueUtf8(env, pathNapi);
    auto skipRequestNapi = NapiUtils::GetNamedProperty(env, debugInfoNapi, "skipRequest");
    std::vector<napi_property_descriptor> desc;
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("path", pathNapi));
    desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("skipRequest", skipRequestNapi));
    return NapiUtils::CreateSendableObjectWithProperties(env, desc);
}

bool SendableParser::IsDebugInfoArrayValid(napi_env env, napi_value debugInfoNapi, int index)
{
    napi_value element = NapiUtils::GetArrayElement(env, debugInfoNapi, index);
    auto dataNapi = NapiUtils::GetNamedProperty(env, element, "data");
    auto dataLength = NapiUtils::GetNamedProperty(env, dataNapi, "byteLength");
    int32_t dataLen = NapiUtils::GetInt32FromValue(env, dataLength);
    return dataLen > 0;
}

napi_value SendableParser::MakeDebugInfoSendable(napi_env env, napi_value arg)
{
    auto debugInfoNapi = NapiUtils::GetNamedProperty(env, arg, "debugInfo");
    auto len = NapiUtils::GetNamedProperty(env, debugInfoNapi, "length");
    int32_t length = NapiUtils::GetInt32FromValue(env, len);
    auto undefined = NapiUtils::GetUndefined(env);
    if (length < 1) {
        return undefined;
    }

    size_t realLength = 0;
    for (int i = 0; i < length; i++) {
        if (!IsDebugInfoArrayValid(env, debugInfoNapi, i)) {
            continue;
        }
        ++realLength;
    }
    napi_value result = NapiUtils::CreateSendableArrayWithLength(env, realLength);
    if (result == undefined) {
        return result;
    }
    uint32_t arrayIndex = 0;
    for (int index = 0; index < length; index++) {
        napi_value element = NapiUtils::GetArrayElement(env, debugInfoNapi, index);
        auto typeNapi = NapiUtils::GetNamedProperty(env, element, "type");
        auto dataNapi = NapiUtils::GetNamedProperty(env, element, "data");
        auto dataLength = NapiUtils::GetNamedProperty(env, dataNapi, "byteLength");
        int32_t dataLen = NapiUtils::GetInt32FromValue(env, dataLength);
        napi_value dataArrayNapi = NapiUtils::CreateSendableArrayBuffer(env, dataNapi, dataLen);
        if (dataArrayNapi == undefined) {
            continue;
        }
        std::vector<napi_property_descriptor> desc;
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("type", typeNapi));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("data", dataArrayNapi));
        NapiUtils::SetArrayElement(env, result, arrayIndex, NapiUtils::CreateSendableObjectWithProperties(env, desc));
        arrayIndex++;
    }
    return result;
}

napi_value SendableParser::CreateCookiesArray(napi_env env, int32_t length, napi_value cookiesNapi)
{
    size_t realLength = 0;
    for (int32_t i = 0; i < length; i++) {
        napi_value element = NapiUtils::GetArrayElement(env, cookiesNapi, i);
        auto nameNapi = NapiUtils::GetNamedProperty(env, element, "name");
        auto nameStr = NapiUtils::GetStringFromValueUtf8(env, nameNapi);
        if (nameStr.empty()) {
            continue;
        }
        ++realLength;
    }
    napi_value result = NapiUtils::CreateSendableArrayWithLength(env, realLength);
    return result;
}

napi_value SendableParser::CreateCookieAttributes(napi_env env, napi_value element)
{
    auto cookieAttributesNapi = NapiUtils::GetNamedProperty(env, element, "cookieAttributes");
    auto names = NapiUtils::GetPropertyNames(env, cookieAttributesNapi);
    std::vector<napi_property_descriptor> desc;
    size_t index = 0;
    for (const auto &name : names) {
        auto simpleValueNapi = NapiUtils::GetNamedProperty(env, cookieAttributesNapi, name);
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY(name.c_str(), simpleValueNapi));
        index++;
    }
    return NapiUtils::CreateSendableObjectWithProperties(env, desc);
}

napi_value SendableParser::MakeCookiesSendable(napi_env env, napi_value arg)
{
    auto cookiesNapi = NapiUtils::GetNamedProperty(env, arg, "cookies");
    auto len = NapiUtils::GetNamedProperty(env, cookiesNapi, "length");
    int32_t length = NapiUtils::GetInt32FromValue(env, len);
    auto undefined = NapiUtils::GetUndefined(env);
    if (length < 1) {
        return undefined;
    }
    napi_value result = CreateCookiesArray(env, length, cookiesNapi);
    if (result == undefined) {
        return undefined;
    }
    uint32_t arrayIndex = 0;
    for (int i = 0; i < length; i++) {
        napi_value element = NapiUtils::GetArrayElement(env, cookiesNapi, i);
        auto nameNapi = NapiUtils::GetNamedProperty(env, element, "name");
        auto nameStr = NapiUtils::GetStringFromValueUtf8(env, nameNapi);
        if (nameStr.empty()) {
            continue;
        }
        napi_value cookieAttributesResult = CreateCookieAttributes(env, element);
        std::vector<napi_property_descriptor> desc;
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("name", nameNapi));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("value", NapiUtils::GetNamedProperty(env, element, "value")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("domain", NapiUtils::GetNamedProperty(env, element, "domain")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("path", NapiUtils::GetNamedProperty(env, element, "path")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("expires", NapiUtils::GetNamedProperty(env, element, "expires")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("maxAge", NapiUtils::GetNamedProperty(env, element, "maxAge")));
        desc.push_back(
            DECLARE_NAPI_DEFAULT_PROPERTY("isSecure", NapiUtils::GetNamedProperty(env, element, "isSecure")));
        desc.push_back(
            DECLARE_NAPI_DEFAULT_PROPERTY("httpOnly", NapiUtils::GetNamedProperty(env, element, "httpOnly")));
        desc.push_back(
            DECLARE_NAPI_DEFAULT_PROPERTY("sameSite", NapiUtils::GetNamedProperty(env, element, "sameSite")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("rawSize", NapiUtils::GetNamedProperty(env, element, "rawSize")));
        desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("cookieAttributes", cookieAttributesResult));
        NapiUtils::SetArrayElement(env, result, arrayIndex, NapiUtils::CreateSendableObjectWithProperties(env, desc));
        arrayIndex++;
    }
    return result;
}

napi_value SendableParser::MakeHeadersSendable(napi_env env, napi_value arg)
{
    auto names = NapiUtils::GetPropertyNames(env, arg);
    std::vector<napi_property_descriptor> desc;
    size_t index = 0;
    for (const auto &name : names) {
        auto simpleValueNapi = NapiUtils::GetNamedProperty(env, arg, name);
        if (NapiUtils::IsArray(env, simpleValueNapi)) {
            auto length = NapiUtils::GetArrayLength(env, simpleValueNapi);
            napi_value array = NapiUtils::CreateSendableArrayWithLength(env, length);
            if (array == NapiUtils::GetUndefined(env)) {
                continue;
            }
            for (uint32_t i = 0; i < length; ++i) {
                auto headerValueNapiElem = NapiUtils::GetArrayElement(env, simpleValueNapi, i);
                NapiUtils::SetArrayElement(env, array, i, headerValueNapiElem);
            }
            desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY(name.c_str(), array));
        } else {
            desc.push_back(DECLARE_NAPI_DEFAULT_PROPERTY(name.c_str(), simpleValueNapi));
        }
        index++;
    }
    return NapiUtils::CreateSendableObjectWithProperties(env, desc);
}

napi_value SendableParser::MakeCacheInfoSendable(napi_env env, napi_value arg)
{
    auto cacheInfoNapi = NapiUtils::GetNamedProperty(env, arg, "cacheInfo");
    if (NapiUtils::GetValueType(env, cacheInfoNapi) == napi_undefined) {
        return NapiUtils::GetUndefined(env);
    }
    auto originalRequestIdNapi = NapiUtils::GetNamedProperty(env, cacheInfoNapi, "originalRequestId");
    auto ageNapi = NapiUtils::GetNamedProperty(env, cacheInfoNapi, "age");
    auto unitsNapi = NapiUtils::GetNamedProperty(env, ageNapi, "units");
    auto valueNapi = NapiUtils::GetNamedProperty(env, ageNapi, "value");

    std::vector<napi_property_descriptor> timeIntervalProperties;
    timeIntervalProperties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("units", unitsNapi));
    timeIntervalProperties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("value", valueNapi));
    napi_value timeIntervalResult = NapiUtils::CreateSendableObjectWithProperties(env, timeIntervalProperties);

    std::vector<napi_property_descriptor> cacheInfoProperties;
    cacheInfoProperties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("originalRequestId", originalRequestIdNapi));
    cacheInfoProperties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("age", timeIntervalResult));
    return NapiUtils::CreateSendableObjectWithProperties(env, cacheInfoProperties);
}

napi_value SendableParser::ResponseConvertSendable(napi_env env, napi_value responseNapi)
{
    auto requestNapi = NapiUtils::GetNamedProperty(env, responseNapi, "request");
    auto requestIdNapi = NapiUtils::GetNamedProperty(env, requestNapi, "id");
    auto responseCodeNapi = NapiUtils::GetNamedProperty(env, responseNapi, "statusCode");
    auto headers = NapiUtils::GetNamedProperty(env, responseNapi, "headers");
    auto headersNapi = MakeHeadersSendable(env, headers);
    auto effectiveUrlNapi = NapiUtils::GetNamedProperty(env, responseNapi, "effectiveUrl");
    auto urlStrNapi = MakeUrlSendable(env, effectiveUrlNapi);
    auto responseBodyNapi = MakeBodySendable(env, responseNapi);
    auto downloadedToNapi = MakeDownloadedToSendable(env, responseNapi);
    auto debugInfoNapi = MakeDebugInfoSendable(env, responseNapi);
    auto timeInfoNapi = MakeTimeInfoSendable(env, responseNapi);
    auto cookiesNapi = MakeCookiesSendable(env, responseNapi);
    auto httpVersionNapi = NapiUtils::GetNamedProperty(env, responseNapi, "httpVersion");
    auto reasonPhraseNapi = NapiUtils::GetNamedProperty(env, responseNapi, "reasonPhrase");
    auto reasonPhrase = NapiUtils::GetStringFromValueUtf8(env, reasonPhraseNapi);
    auto cacheInfoNapi = MakeCacheInfoSendable(env, responseNapi);
    auto effectiveHeaders = NapiUtils::GetNamedProperty(env, responseNapi, "effectiveHeaders");
    std::vector<napi_property_descriptor> properties;
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("requestId", requestIdNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("statusCode", responseCodeNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("headers", headersNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("effectiveUrl", urlStrNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("body", responseBodyNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("downloadedTo", downloadedToNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("debugInfo", debugInfoNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("timeInfo", timeInfoNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("cookies", cookiesNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("httpVersion", httpVersionNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("reasonPhrase", reasonPhraseNapi));
    properties.push_back(DECLARE_NAPI_DEFAULT_PROPERTY("cacheInfo", cacheInfoNapi));
    return NapiUtils::CreateSendableObjectWithProperties(env, properties);
}
} // namespace OHOS::NetStackExt::Rcp