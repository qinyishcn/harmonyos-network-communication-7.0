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

#include "napi_response_cache.h"

#include "napi_cache_entities_parser.h"
#include "napi_cache_call_context.h"
#include "napi_cache_callback_context.h"

#include "js_native_api.h"
#include "js_native_api_types.h"
#include "napi/native_common.h"

#include "napi_parser.h"
#include "napi_utils.h"
#include "rcp_native_log.h"

#include "rcp/cache/async_response_cache.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/cache/response/response_cache.h"

using namespace OHOS::NetStackExt::Rcp::Cache;

namespace OHOS::NetStackExt::Rcp {

static void ReportVoidResult(NapiCallbackContext &callbackContext, const VoidResult &result)
{
    if (result) {
        (void)callbackContext.ResolveDeferred(NapiUtils::GetUndefined(callbackContext.env));
    } else {
        (void)callbackContext.RejectDeferred(result);
    }
}

static void ReportBoolResult(NapiCallbackContext &callbackContext, const BoolResult &result)
{
    if (!result) {
        callbackContext.RejectDeferred(result);
    } else {
        callbackContext.ResolveDeferred(NapiUtils::GetBoolean(callbackContext.env, result.Value()));
    }
}

/**
 * Implements
 *     set(
 *         key: ResponseCacheKey,
 *         response: rcp.caching.CachedResponse,
 *         expirationPolicy?: rcp.caching.ExpirationPolicy
 *     ): Promise<void>;
 */
static napi_value Set(napi_env env, napi_callback_info info)
{
    constexpr int minParamNum = 2;
    constexpr int maxParamNum = 3;

    constexpr int keyIndex = 0;
    constexpr int responseIndex = 1;
    constexpr int expirationPolicyIndex = 2;

    auto callContextResult = GetNapiCallContext<minParamNum, maxParamNum>(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }
    auto &callContext = callContextResult.Value();
    if (NapiUtils::GetValueType(env, callContext[keyIndex]) != napi_object) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::NoKey());
    }
    if (NapiUtils::GetValueType(env, callContext[responseIndex]) != napi_object) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::NoResponse());
    }

    auto keyParseResult = ParseKey(env, callContext[keyIndex]);
    if (!keyParseResult) {
        return ThrowNapiError(env, keyParseResult.errorCode, keyParseResult.errorMessage);
    }

    auto response = ParseResponse(env, callContext.parameters[responseIndex]);

    std::optional<ExpirationPolicy> expirationPolicy =
        callContext.Size() > expirationPolicyIndex &&
                NapiUtils::GetValueType(env, callContext[expirationPolicyIndex]) == napi_object
            ? ParseExpirationPolicy(env, callContext[expirationPolicyIndex])
            : std::optional<ExpirationPolicy>();

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);
    auto setCallback = [callbackContext](const VoidResult &setResult) {
        callbackContext->CallThreadsafeFunction(
            [setResult, callbackContext]() { ReportVoidResult(*callbackContext, setResult); });
    };

    const auto &key = keyParseResult.Value();
    if (expirationPolicy) {
        callContext.nativeCache->Set(key, response, expirationPolicy.value(), setCallback);
    } else {
        callContext.nativeCache->Set(key, response, setCallback);
    }

    return callbackContext->promise;
}

/**
 * Implements
 *     getRecord(key: ResponseCacheKey): Promise<ResponseCacheRecord>;
 */
static napi_value Get(napi_env env, napi_callback_info info)
{
    constexpr int keyIndex = 0;
    constexpr int minParamNum = 1;
    constexpr int maxParamNum = 1;

    auto callContextResult = GetNapiCallContext<minParamNum, maxParamNum>(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }

    auto &callContext = callContextResult.Value();
    if (NapiUtils::GetValueType(env, callContext[keyIndex]) != napi_object) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::NoKey());
    }

    auto napiKey = callContext[keyIndex];
    auto keyParseResult = ParseKey(env, napiKey);
    if (!keyParseResult) {
        return ThrowNapiError(env, keyParseResult.errorCode, keyParseResult.errorMessage);
    }

    auto keyReference = NapiUtils::CreateReference(env, napiKey);

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);

    auto reportGetRecordResult = [callbackContext, keyReference](const ResponseCache::GetResult &getResult) -> void {
        napi_value napiKey = nullptr;
        napi_get_reference_value(callbackContext->env, keyReference, &napiKey);
        (void)napi_delete_reference(callbackContext->env, keyReference);

        if (getResult) {
            auto &cachedResponse = getResult.Value();
            auto napiResult = cachedResponse ? CreateNapiRecord(callbackContext->env, napiKey, cachedResponse)
                                             : NapiUtils::GetUndefined(callbackContext->env);
            callbackContext->ResolveDeferred(napiResult);
        } else {
            callbackContext->RejectDeferred(getResult);
        }
    };

    auto getCallback = [callbackContext, reportGetRecordResult](const ResponseCache::GetResult &record) {
        callbackContext->CallThreadsafeFunction([reportGetRecordResult, record]() { reportGetRecordResult(record); });
    };

    callContext.nativeCache->Get(keyParseResult.Value(), getCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     close(): Promise<void>;
 */
static napi_value Close(napi_env env, napi_callback_info info)
{
    RCP_LOGD("[CACHENAPI] Close");

    auto callContextResult = GetNapiCallContext(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);

    auto reportCloseResult = [callbackContext]() -> void {
        callbackContext->ResolveDeferred(NapiUtils::GetUndefined(callbackContext->env));
    };

    auto closeCallback = [callbackContext, reportCloseResult](const VoidResult &closeResult) {
        callbackContext->CallThreadsafeFunction([reportCloseResult, closeResult]() { reportCloseResult(); });
    };

    auto &callContext = callContextResult.Value();
    callContext.nativeCache->Close(closeCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     getState(): Promise<rcp.caching.CacheState>;
 */
static napi_value GetState(napi_env env, napi_callback_info info)
{
    auto callContextResult = GetNapiCallContext(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);

    auto reportGetStateResult = [callbackContext](const OperationResult<CacheState> &getStateResult) -> void {
        if (getStateResult) {
            callbackContext->ResolveDeferred(CreateNapiState(callbackContext->env, getStateResult.Value()));
        } else {
            callbackContext->RejectDeferred(getStateResult);
        }
    };

    auto stateCallback = [callbackContext, reportGetStateResult](const OperationResult<CacheState> &getStateResult) {
        callbackContext->CallThreadsafeFunction(
            [reportGetStateResult, getStateResult]() { reportGetStateResult(getStateResult); });
    };

    auto &callContext = callContextResult.Value();
    callContext.nativeCache->GetState(stateCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     remove(key: ResponseCacheKey): Promise<boolean>;
 */
static napi_value Remove(napi_env env, napi_callback_info info)
{
    constexpr int keyIndex = 0;
    constexpr int minParamNum = 1;
    constexpr int maxParamNum = 1;

    auto callContextResult = GetNapiCallContext<minParamNum, maxParamNum>(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }
    auto &callContext = callContextResult.Value();

    if (NapiUtils::GetValueType(env, callContext[keyIndex]) != napi_object) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::NoKey());
    }

    auto napiKey = callContext[keyIndex];
    auto keyParseResult = ParseKey(env, napiKey);
    if (!keyParseResult) {
        return ThrowNapiError(env, keyParseResult.errorCode, keyParseResult.errorMessage);
    }

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);
    auto removeCallback = [callbackContext](const BoolResult &removeResult) {
        callbackContext->CallThreadsafeFunction(
            [callbackContext, removeResult]() { ReportBoolResult(*callbackContext, removeResult); });
    };

    callContext.nativeCache->Remove(keyParseResult.Value(), removeCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     removeMultiple(url: URLOrString, matchKind: UrlMatchKind, method?: HttpMethod): Promise<boolean>;
 */
static napi_value RemoveMultiple(napi_env env, napi_callback_info info)
{
    constexpr int urlIndex = 0;
    constexpr int matchKindIndex = 1;
    constexpr int methodIndex = 2;
    constexpr int minParamNum = 2;
    constexpr int maxParamNum = 3;

    auto callContextResult = GetNapiCallContext<minParamNum, maxParamNum>(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }
    auto &callContext = callContextResult.Value();

    auto urlPraseResult = ParseUrl(env, callContext[urlIndex]);
    if (!urlPraseResult) {
        return ThrowNapiError(env, urlPraseResult.errorCode, urlPraseResult.errorMessage);
    }

    auto urlMatchKindParseResult = ParseUrlMatchKind(env, callContext[matchKindIndex]);
    if (!urlMatchKindParseResult) {
        return ThrowNapiError(env, urlMatchKindParseResult.errorCode, urlMatchKindParseResult.errorMessage);
    }

    auto method =
        callContext.Size() > methodIndex && NapiUtils::GetValueType(env, callContext[methodIndex]) == napi_string
            ? NapiUtils::GetStringFromValueUtf8(env, callContext[methodIndex])
            : std::optional<std::string>();

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);
    auto removeCallback = [callbackContext](const BoolResult &removeResult) {
        callbackContext->CallThreadsafeFunction(
            [callbackContext, removeResult]() { ReportBoolResult(*callbackContext, removeResult); });
    };

    callContext.nativeCache->RemoveMultiple(urlPraseResult.Value(), urlMatchKindParseResult.Value(),
                                            method.value_or(""), removeCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     clear(): Promise<void>;
 */
static napi_value Clear(napi_env env, napi_callback_info info)
{
    RCP_LOGD("[CACHENAPI] Clear");

    auto callContextResult = GetNapiCallContext(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }

    auto callbackContext = std::make_shared<NapiCallbackContext>(env);
    auto clearCallback = [callbackContext](const VoidResult &clearResult) {
        callbackContext->CallThreadsafeFunction(
            [callbackContext, clearResult]() { ReportVoidResult(*callbackContext, clearResult); });
    };

    auto &callContext = callContextResult.Value();
    callContext.nativeCache->Clear(clearCallback);

    return callbackContext->promise;
}

/**
 * Implements
 *     dump(): Promise<CachedResponse[]>;
 */
static napi_value Dump(napi_env env, napi_callback_info info)
{
    RCP_LOGD("[CACHENAPI] Dump");

    auto callContextResult = GetNapiCallContext(env, info);
    if (!callContextResult) {
        return ThrowNapiError(env, callContextResult.errorCode, callContextResult.errorMessage);
    }
    auto callbackContext = std::make_shared<NapiCallbackContext>(env);

    auto reportDumpResult = [callbackContext](const ResponseCache::DumpResult &dumpResult) -> void {
        if (dumpResult) {
            callbackContext->ResolveDeferred(CreateNapiDump(callbackContext->env, dumpResult.Value()));
        } else {
            callbackContext->RejectDeferred(dumpResult);
        }
    };

    auto dumpCallback = [callbackContext, reportDumpResult](const ResponseCache::DumpResult &dumpResult) {
        callbackContext->CallThreadsafeFunction([reportDumpResult, dumpResult]() { reportDumpResult(dumpResult); });
    };

    auto &callContext = callContextResult.Value();
    callContext.nativeCache->Dump(dumpCallback);

    return callbackContext->promise;
}

static napi_property_descriptor proxyToCacheFunctions[] = {
    DECLARE_NAPI_FUNCTION("set", Set),       DECLARE_NAPI_FUNCTION("get", Get),
    DECLARE_NAPI_FUNCTION("close", Close),   DECLARE_NAPI_FUNCTION("getState", GetState),
    DECLARE_NAPI_FUNCTION("remove", Remove), DECLARE_NAPI_FUNCTION("removeMultiple", RemoveMultiple),
    DECLARE_NAPI_FUNCTION("clear", Clear),   DECLARE_NAPI_FUNCTION("dump", Dump)};

napi_value CreateResponseCache(napi_env env, napi_callback_info info)
{
    RCP_LOGD("[CACHENAPI] Create");

    constexpr int configurationIndex = 0;
    constexpr int minParamNum = 1;
    constexpr int maxParamNum = 1;

    size_t paramsCount = maxParamNum;
    napi_value params[maxParamNum] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < minParamNum) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::NoConfiguration());
    }

    if (NapiUtils::GetValueType(env, params[configurationIndex]) != napi_object) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::IncorrectType());
    }

    auto createConfigurationResult = ParseCacheConfiguration(env, params[configurationIndex]);
    if (!createConfigurationResult) {
        return ThrowNapiError(env, createConfigurationResult.errorCode, createConfigurationResult.errorMessage);
    }

    auto &configuration = createConfigurationResult.Value();

    auto cache =
        std::make_unique<std::shared_ptr<AsyncResponseCache>>(AsyncResponseCache::Create(configuration)).release();
    if (!cache) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::CreateCache());
    }

    auto proxyToCache = NapiUtils::CreateObject(env);
    if (!proxyToCache) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::CreateCache());
    }

    auto finalizeResponseCache = +[](napi_env env, void *finalize_data, void *finalize_hint) {
        delete static_cast<std::shared_ptr<AsyncResponseCache> *>(finalize_data);
    };
    if (napi_wrap(env, proxyToCache, cache, finalizeResponseCache, nullptr, nullptr) != napi_ok) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::CreateCache());
    }
    if (napi_define_properties(env, proxyToCache, std::size(proxyToCacheFunctions), proxyToCacheFunctions) != napi_ok) {
        return ThrowNapiError(env, Error::InvalidParameter, Errors::Interface::CreateCache());
    }

    return proxyToCache;
}

napi_value GetResponseCacheCount(napi_env env, napi_callback_info)
{
    auto count = AsyncResponseCache::GetCacheCount();
    return NapiUtils::CreateUint32(env, count);
}

/**
 * Implements
 *     extractCookies(headers: ResponseHeaders): ResponseCookie[];
 */
napi_value ExtractCookies(napi_env env, napi_callback_info info)
{
    constexpr int headersIndex = 0;
    constexpr int minParamNum = 1;
    constexpr int maxParamNum = 1;

    size_t paramsCount = maxParamNum;
    napi_value params[maxParamNum] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < minParamNum) {
        return NapiUtils::GetUndefined(env);
    }

    return ExtractCookiesFromNapiHeaders(env, params[headersIndex]);
}

/**
 * Implements
 *     getMaxAutoRedirects(): number;
 */
napi_value GetMaxAutoRedirects(napi_env env, napi_callback_info)
{
    return NapiUtils::CreateUint32(env, TransferConfiguration().maxAutoRedirects);
}

} // namespace OHOS::NetStackExt::Rcp
