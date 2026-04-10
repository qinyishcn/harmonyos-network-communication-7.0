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

#include "napi_cache_entities_parser.h"

#include "js_native_api_types.h"
#include "napi_callback_parser.h"

#include "napi_parser.h"
#include "napi_utils.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/error.h"
#include "rcp/http_options.h"
#include "securec.h"

#include <cmath>
#include <cstdint>
#include <string>

namespace OHOS::NetStackExt::Rcp::Cache {

struct NapiNames {
    static constexpr const char *Url = "url";
    static constexpr const char *Extra = "extra";
    static constexpr const char *MaxItems = "maxItems";
    static constexpr const char *MaxSize = "maxSize";

    struct Error {
        static constexpr const char *Details = "details";
    };

    struct ResponseCacheKey {
        static constexpr const char *Url = NapiNames::Url;
        static constexpr const char *Method = "method";
        static constexpr const char *Extra = NapiNames::Extra;
    };

    struct ResponseCacheRecord {
        static constexpr const char *ExpirationPolicy = "expirationPolicy";
        static constexpr const char *Key = "key";
        static constexpr const char *Response = "response";
    };
    struct CachedResponse {
        static constexpr const char *TimeStamp = "timeStamp";
        static constexpr const char *OriginalRequestId = "originalRequestId";
        static constexpr const char *StatusCode = "statusCode";
        static constexpr const char *Headers = "headers";
        static constexpr const char *Body = "body";
        static constexpr const char *EffectiveUrl = "effectiveUrl";
        static constexpr const char *HttpVersion = "httpVersion";
        static constexpr const char *ReasonPhrase = "reasonPhrase";
        static constexpr const char *Extra = NapiNames::Extra;
    };

    struct CacheConfiguration {
        static constexpr const char *Persistent = "persistent";
        static constexpr const char *InMemory = "inMemory";
        static constexpr const char *MaxItems = NapiNames::MaxItems;
        static constexpr const char *MaxSize = NapiNames::MaxSize;
        static constexpr const char *DefaultExpirationPolicy = "defaultExpirationPolicy";
    };

    struct FileSystemCacheConfiguration {
        static constexpr const char *PathToFolder = "pathToFolder";
    };

    struct InMemoryCacheConfiguration {
        static constexpr const char *MaxItems = NapiNames::MaxItems;
        static constexpr const char *MaxSize = NapiNames::MaxSize;
    };

    struct CacheState {
        static constexpr const char *Count = "count";
        static constexpr const char *HitCount = "hitCount";
        static constexpr const char *Size = "size";
        static constexpr const char *InternalDetails = "internalDetails";
    };

    struct ExpirationPolicy {
        static constexpr const char *Kind = "kind";
        static constexpr const char *NeverKind = "never";
        static constexpr const char *AbsoluteKind = "absolute";
        static constexpr const char *RelativeKind = "relative";
        static constexpr const char *SlidingKind = "sliding";
        static constexpr const char *Time = "time";
    };

    struct TimeInterval {
        static constexpr const char *Value = "value";
        static constexpr const char *Units = "units";
        static constexpr const char *Seconds = "seconds";
        static constexpr const char *Minutes = "minutes";
        static constexpr const char *Hours = "hours";
        static constexpr const char *Days = "days";
    };

    struct UrlMatchKind {
        static constexpr const char *Exact = "exact";
        static constexpr const char *AsSubstring = "as-substring";
    };

    static constexpr const char *SetCookieHeader = "set-cookie";
};

static napi_value CreateNapiDate(napi_env env, const std::chrono::time_point<std::chrono::system_clock> &time)
{
    auto timeInMs = std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch());
    napi_value napiDate;
    napi_create_date(env, static_cast<double>(timeInMs.count()), &napiDate);
    return napiDate;
}

static OperationResult<std::optional<size_t>> GetOptionalSizeValue(napi_env env, napi_value sourceObject,
                                                                   const std::string &propertyName)
{
    using Result = OperationResult<std::optional<size_t>>;
    const auto napiValue = NapiUtils::GetNamedProperty(env, sourceObject, propertyName);
    const auto napiValueType = NapiUtils::GetValueType(env, napiValue);
    if (napiValueType == napi_undefined) {
        return Result::Success(std::optional<size_t>{});
    }
    if (napiValueType != napi_number) {
        return Result::Error(Errors::Interface::IncorrectType(), Error::InvalidParameter);
    }

    auto value = std::floor(NapiUtils::GetDoubleFromValue(env, napiValue));
    if (value <= 0) {
        return Result::Error(Errors::Interface::NotPositive(), Error::InvalidParameter);
    }
    return Result::Success(static_cast<size_t>(value));
}

OperationResult<ResponseCache::UrlMatchKind> ParseUrlMatchKind(napi_env env, napi_value napiMatchKind)
{
    using Result = OperationResult<ResponseCache::UrlMatchKind>;
    if (NapiUtils::GetValueType(env, napiMatchKind) != napi_string) {
        return Result::Error(Errors::Interface::IncorrectType(), Error::InvalidParameter);
    }

    auto matchKindString = NapiUtils::GetStringFromValueUtf8(env, napiMatchKind);
    if (matchKindString == NapiNames::UrlMatchKind::Exact) {
        return Result::Success(ResponseCache::UrlMatchKind::EXACT);
    }
    if (matchKindString == NapiNames::UrlMatchKind::AsSubstring) {
        return Result::Success(ResponseCache::UrlMatchKind::AS_SUBSTRING);
    }

    return Result::Error(Errors::Interface::OutOfRange(), Error::InvalidParameter);
}

StringResult ParseUrl(napi_env env, napi_value napiUrl)
{
    Error parseStatus;
    auto url = ParseNapiUrl(env, napiUrl, true, &parseStatus);
    if (parseStatus == 0) {
        return StringResult::Success(url);
    }
    return StringResult::Error(Errors::Interface::UrlParse(), Error::InvalidParameter);
}

OperationResult<ResponseCacheKey> ParseKey(napi_env env, napi_value napiKey)
{
    using Result = OperationResult<ResponseCacheKey>;
    auto urlParseResult = ParseUrl(env, NapiUtils::GetNamedProperty(env, napiKey, NapiNames::ResponseCacheKey::Url));
    if (!urlParseResult) {
        return Result::Error(urlParseResult);
    }
    return Result::Success(ResponseCacheKey{
        urlParseResult.Value(), NapiUtils::GetStringPropertyUtf8(env, napiKey, NapiNames::ResponseCacheKey::Method),
        NapiUtils::GetStringPropertyUtf8(env, napiKey, NapiNames::ResponseCacheKey::Extra)});
}

static std::chrono::milliseconds GetTimeIntervalLength(napi_env env, napi_value napiTimeInterval)
{
    constexpr double msInSecond = 1000.0;
    constexpr double msInMinute = 1000.0 * 60;
    constexpr double msInHour = 1000.0 * 60 * 60;
    constexpr double msInDay = 1000.0 * 60 * 60 * 24;

    constexpr double maxMilliseconds = static_cast<double>(std::chrono::milliseconds::max().count());
    constexpr double maxSeconds = maxMilliseconds / msInSecond;
    constexpr double maxMinutes = maxMilliseconds / msInMinute;
    constexpr double maxHours = maxMilliseconds / msInHour;
    constexpr double maxDays = maxMilliseconds / msInDay;

    if (NapiUtils::GetValueType(env, napiTimeInterval) != napi_object) {
        return {};
    }

    const auto units = NapiUtils::GetStringPropertyUtf8(env, napiTimeInterval, NapiNames::TimeInterval::Units);
    double value = NapiUtils::GetDoubleProperty(env, napiTimeInterval, NapiNames::TimeInterval::Value);
    if (value < 0) {
        return {};
    }

    if (units == NapiNames::TimeInterval::Seconds) {
        value = std::min(value, maxSeconds);
        return std::chrono::milliseconds(static_cast<int64_t>(value * msInSecond));
    }
    if (units == NapiNames::TimeInterval::Minutes) {
        value = std::min(value, maxMinutes);
        return std::chrono::milliseconds(static_cast<int64_t>(value * msInMinute));
    }
    if (units == NapiNames::TimeInterval::Hours) {
        value = std::min(value, maxHours);
        return std::chrono::milliseconds(static_cast<int64_t>(value * msInHour));
    }
    if (units == NapiNames::TimeInterval::Days) {
        value = std::min(value, maxDays);
        return std::chrono::milliseconds(static_cast<int64_t>(value * msInDay));
    }

    return {};
}

ExpirationPolicy ParseExpirationPolicy(napi_env env, napi_value napiPolicy)
{
    const auto kind = NapiUtils::GetStringPropertyUtf8(env, napiPolicy, NapiNames::ExpirationPolicy::Kind);
    if (kind == NapiNames::ExpirationPolicy::NeverKind) {
        return ExpirationPolicy::Never();
    }
    if (kind == NapiNames::ExpirationPolicy::AbsoluteKind) {
        double timeStampInMs = 0;
        napi_get_date_value(env, NapiUtils::GetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time),
                            &timeStampInMs);
        ExpirationPolicy::Time time(std::chrono::milliseconds(static_cast<int64_t>(timeStampInMs)));

        return ExpirationPolicy::Absolute(time);
    }
    if (kind == NapiNames::ExpirationPolicy::RelativeKind) {
        return ExpirationPolicy::Relative(GetTimeIntervalLength(
            env, NapiUtils::GetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time)));
    }
    if (kind == NapiNames::ExpirationPolicy::SlidingKind) {
        return ExpirationPolicy::Sliding(GetTimeIntervalLength(
            env, NapiUtils::GetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time)));
    }

    return ExpirationPolicy::Never();
}

static napi_value CreateNapiTimeInterval(napi_env env, std::chrono::milliseconds length)
{
    const auto napiTimeInterval = NapiUtils::CreateObject(env);

    NapiUtils::SetStringPropertyUtf8(env, napiTimeInterval, NapiNames::TimeInterval::Units,
                                     NapiNames::TimeInterval::Seconds);

    double seconds = static_cast<double>(length.count()) / 1000;
    NapiUtils::SetDoubleProperty(env, napiTimeInterval, NapiNames::TimeInterval::Value, seconds);

    return napiTimeInterval;
}

napi_value CreateNapiExpirationPolicy(napi_env env, const ExpirationPolicy &expirationPolicy)
{
    const auto napiPolicy = NapiUtils::CreateObject(env);
    if (expirationPolicy.kind == ExpirationPolicy::Kind::Never) {
        NapiUtils::SetStringPropertyUtf8(env, napiPolicy, NapiNames::ExpirationPolicy::Kind,
                                         NapiNames::ExpirationPolicy::NeverKind);
        return napiPolicy;
    }

    if (expirationPolicy.kind == ExpirationPolicy::Kind::Absolute && expirationPolicy.absolute.has_value()) {
        NapiUtils::SetStringPropertyUtf8(env, napiPolicy, NapiNames::ExpirationPolicy::Kind,
                                         NapiNames::ExpirationPolicy::AbsoluteKind);

        NapiUtils::SetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time,
                                    CreateNapiDate(env, expirationPolicy.absolute.value()));

        return napiPolicy;
    }

    if (expirationPolicy.kind == ExpirationPolicy::Kind::Relative && expirationPolicy.relative.has_value()) {
        NapiUtils::SetStringPropertyUtf8(env, napiPolicy, NapiNames::ExpirationPolicy::Kind,
                                         NapiNames::ExpirationPolicy::RelativeKind);

        NapiUtils::SetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time,
                                    CreateNapiTimeInterval(env, expirationPolicy.relative.value()));
        return napiPolicy;
    }

    if (expirationPolicy.kind == ExpirationPolicy::Kind::Sliding && expirationPolicy.sliding.has_value()) {
        NapiUtils::SetStringPropertyUtf8(env, napiPolicy, NapiNames::ExpirationPolicy::Kind,
                                         NapiNames::ExpirationPolicy::SlidingKind);

        NapiUtils::SetNamedProperty(env, napiPolicy, NapiNames::ExpirationPolicy::Time,
                                    CreateNapiTimeInterval(env, expirationPolicy.sliding.value()));
        return napiPolicy;
    }

    return napiPolicy;
}

std::shared_ptr<CachedResponse> ParseResponse(napi_env env, napi_value napiResponse)
{
    auto response = std::make_shared<CachedResponse>();
    response->originalRequestId =
        NapiUtils::GetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::OriginalRequestId);
    response->statusCode =
        static_cast<StatusCode>(NapiUtils::GetInt32Property(env, napiResponse, NapiNames::CachedResponse::StatusCode));

    double timeStampInMs = 0;
    napi_get_date_value(env, NapiUtils::GetNamedProperty(env, napiResponse, NapiNames::CachedResponse::TimeStamp),
                        &timeStampInMs);
    response->timeStamp = decltype(response->timeStamp)(std::chrono::milliseconds(static_cast<int64_t>(timeStampInMs)));

    response->headers =
        ParseNapiHeaders(env, NapiUtils::GetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Headers), true);

    response->effectiveUrl =
        NapiUtils::GetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::EffectiveUrl);

    response->httpVersion = NapiUtils::GetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::HttpVersion);

    response->reasonPhrase =
        NapiUtils::GetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::ReasonPhrase);

    auto napiBody = NapiUtils::GetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Body);
    if (NapiUtils::ValueIsArrayBuffer(env, napiBody)) {
        size_t length = 0;
        auto buffer = static_cast<uint8_t *>(NapiUtils::GetInfoFromArrayBufferValue(env, napiBody, length));
        if (buffer && length > 0) {
            response->body = std::vector<uint8_t>(buffer, buffer + length);
        }
    }

    auto napiExtra = NapiUtils::GetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Extra);
    if (NapiUtils::ValueIsArrayBuffer(env, napiExtra)) {
        size_t length = 0;
        auto buffer = static_cast<uint8_t *>(NapiUtils::GetInfoFromArrayBufferValue(env, napiExtra, length));
        if (buffer && length > 0) {
            response->extra = std::vector<uint8_t>(buffer, buffer + length);
        }
    }

    return response;
}

napi_value CreateNapiResponse(napi_env env, const CachedResponse &response)
{
    auto napiResponse = NapiUtils::CreateObject(env);

    NapiUtils::SetNamedProperty(env, napiResponse, NapiNames::CachedResponse::TimeStamp,
                                CreateNapiDate(env, response.timeStamp));

    NapiUtils::SetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::OriginalRequestId,
                                     response.originalRequestId);
    NapiUtils::SetInt64Property(env, napiResponse, NapiNames::CachedResponse::StatusCode,
                                static_cast<int64_t>(response.statusCode));

    auto napiHeaders = MakeResponseHeaders(env, response.headers);
    if (!napiHeaders || NapiUtils::GetValueType(env, napiHeaders) == napi_undefined) {
        napiHeaders = NapiUtils::CreateObject(env);
    }

    NapiUtils::SetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Headers, napiHeaders);

    if (!response.effectiveUrl.empty()) {
        NapiUtils::SetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::EffectiveUrl,
                                         response.effectiveUrl);
    }

    if (!response.httpVersion.empty()) {
        NapiUtils::SetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::HttpVersion,
                                         response.httpVersion);
    }

    if (!response.reasonPhrase.empty()) {
        NapiUtils::SetStringPropertyUtf8(env, napiResponse, NapiNames::CachedResponse::ReasonPhrase,
                                         response.reasonPhrase);
    }

    if (!response.body.empty()) {
        void *dataNapi = nullptr;
        auto napiBody = NapiUtils::CreateArrayBuffer(env, response.body.size(), &dataNapi);
        if (!dataNapi || memcpy_s(dataNapi, response.body.size(), response.body.data(), response.body.size()) != EOK) {
            napiBody = NapiUtils::GetUndefined(env);
        }
        NapiUtils::SetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Body, napiBody);
    }

    if (!response.extra.empty()) {
        void *dataNapi = nullptr;
        auto napiExtra = NapiUtils::CreateArrayBuffer(env, response.extra.size(), &dataNapi);
        if (!dataNapi ||
            memcpy_s(dataNapi, response.extra.size(), response.extra.data(), response.extra.size()) != EOK) {
            napiExtra = NapiUtils::GetUndefined(env);
        }
        NapiUtils::SetNamedProperty(env, napiResponse, NapiNames::CachedResponse::Extra, napiExtra);
    }

    return napiResponse;
}

napi_value CreateNapiRecord(napi_env env, napi_value napiKey, const std::shared_ptr<ResponseCacheRecord> &record)
{
    auto napiRecord = NapiUtils::CreateObject(env);
    auto napiResponse = CreateNapiResponse(env, *record->response);
    auto napiExpirationPolicy = CreateNapiExpirationPolicy(env, record->expirationPolicy);
    NapiUtils::SetNamedProperty(env, napiRecord, NapiNames::ResponseCacheRecord::Response, napiResponse);
    NapiUtils::SetNamedProperty(env, napiRecord, NapiNames::ResponseCacheRecord::Key, napiKey);
    NapiUtils::SetNamedProperty(env, napiRecord, NapiNames::ResponseCacheRecord::ExpirationPolicy,
                                napiExpirationPolicy);
    return napiRecord;
}

napi_value CreateNapiState(napi_env env, const CacheState &cacheState)
{
    auto napiState = NapiUtils::CreateObject(env);
    NapiUtils::SetUint32Property(env, napiState, NapiNames::CacheState::Count, cacheState.count);
    NapiUtils::SetUint32Property(env, napiState, NapiNames::CacheState::HitCount, cacheState.hitCount);
    NapiUtils::SetUint32Property(env, napiState, NapiNames::CacheState::Size, cacheState.size);
    NapiUtils::SetStringPropertyUtf8(env, napiState, NapiNames::CacheState::InternalDetails,
                                     cacheState.internalDetails);
    return napiState;
}

napi_value CreateNapiKey(napi_env env, const ResponseCacheKey &key)
{
    auto napiKey = NapiUtils::CreateObject(env);
    NapiUtils::SetStringPropertyUtf8(env, napiKey, NapiNames::ResponseCacheKey::Url, key.Url());
    NapiUtils::SetStringPropertyUtf8(env, napiKey, NapiNames::ResponseCacheKey::Method, key.Method());
    NapiUtils::SetStringPropertyUtf8(env, napiKey, NapiNames::ResponseCacheKey::Extra, key.Extra());
    return napiKey;
}

napi_value CreateNapiDump(napi_env env, const std::vector<std::shared_ptr<ResponseCacheRecord>> &records)
{
    auto napiRecords = NapiUtils::CreateArray(env, records.size());
    size_t index = 0;
    for (const auto &record : records) {
        if (!record) {
            continue;
        }
        auto napiRecord = CreateNapiRecord(env, CreateNapiKey(env, record->key), record);
        NapiUtils::SetArrayElement(env, napiRecords, index, napiRecord);
        ++index;
    }
    return napiRecords;
}

OperationResult<CacheConfiguration> ParseCacheConfiguration(napi_env env, napi_value napiConfiguration)
{
    using Result = OperationResult<CacheConfiguration>;
    auto napiPersistent =
        NapiUtils::GetNamedProperty(env, napiConfiguration, NapiNames::CacheConfiguration::Persistent);
    if (NapiUtils::GetValueType(env, napiPersistent) != napi_object) {
        return Result::Error(Errors::Interface::NoPersistentStorageConfiguration(), Error::InvalidParameter);
    }

    auto pathToFolder =
        NapiUtils::GetStringPropertyUtf8(env, napiPersistent, NapiNames::FileSystemCacheConfiguration::PathToFolder);
    if (pathToFolder.empty()) {
        return Result::Error(Errors::Interface::NoPathToStorage(), Error::InvalidParameter);
    }
    CacheConfiguration configuration;
    configuration.persistent.pathToFolder = pathToFolder;

    if (auto result = GetOptionalSizeValue(env, napiConfiguration, NapiNames::CacheConfiguration::MaxItems); !result) {
        return Result::Error(result);
    } else {
        configuration.maxItems = result.Value();
    }
    if (auto result = GetOptionalSizeValue(env, napiConfiguration, NapiNames::CacheConfiguration::MaxSize); !result) {
        return Result::Error(result);
    } else {
        configuration.maxSize = result.Value();
    }

    auto napiInMemory = NapiUtils::GetNamedProperty(env, napiConfiguration, NapiNames::CacheConfiguration::InMemory);
    if (NapiUtils::GetValueType(env, napiInMemory) == napi_object) {
        MemoryCacheConfiguration inMemory;

        if (auto result = GetOptionalSizeValue(env, napiInMemory, NapiNames::InMemoryCacheConfiguration::MaxItems);
            !result) {
            return Result::Error(result);
        } else {
            inMemory.maxItems = result.Value();
        }
        if (auto result = GetOptionalSizeValue(env, napiInMemory, NapiNames::InMemoryCacheConfiguration::MaxSize);
            !result) {
            return Result::Error(result);
        } else {
            inMemory.maxSize = result.Value();
        }
        configuration.inMemory = inMemory;
    }

    auto napiExpirationPolicy =
        NapiUtils::GetNamedProperty(env, napiConfiguration, NapiNames::CacheConfiguration::DefaultExpirationPolicy);
    if (NapiUtils::GetValueType(env, napiExpirationPolicy) == napi_object) {
        configuration.defaultExpirationPolicy = ParseExpirationPolicy(env, napiExpirationPolicy);
    }

    return Result::Success(configuration);
}

napi_value ExtractCookiesFromNapiHeaders(napi_env env, napi_value napiHeaders)
{
    if (NapiUtils::GetValueType(env, napiHeaders) != napi_object) {
        return NapiUtils::GetUndefined(env);
    }

    auto napiCookiesHeader = NapiUtils::GetNamedProperty(env, napiHeaders, NapiNames::SetCookieHeader);

    std::vector<std::string> cookieStrings;
    if (NapiUtils::GetValueType(env, napiCookiesHeader) == napi_string) {
        cookieStrings.push_back(NapiUtils::GetStringFromValueUtf8(env, napiCookiesHeader));
    } else if (NapiUtils::IsArray(env, napiCookiesHeader)) {
        auto length = NapiUtils::GetArrayLength(env, napiCookiesHeader);
        for (uint32_t i = 0; i < length; ++i) {
            auto napiCookie = NapiUtils::GetArrayElement(env, napiCookiesHeader, i);
            cookieStrings.push_back(NapiUtils::GetStringFromValueUtf8(env, napiCookie));
        }
    }

    std::list<ResponseCookies> cookies;
    for (const auto &cookieString : cookieStrings) {
        if (!cookieString.empty()) {
            cookies.emplace_back(ResponseCookies::ParseFromString(cookieString));
        }
    }

    return MakeResponseCookies(env, cookies);
}

} // namespace OHOS::NetStackExt::Rcp::Cache
