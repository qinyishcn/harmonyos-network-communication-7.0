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

#include "napi_callback_parser.h"

#include <threads.h>
#include <utility>

#include "napi_manager.h"
#include "napi_utils.h"
#include "napi_data_requester.h"
#include "napi_data_recorder.h"

namespace OHOS::NetStackExt::Rcp {

static constexpr const size_t MAX_PARAM_NUM = 64;

OnDataReceiveExtCallback MakeOnDataReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }

    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    NapiUtils::CallJsFunctionAtNativeThreadContext napiContext{
        env, ref, threadSafeFunc, [env, fetchId] { return NapiManager::GetInstance(env)->FetchIdIsValid(fetchId); },
        moduleId};
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    return [napiContext, currentThreadId](const std::shared_ptr<std::string> &data,
                                          DeferredDataReceiveCallbackResultCallback deferredResultCallback) -> void {
        auto recorder = std::make_shared<NapiDataRecorder>(napiContext);
        recorder->RecordData(data, std::move(deferredResultCallback), currentThreadId);
    };
}

OnProgressCallback MakeOnProgressCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId, currentThreadId](uint64_t totalSize,
                                                                          uint64_t transferredSize) -> int {
        auto hvHandler = [env, fetchId, totalSize, transferredSize, ref]() {
            if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
                return;
            }
            auto func = NapiUtils::GetReference(env, ref);
            if (NapiUtils::GetValueType(env, func) != napi_function) {
                return;
            }
            // totalSize and transferredSize
            napi_value argv[] = {NapiUtils::CreateUint32(env, totalSize),
                                 NapiUtils::CreateUint32(env, transferredSize)};
            NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, sizeof(argv) / sizeof(argv[0]), argv);
        };

        if (CommonUtils::GetCurrentThreadId() != currentThreadId) {
            NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, hvHandler, moduleId,
                                                  NapiUtils::DefaultCallbackPriority + 1);
        } else {
            hvHandler();
        }

        return 0;
    };
}

napi_value MakeResponseHeaders(napi_env env, const std::shared_ptr<Headers> &headers)
{
    if (!headers) {
        return NapiUtils::GetUndefined(env);
    }
    napi_value headersNapi = NapiUtils::CreateObject(env);
    for (const auto &[k, v] : *headers) {
        if (v.empty()) {
            NapiUtils::SetStringPropertyUtf8(env, headersNapi, k, "");
            continue;
        }
        if (v.size() == 1) {
            NapiUtils::SetStringPropertyUtf8(env, headersNapi, k, v[0]);
            continue;
        }
        napi_value thisHeaderNapi = NapiUtils::CreateArray(env, v.size());
        size_t index = 0;
        for (const auto &s : v) {
            NapiUtils::SetArrayElement(env, thisHeaderNapi, index, NapiUtils::CreateStringUtf8(env, s));
            ++index;
        }
        NapiUtils::SetNamedProperty(env, headersNapi, k, thisHeaderNapi);
    }
    return headersNapi;
}

OnHeaderReceiveCallback MakeOnHeaderReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId](const std::shared_ptr<Headers> &headers) -> size_t {
        auto hvHandler = [env, fetchId, headers, ref]() {
            if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
                return;
            }
            auto func = NapiUtils::GetReference(env, ref);
            if (NapiUtils::GetValueType(env, func) != napi_function || headers->empty()) {
                return;
            }
            auto headersNapi = MakeResponseHeaders(env, headers);
            NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, 1, &headersNapi);
        };
        NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, hvHandler, moduleId,
                                              NapiUtils::DefaultCallbackPriority + 1);
        return 0;
    };
}

napi_value MakeTimeInfo(napi_env env, const std::optional<TimeInfo> &timeInfo)
{
    if (!timeInfo.has_value()) {
        return NapiUtils::GetUndefined(env);
    }
    napi_value timeInfoNapi = NapiUtils::CreateObject(env);
    constexpr double microsInMillis = 1000;
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "nameLookupTimeMs",
                                 timeInfo.value().nameLookUpTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "connectTimeMs", timeInfo.value().connectTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "tlsHandshakeTimeMs",
                                 timeInfo.value().tlsHandshakeTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "preTransferTimeMs",
                                 timeInfo.value().preTransferTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "startTransferTimeMs",
                                 timeInfo.value().startTransferTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "totalTimeMs", timeInfo.value().totalTime / microsInMillis);
    NapiUtils::SetDoubleProperty(env, timeInfoNapi, "redirectTimeMs", timeInfo.value().redirectTime / microsInMillis);
    return timeInfoNapi;
}

OnTimeInfoCallback MakeOnTimeInfoCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId,
            currentThreadId](const std::optional<TimeInfo> &timeInfo) -> void {
        auto hvHandler = [env, fetchId, timeInfo, ref]() {
            if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
                return;
            }
            auto func = NapiUtils::GetReference(env, ref);
            if (NapiUtils::GetValueType(env, func) != napi_function) {
                return;
            }
            auto timeInfoNapi = MakeTimeInfo(env, timeInfo);
            NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, 1, &timeInfoNapi);
        };

        if (CommonUtils::GetCurrentThreadId() != currentThreadId) {
            NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, hvHandler, moduleId);
        } else {
            hvHandler();
        }
    };
}

OnStatusCodeReceiveCallback MakeOnStatusCodeReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId, currentThreadId](uint32_t statusCode) -> void {
        auto hvHandler = [env, fetchId, statusCode, ref]() {
            if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
                return;
            }
            auto func = NapiUtils::GetReference(env, ref);
            if (NapiUtils::GetValueType(env, func) != napi_function) {
                return;
            }
            auto statusCodeNapi = NapiUtils::CreateUint32(env, statusCode);
            NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, 1, &statusCodeNapi);
        };

        if (CommonUtils::GetCurrentThreadId() != currentThreadId) {
            NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, hvHandler, moduleId);
        } else {
            hvHandler();
        }
    };
}

OnVoidCallback MakeOnVoidCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId, currentThreadId]() -> void {
        auto asyncHandler = [env, ref, fetchId]() {
            if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
                return;
            }
            auto closeScope = [env](napi_handle_scope scope) { NapiUtils::CloseScope(env, scope); };
            std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(NapiUtils::OpenScope(env), closeScope);
            auto func = NapiUtils::GetReference(env, ref);
            if (NapiUtils::GetValueType(env, func) != napi_function) {
                return;
            }
            NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, 0, nullptr);
        };
        if (CommonUtils::GetCurrentThreadId() != currentThreadId) {
            NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, asyncHandler, moduleId);
        } else {
            asyncHandler();
        }
    };
}

ExclusionFunction MakeExclusionFunction(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    /* rcp.cpp: FetchBySession -> http_session: Fetch -> curl_request_proxy.cpp: RunRequest
     * -> curl_request_parser.cpp: SetProxyConfiguration -> configuration.cpp: MatchExclusion
     * So, this function runs in Ts thread
     * */
    return [env, fetchId, ref](const Url &url) -> bool {
        if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
            return false;
        }
        auto closeScope = [env](napi_handle_scope scope) { NapiUtils::CloseScope(env, scope); };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(NapiUtils::OpenScope(env), closeScope);
        auto func = NapiUtils::GetReference(env, ref);
        if (NapiUtils::GetValueType(env, func) != napi_function) {
            return false; // default use proxy
        }
        std::vector<napi_value> argv = {NapiUtils::CreateStringUtf8(env, url)};
        auto value = NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, argv.size(), argv.data());
        return NapiUtils::GetBooleanFromValue(env, value);
    };
}

DynamicDnsRule MakeDynamicDnsRule(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }

    /* rcp.cpp: FetchBySession -> http_session: Fetch -> curl_request_proxy.cpp: RunRequest
     * -> curl_request_parser.cpp: SetDnsOptions -> curl_dns_rule.cpp: ParseDynamicDnsRule
     * So, this function runs in Ts thread
     * */
    return [env, fetchId, ref](const std::string &host, uint16_t port) -> std::vector<std::string> {
        if (!ref || !NapiManager::GetInstance(env)->FetchIdIsValid(fetchId)) {
            return {};
        }
        auto closeScope = [env](napi_handle_scope scope) { NapiUtils::CloseScope(env, scope); };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(NapiUtils::OpenScope(env), closeScope);
        auto func = NapiUtils::GetReference(env, ref);
        if (NapiUtils::GetValueType(env, func) != napi_function) {
            return {};
        }
        std::vector<napi_value> argv;
        argv.emplace_back(NapiUtils::CreateStringUtf8(env, host));
        argv.emplace_back(NapiUtils::CreateUint32(env, port));
        auto value = NapiUtils::CallFunction(env, NapiUtils::GetUndefined(env), func, argv.size(), argv.data());
        if (!NapiUtils::IsArray(env, value)) {
            return {};
        }
        std::vector<std::string> idAddresses;
        auto length = NapiUtils::GetArrayLength(env, value);
        for (uint32_t i = 0; i < length; ++i) {
            auto ipNapi = NapiUtils::GetArrayElement(env, value, i);
            auto ip = NapiUtils::GetStringFromValueUtf8(env, ipNapi);
            if (!ip.empty()) {
                idAddresses.emplace_back(ip);
            }
        }
        return idAddresses;
    };
}

GetDataExtCallback MakeGetDataCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    NapiUtils::CallJsFunctionAtNativeThreadContext napiContext{
        env, ref, threadSafeFunc, [env, fetchId] { return NapiManager::GetInstance(env)->FetchIdIsValid(fetchId); },
        moduleId};

    auto requester = std::make_shared<NapiDataRequester>(napiContext);
    return [requester](size_t maxSize, long timeoutMs,
                       DeferredDataRequestResultCallback deferredResultCallback) -> DataRequestResult {
        auto result = requester->RequestData(maxSize, timeoutMs, std::move(deferredResultCallback));
        return result;
    };
}

static napi_value ValidationCallbackThen(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {};
    void *data = nullptr;
    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        return NapiUtils::GetUndefined(env);
    }
    if (data == nullptr) {
        return NapiUtils::GetUndefined(env);
    }
    auto promise = reinterpret_cast<std::promise<bool> *>(data);
    if (paramsCount == 0 || NapiUtils::GetValueType(env, params[0]) != napi_boolean) {
        promise->set_value(false);
        return NapiUtils::GetUndefined(env);
    }
    promise->set_value(NapiUtils::GetBooleanFromValue(env, params[0]));
    return NapiUtils::GetUndefined(env);
}

static napi_value ValidationCallbackCatch(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {};
    void *data = nullptr;
    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        return NapiUtils::GetUndefined(env);
    }
    (void)params;
    (void)paramsCount;
    if (data == nullptr) {
        return NapiUtils::GetUndefined(env);
    }
    auto promise = reinterpret_cast<std::promise<bool> *>(data);
    promise->set_value(false);
    return NapiUtils::GetUndefined(env);
}

ValidationCallback MakeValidationCallback(napi_env env, napi_ref ref, const std::string &fetchId)
{
    if (ref == nullptr) {
        return {};
    }
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, ref, fetchId, threadSafeFunc, moduleId](const ValidationContext &context) -> bool {
        NapiUtils::CallJsFunctionAtNativeThreadAsyncContext funcContext{
            {env, ref, threadSafeFunc,
             [env, fetchId] { return NapiManager::GetInstance(env)->FetchIdIsValid(fetchId); }, moduleId},
            [env, &context]() -> std::vector<napi_value> {
                if (context.pemCerts.empty()) {
                    return {NapiUtils::GetUndefined(env)};
                }
                auto arr = NapiUtils::CreateArray(env, context.pemCerts.size());
                for (size_t i = 0; i < context.pemCerts.size(); ++i) {
                    NapiUtils::SetArrayElement(env, arr, i, NapiUtils::CreateStringUtf8(env, context.pemCerts[i]));
                }
                auto napiContext = NapiUtils::CreateObject(env);
                NapiUtils::SetNamedProperty(env, napiContext, "pemCerts", arr);
                NapiUtils::SetNamedProperty(env, napiContext, "host", NapiUtils::CreateStringUtf8(env, context.host));
                NapiUtils::SetNamedProperty(env, napiContext, "ip", NapiUtils::CreateStringUtf8(env, context.ip));
                return {napiContext};
            },
            ValidationCallbackThen,
            ValidationCallbackCatch};
        return NapiUtils::CallJsFunctionAtNativeThreadAsync<bool>(funcContext, false);
    };
}
} // namespace OHOS::NetStackExt::Rcp
