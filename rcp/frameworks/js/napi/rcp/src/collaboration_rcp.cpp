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

#include <unistd.h>
#include <syscall.h>

#include "napi/native_node_api.h"
#include "napi_utils.h"
#include "rcp_native_common_utils.h"
#include "rcp_error_utils.h"
#include "rcp_native_log.h"
#include "sendable_parser.h"
#include "scope_destroy_callback.h"
#include "trace_events.h"

#include "napi_callback_parser.h"
#include "napi_manager.h"
#include "napi_parser.h"
#include "napi_response_cache.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp/request.h"
#include "rcp/response.h"
#include "rcp/session.h"
#include "rcp/request_content.h"

#ifndef NODE_RCP
extern const char _binary_collaboration_rcp_js_start[];
extern const char _binary_collaboration_rcp_js_end[];
extern const char _binary_collaboration_rcp_abc_start[];
extern const char _binary_collaboration_rcp_abc_end[];

// if your module name is xxx, the functions is NAPI_xxx_GetJSCode
// if your module name is yyy.xxx, the functions is NAPI_yyy_xxx_GetJSCode
extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_rcp_GetJSCode(const char **buf, int *bufLen)
{
    if (buf != nullptr) {
        *buf = _binary_collaboration_rcp_js_start;
    }

    if (bufLen != nullptr) {
        *bufLen = (int)(_binary_collaboration_rcp_js_end - _binary_collaboration_rcp_js_start);
    }
}
// if your module name is xxx, the functions is NAPI_xxx_GetABCCode
// if your module name is yyy.xxx, the functions is NAPI_yyy_xxx_GetABCCode
extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_rcp_GetABCCode(const char **buf, int *buflen)
{
    if (buf != nullptr) {
        *buf = _binary_collaboration_rcp_abc_start;
    }
    if (buflen != nullptr) {
        *buflen = (int)(_binary_collaboration_rcp_abc_end - _binary_collaboration_rcp_abc_start);
    }
}
#endif

namespace OHOS::NetStackExt::Rcp {
static constexpr const size_t MAX_PARAM_NUM = 64;
static constexpr const size_t PARAM_NUM_TWO = 2;
static thread_local std::unique_ptr<SessionFactory> g_sessionFactory;
static std::atomic_bool g_processorAdded = false;
using SessionAndRequestFunc = std::function<void(const std::string &, const std::string &, napi_value, napi_value)>;
using ResolveArgMaker = std::function<napi_value(napi_env env)>;
static std::shared_ptr<Session> GetSession(napi_env env, const std::string &sessionId, const std::string &identifier);

class ExtResInfoNapiParser : public ExtResInfoParser {
public:
    ExtResInfoNapiParser(napi_env env, napi_value extendInfo, bool plain) : env_(env), extendInfo_(extendInfo)
    {
        plain_ = plain;
    }

private:
    napi_env env_ = nullptr;
    napi_value extendInfo_ = nullptr;
    void SetErrorInfo(const std::string &key, const std::string &value) override;
};

static napi_value HasPermission(napi_env env, napi_callback_info info)
{
    (void)info;
    auto has = CommonUtils::HasInternetPermission();
    return NapiUtils::GetBoolean(env, has);
}

static napi_value RegisterConstructor(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    // Class and ClassName
    if (paramsCount < PARAM_NUM_TWO) {
        return ThrowNapiError(env, Error::Parameter);
    }

    auto classConstructorNapi = params[0];
    auto classNameNapi = params[1];
    auto className = NapiUtils::GetStringFromValueUtf8(env, classNameNapi);
    if (className.empty() && NapiUtils::GetValueType(env, classConstructorNapi) != napi_function) {
        return ThrowNapiError(env, Error::Parameter);
    }
    auto newName = RCP_CLASS_NAME_PREFIX + className;
    auto global = NapiUtils::GetGlobal(env);
    if (NapiUtils::GetValueType(env, global) == napi_undefined) {
        return ThrowNapiError(env, Error::Parameter);
    }

    NapiUtils::SetNamedProperty(env, global, newName, classConstructorNapi);
    return undefined;
}

static napi_value GenerateRequestId(napi_env env, napi_callback_info info)
{
    (void)info;
    return NapiUtils::CreateStringUtf8(env, Request::GenerateId());
}

static napi_value GenerateSessionId(napi_env env, napi_callback_info info)
{
    (void)info;
    return NapiUtils::CreateStringUtf8(env, SessionFactory::GenerateId());
}

static napi_value BindToNativeSession(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount < 1) {
        return ThrowNapiError(env, Error::Parameter);
    }

    auto sessionNapi = params[0];
    if (!NapiUtils::InstanceOfFromName(env, sessionNapi, RCP_HTTP_SESSION)) {
        return ThrowNapiError(env, Error::Parameter);
    }
    auto id = NapiUtils::GetStringPropertyUtf8(env, sessionNapi, "id");
    if (id.empty()) {
        return ThrowNapiError(env, Error::Parameter);
    }

    const auto configPropertyName = "configuration";
    SessionConfiguration sessionConfiguration;
    if (NapiUtils::HasNamedProperty(env, sessionNapi, configPropertyName)) {
        auto napiConfiguration = NapiUtils::GetNamedProperty(env, sessionNapi, configPropertyName);
        (void)SessionConfigurationNapiParser(sessionConfiguration).Parse(env, napiConfiguration);
    }

    const auto isDefaultSession = NapiUtils::GetBooleanProperty(env, sessionNapi, "isDefaultSession");
    if (isDefaultSession) {
        auto session = SessionFactory::GetDefaultSessionRef();
        NapiManager::GetInstance(env)->NotifyNewDefaultSession(id, session);
        return undefined;
    }

    auto session = g_sessionFactory->CreateSession(id, sessionConfiguration);
    session->SetAsyncRunnerFlag();
    auto sessionContext = std::make_shared<SessionContext>(env);
    sessionContext->session = session;
    sessionContext->sessionRef = NapiUtils::CreateReference(env, sessionNapi);
    NapiManager::GetInstance(env)->NotifyNewSession(sessionContext);
    return undefined;
}

static void DoSomethingForSessionAndRequest(napi_env env, napi_callback_info info,
                                            const SessionAndRequestFunc &doSomething)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_RETURN_VOID(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr));
    // Session and Request
    if (paramsCount < PARAM_NUM_TWO) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }

    auto sessionNapi = params[0];
    if (!NapiUtils::InstanceOfFromName(env, sessionNapi, RCP_HTTP_SESSION)) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }

    auto requestNapi = params[1];
    if (!NapiUtils::InstanceOfFromName(env, requestNapi, RCP_REQUEST)) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }

    auto sessionId = NapiUtils::GetStringPropertyUtf8(env, sessionNapi, "id");
    if (sessionId.empty()) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }

    auto requestId = NapiUtils::GetStringPropertyUtf8(env, requestNapi, "id");
    if (requestId.empty()) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }
    doSomething(sessionId, requestId, sessionNapi, requestNapi);
}

void ExtResInfoNapiParser::SetErrorInfo(const std::string &key, const std::string &value)
{
    NapiUtils::SetStringPropertyUtf8(env_, extendInfo_, key, value);
}

static napi_value CreateErrorMessageWithInfo(napi_env env, uint32_t errorCode, const std::string &errorMessage,
                                             const std::optional<ExtendResponseInfo> &info)
{
    napi_value result = CreateNapiRcpError(env, errorCode, errorMessage);
    if (info.has_value()) {
        napi_value extendInfo = NapiUtils::CreateObject(env);
        auto extInfo = info.value();
        ExtResInfoNapiParser parser{env, extendInfo, extInfo.IsPlain()};
        parser.TraverseErrInfo(extInfo, extInfo->errorCode);
        NapiUtils::SetNamedProperty(env, result, "extendInfo", extendInfo);
    }
    return result;
}

static NapiUtils::AsyncCallback MakePromiseCallbackInner(const PromiseCallbackParam &param)
{
    return [env = param.env, deferred = param.deferred, fetchId = param.fetchId, response = param.response,
            errCode = param.errCode, info = param.info]() {
        if (response && response->GetRequest()) {
            response->GetRequest()->GetTrace().Finish();
        }
        auto closeScope = [env](napi_handle_scope scope) { NapiUtils::CloseScope(env, scope); };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(NapiUtils::OpenScope(env), closeScope);
        if (NapiManager::GetInstance(env)->IsRequestDoneOrRejected(fetchId)) {
            NapiManager::GetInstance(env)->NotifyRequestDone(fetchId);
            return;
        }
        if (errCode != 0) {
            auto errString = CurlErrorConvertor::GetErrorString(errCode);
            auto err = CreateErrorMessageWithInfo(env, errCode, errString, info);
            NapiManager::GetInstance(env)->NotifyRequestDone(fetchId);
            napi_reject_deferred(env, deferred, err);
            return;
        }

        if (!response) {
            RCP_LOGE("response null, return Error::Internal");
            auto errString = CommonUtils::GetStringifiedRcpError(Error::Internal);
            auto err = CreateNapiRcpError(env, errCode, errString);
            NapiManager::GetInstance(env)->NotifyRequestDone(fetchId);
            napi_reject_deferred(env, deferred, err);
            return;
        }

        napi_value responseNapi = nullptr;
        auto parseRet = ResponseNapiParser(const_cast<std::shared_ptr<Response> &>(response)).Parse(env, responseNapi);
        NapiManager::GetInstance(env)->NotifyRequestDone(fetchId);
        if (parseRet == napi_ok && responseNapi) {
            napi_resolve_deferred(env, deferred, responseNapi);
        } else {
            auto errString = CommonUtils::GetStringifiedRcpError(Error::Internal);
            auto err = CreateNapiRcpError(env, errCode, errString);
            napi_reject_deferred(env, deferred, err);
        }
    };
}

static ResponseCallbackWithInfo MakePromiseCallback(napi_env env, napi_deferred deferred, const std::string &fetchId)
{
    auto currentThreadId = CommonUtils::GetCurrentThreadId();
    auto threadSafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc(fetchId);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    return [env, deferred, fetchId, threadSafeFunc, moduleId,
            currentThreadId](const std::shared_ptr<Response> &response, uint32_t errCode,
                             const std::optional<ExtendResponseInfo> &info) {
        auto asyncHandler =
            MakePromiseCallbackInner(PromiseCallbackParam{env, deferred, fetchId, response, errCode, info});
        if (CommonUtils::GetCurrentThreadId() != currentThreadId) {
            NapiUtils::NapiCallThreadsafeFunction(env, threadSafeFunc, asyncHandler, moduleId);
        } else {
            asyncHandler();
        }
    };
}

static std::shared_ptr<Session> GetSession(napi_env env, const std::string &sessionId, const std::string &identifier)
{
    std::shared_ptr<Session> session;
    if (!identifier.empty()) {
        RCP_LOGI("switch to default session.");
        session = SessionFactory::GetDefaultSessionRef();
    } else {
        session = NapiManager::GetInstance(env)->GetSessionById(sessionId);
    }
    return session;
}

napi_value FetchBySession(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    napi_deferred deferred = nullptr;
    napi_value promise = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_create_promise(env, &deferred, &promise), undefined);

    auto doFetch = [env, promise, deferred](const std::string &sessionId, const std::string &requestId,
                                            napi_value sessionNapi, napi_value requestNapi) {
        auto identifier = NapiUtils::GetStringPropertyUtf8(env, sessionNapi, "cookiesIdentifier");
        auto session = GetSession(env, sessionId, identifier);
        if (!session) {
            ThrowNapiError(env, Error::Internal);
            return;
        }
        auto fetchId = NapiManager::MakePromiseId(sessionId, requestId);
        auto napiResponseCallback = MakePromiseCallback(env, deferred, fetchId);
        auto request = std::make_shared<Request>(requestId, "");
        request->SetCookiesIdentifier(std::move(identifier));
        auto fetchContext = std::make_shared<FetchContext>(env, request, promise, requestNapi, fetchId);
        fetchContext->deferred = deferred;
        // we should also keep the reference of promise, use id to manager it
        auto parseRet = NapiManager::GetInstance(env)->NotifyFetch(fetchId, requestNapi, fetchContext);
        if (parseRet != 0) {
            RCP_LOGE("Parse failed");
        }
        auto sessionPathPreference = session->GetConfiguration().sessionPathPreference;
        if (sessionPathPreference == SessionPathPreference::AUTO) {
            request->SetSessionPathPreference(PathPreference::AUTO);
        } else if (sessionPathPreference == SessionPathPreference::CELLULAR_IF_COULD) {
            request->SetSessionPathPreference(PathPreference::CELLULAR_IF_COULD);
        } else if (sessionPathPreference == SessionPathPreference::MPTCP) {
            request->SetSessionPathPreference(PathPreference::MPTCP);
        } else {
            RCP_LOGE("Ignore this Branch, sessionPathPreference type is invalid");
            ThrowNapiError(env, Error::InvalidParameter);
            return;
        }
        const std::string stageFetch = CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::FETCH, request->GetUrl());
        request->GetTrace().Tracepoint(stageFetch);
        session->FetchWithInfo(request, napiResponseCallback);
    };
    DoSomethingForSessionAndRequest(env, info, doFetch);
    return promise;
}

static napi_value CancelRequestForSession(napi_env env, napi_callback_info info)
{
    auto doCancel = [env](const std::string &sessionId, const std::string &requestId, napi_value sessionNapi,
                          napi_value requestNapi) {
        (void)requestNapi;
        auto identifier = NapiUtils::GetStringPropertyUtf8(env, sessionNapi, "cookiesIdentifier");
        auto session = GetSession(env, sessionId, identifier);
        if (session) {
            NapiManager::GetInstance(env)->NotifyCancel(sessionId, requestId, session);
        }
    };
    DoSomethingForSessionAndRequest(env, info, doCancel);
    return NapiUtils::GetUndefined(env);
}

static napi_value BoundaryLengthValid(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_number) {
        return undefined;
    }
    uint32_t boundaryLengthNapi = NapiUtils::GetUint32FromValue(env, params[0]);
    uint32_t boundaryLength = MultipartForm::BoundaryMaxLength();
    return NapiUtils::GetBoolean(env, boundaryLengthNapi <= boundaryLength);
}

static napi_value GetTlsRangeVersion(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    std::string tlsRangeVersionNapi = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    TlsVersion tlsRangeVersion = ConvertTlsVersion(tlsRangeVersionNapi);
    return NapiUtils::CreateUint32(env, static_cast<uint32_t>(tlsRangeVersion));
}

static napi_value GetNativeNoNetError(napi_env env, napi_callback_info)
{
    static constexpr size_t errNum = 3;
    static constexpr const char *errors[errNum] = {
        NetworkErrorBuilder::NETWORK_ERROR_STREAM_NO_NET,
        NetworkErrorBuilder::NETWORK_ERROR_REQ_NO_NET,
        NetworkErrorBuilder::NETWORK_ERROR_RESP_NO_NET,
    };
    napi_value errorArr = NapiUtils::CreateArray(env, errNum);
    for (uint32_t index = 0; index < static_cast<uint32_t>(errNum); ++index) {
        NapiUtils::SetArrayElement(env, errorArr, index, NapiUtils::CreateStringUtf8(env, errors[index]));
    }
    return errorArr;
}

static napi_value GetNativeNetworkErrorPrefix(napi_env env, napi_callback_info)
{
    return NapiUtils::CreateStringUtf8(env, NetworkErrorBuilder::NETWORK_ERROR);
}

static napi_value ConvertSendable(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount < 1) {
        return undefined;
    }
    auto responseNapi = params[0];
    return SendableParser::ResponseConvertSendable(env, responseNapi);
}

static NapiUtils::AsyncCallback MakeAsyncCallback(napi_env env, napi_ref promiseRef, napi_deferred deferred,
                                                  Error errCode, ResolveArgMaker &&argMaker)
{
    return [env, promiseRef, deferred, errCode, maker = std::move(argMaker)]() mutable {
        if (errCode == NoErr) {
            napi_resolve_deferred(env, deferred, maker(env));
        } else {
            auto errString = CommonUtils::GetStringifiedRcpError(errCode);
            auto err = CreateNapiRcpError(env, errCode, errString);
            napi_reject_deferred(env, deferred, err);
        }
        NapiUtils::DeleteReference(env, promiseRef);
    };
}

static GetCookiesCallback MakeGetCookiesCallback(napi_env env, napi_value promise, napi_deferred deferred)
{
    auto promiseRef = NapiUtils::CreateReference(env, promise);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    auto threadSafe = NapiManager::GetInstance(env)->GetThreadsafeFunc();
    return [env, promiseRef, deferred, threadSafe, moduleId](std::list<ResponseCookies> &&cookies, Error errCode) {
        auto argMaker = [responseCookies = std::move(cookies)](napi_env env) -> napi_value {
            return MakeResponseCookies(env, responseCookies);
        };
        auto async = MakeAsyncCallback(env, promiseRef, deferred, errCode, std::move(argMaker));
        NapiUtils::NapiCallThreadsafeFunction(env, threadSafe, async, moduleId);
    };
}

static SetCookiesCallback MakeSetCookiesCallback(napi_env env, napi_value promise, napi_deferred deferred)
{
    auto promiseRef = NapiUtils::CreateReference(env, promise);
    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    auto threadSafe = NapiManager::GetInstance(env)->GetThreadsafeFunc();
    return [env, promiseRef, deferred, threadSafe, moduleId](Error errCode) {
        auto argMaker = [](napi_env env) -> napi_value { return NapiUtils::GetUndefined(env); };
        auto async = MakeAsyncCallback(env, promiseRef, deferred, errCode, std::move(argMaker));
        NapiUtils::NapiCallThreadsafeFunction(env, threadSafe, async, moduleId);
    };
}

static napi_value CookiesAction(napi_env env, napi_callback_info info, size_t expectParamCount,
                                std::function<void(napi_env, napi_value, napi_deferred, std::shared_ptr<Session> &&,
                                                   napi_value params[MAX_PARAM_NUM])> &&action)
{
    auto undefined = NapiUtils::GetUndefined(env);
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != expectParamCount) {
        RCP_LOGE("SetCookies param num err.");
        return undefined;
    }

    napi_deferred deferred = nullptr;
    napi_value promise = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_create_promise(env, &deferred, &promise), undefined);

    action(env, promise, deferred, SessionFactory::GetDefaultSessionRef(), params);
    return promise;
}

static napi_value SetCookies(napi_env env, napi_callback_info info)
{
    auto action = [](napi_env env, napi_value promise, napi_deferred deferred, std::shared_ptr<Session> &&session,
                     napi_value params[MAX_PARAM_NUM]) -> void {
        auto callback = MakeSetCookiesCallback(env, promise, deferred);
        std::list<ResponseCookies> cookies;
        GetResponseCookiesFromValue(env, params[0], cookies);
        auto identifier = NapiUtils::GetStringFromValueUtf8(env, params[1]);
        session->SetCookies(std::move(identifier), std::move(cookies), std::move(callback));
    };
    return CookiesAction(env, info, PARAM_NUM_TWO, std::move(action));
}

napi_value GetCookies(napi_env env, napi_callback_info info)
{
    auto action = [](napi_env env, napi_value promise, napi_deferred deferred, std::shared_ptr<Session> &&session,
                     napi_value params[MAX_PARAM_NUM]) -> void {
        auto callback = MakeGetCookiesCallback(env, promise, deferred);
        auto identifier = NapiUtils::GetStringFromValueUtf8(env, params[0]);
        session->GetCookies(std::move(identifier), std::move(callback));
    };
    return CookiesAction(env, info, 1, std::move(action));
}

static void DoSomethingForSession(napi_env env, napi_callback_info info,
                                  const std::function<void(const std::shared_ptr<Session> &)> &doSomething)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    RCP_NAPI_CALL_RETURN_VOID(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr));
    // Session
    if (paramsCount < 1) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }
    auto sessionNapi = params[0];
    if (!NapiUtils::InstanceOfFromName(env, sessionNapi, RCP_HTTP_SESSION)) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }

    auto id = NapiUtils::GetStringPropertyUtf8(env, sessionNapi, "id");
    if (id.empty()) {
        ThrowNapiError(env, Error::Parameter);
        return;
    }
    auto session = NapiManager::GetInstance(env)->GetSessionById(id);
    doSomething(session);
}

static napi_value CancelSession(napi_env env, napi_callback_info info)
{
    auto doCancel = [env](const std::shared_ptr<Session> &session) {
        if (session) {
            NapiManager::GetInstance(env)->NotifyCancel(session->GetId());
        }
    };
    DoSomethingForSession(env, info, doCancel);
    return NapiUtils::GetUndefined(env);
}

static napi_value CleanNativeDefaultSession(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    const std::string sessionId = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    NapiManager::GetInstance(env)->NotifyCloseByDefaultSession(sessionId);
    return NapiUtils::GetUndefined(env);
}

static napi_value CloseSession(napi_env env, napi_callback_info info)
{
    auto doClose = [env](const std::shared_ptr<Session> &session) {
        if (session) {
            NapiManager::GetInstance(env)->NotifyClose(session->GetId());
        }
    };
    DoSomethingForSession(env, info, doClose);
    return NapiUtils::GetUndefined(env);
}

napi_value ParserAuthChallengeInfo(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    std::string challengeInfoStr = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    std::vector<std::unordered_map<std::string, std::string>> challenges;
    CommonUtils::AuthChallenge::ParseAuthHeader(challengeInfoStr, challenges);
    return NapiAuthChallengeInfo(env, challenges);
}

static napi_value CreateParentDirectory(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    auto path = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    auto res = CommonUtils::CreateParentDirectory(path);
    return NapiUtils::GetBoolean(env, res);
}

static napi_value PathExists(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    auto path = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    return NapiUtils::GetBoolean(env, CommonUtils::PathExists(path));
}

static napi_value PathResolve(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    auto path = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    return NapiUtils::CreateStringUtf8(env, CommonUtils::PathResolve(path));
}

static napi_value GetError(napi_env env, napi_callback_info info)
{
    static std::map<std::string, Error> nameToCodeMap{
        {"parameter", Error::Parameter},
        {"permissionDenied", Error::PermissionDenied},
        {"sessionComesMaxSize", Error::SessionComesMaxSize},
        {"sessionClosed", Error::SessionClosed},
        {"invalidResponse", Error::InvalidResponse},
        {"internal", Error::Internal},
        {"requestIsCanceled", Error::RequestIsCanceled},
        {"outOfMemory", Error::OutOfMemory},
        {"cannotConvertToUrl", Error::CannotConvertToUrl},
        {"cannotOpenFile", Error::CannotOpenFile},
        {"cannotCreateDirectory", Error::CannotCreateDirectory},
        {"invalidParameter", Error::InvalidParameter},
    };

    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    auto errorName = NapiUtils::GetStringFromValueUtf8(env, params[0]);

    auto mapIterator = nameToCodeMap.find(errorName);
    if (mapIterator == nameToCodeMap.end()) {
        return undefined;
    }

    auto errorCode = mapIterator->second;
    auto errorMessage = CommonUtils::GetStringifiedRcpError(errorCode);
    return CreateNapiRcpError(env, errorCode, errorMessage);
}

static napi_value IsProcessorAdded(napi_env env, napi_callback_info)
{
    return NapiUtils::GetBoolean(env, g_processorAdded);
}

static napi_value SetProcessorAdded(napi_env env, napi_callback_info)
{
    g_processorAdded = true;
    return NapiUtils::GetUndefined(env);
}

static napi_value GetCurrentClockTimeMs(napi_env env, napi_callback_info)
{
    auto now =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    return NapiUtils::CreateInt64(env, now);
}

napi_value ToAnonymous(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != 1) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    auto str = CommonUtils::ToAnonymousIp(NapiUtils::GetStringFromValueUtf8(env, params[0]), false);
    return NapiUtils::CreateStringUtf8(env, str);
}
napi_value ToAnonymousArray(napi_env env, napi_callback_info info)
{
    napi_value thisVal = nullptr;
    size_t paramsCount = MAX_PARAM_NUM;
    napi_value params[MAX_PARAM_NUM] = {nullptr};
    auto undefined = NapiUtils::GetUndefined(env);
    RCP_NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, &thisVal, nullptr), undefined);
    if (paramsCount != PARAM_NUM_TWO) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[0]) != napi_string) {
        return undefined;
    }
    if (NapiUtils::GetValueType(env, params[1]) != napi_string) {
        return undefined;
    }
    auto str = NapiUtils::GetStringFromValueUtf8(env, params[0]);
    auto spliter = NapiUtils::GetStringFromValueUtf8(env, params[1]);
    auto arr = CommonUtils::Split(str, spliter);
    return NapiUtils::CreateStringUtf8(env, CommonUtils::CombineStringsAnonymous(arr, spliter, false));
}
static napi_property_descriptor g_descriptors[] = {
    DECLARE_NAPI_FUNCTION("getCurrentClockTimeMs", GetCurrentClockTimeMs),
    DECLARE_NAPI_FUNCTION("hasPermission", HasPermission),
    DECLARE_NAPI_FUNCTION("registerConstructor", RegisterConstructor),
    DECLARE_NAPI_FUNCTION("generateRequestId", GenerateRequestId),
    DECLARE_NAPI_FUNCTION("generateSessionId", GenerateSessionId),
    DECLARE_NAPI_FUNCTION("bindToNativeSession", BindToNativeSession),
    DECLARE_NAPI_FUNCTION("fetchBySession", FetchBySession),
    DECLARE_NAPI_FUNCTION("cancelRequestForSession", CancelRequestForSession),
    DECLARE_NAPI_FUNCTION("cancelSession", CancelSession),
    DECLARE_NAPI_FUNCTION("closeSession", CloseSession),
    DECLARE_NAPI_FUNCTION("createParentDirectory", CreateParentDirectory),
    DECLARE_NAPI_FUNCTION("pathExists", PathExists),
    DECLARE_NAPI_FUNCTION("pathResolve", PathResolve),
    DECLARE_NAPI_FUNCTION("getError", GetError),
    DECLARE_NAPI_FUNCTION("isProcessorAdded", IsProcessorAdded),
    DECLARE_NAPI_FUNCTION("setProcessorAdded", SetProcessorAdded),
    DECLARE_NAPI_FUNCTION("boundaryLengthValid", BoundaryLengthValid),
    DECLARE_NAPI_FUNCTION("getTlsRangeVersion", GetTlsRangeVersion),
    DECLARE_NAPI_FUNCTION("getNativeNoNetError", GetNativeNoNetError),
    DECLARE_NAPI_FUNCTION("getNativeNetworkErrorPrefix", GetNativeNetworkErrorPrefix),
    DECLARE_NAPI_FUNCTION("convertSendable", ConvertSendable),
    DECLARE_NAPI_FUNCTION("createResponseCache", CreateResponseCache),
    DECLARE_NAPI_FUNCTION("getResponseCacheCount", GetResponseCacheCount),
    DECLARE_NAPI_FUNCTION("extractCookies", ExtractCookies),
    DECLARE_NAPI_FUNCTION("getMaxAutoRedirects", GetMaxAutoRedirects),
    DECLARE_NAPI_FUNCTION("parserAuthChallengeInfo", ParserAuthChallengeInfo),
    DECLARE_NAPI_FUNCTION("cleanNativeDefaultSession", CleanNativeDefaultSession),
    DECLARE_NAPI_FUNCTION("setCookies", SetCookies),
    DECLARE_NAPI_FUNCTION("getCookies", GetCookies),
    DECLARE_NAPI_FUNCTION("toAnonymous", ToAnonymous),
    DECLARE_NAPI_FUNCTION("toAnonymousArray", ToAnonymousArray),
};

static napi_value InitModule(napi_env env, napi_value exports)
{
    CommonUtils::RunInFfrtIfNotSdkOrRunSync([] {}, "InitModule");
    RCP_LOGD("Rcp InitModule");
    auto count = sizeof(g_descriptors) / sizeof(g_descriptors[0]);
    if (napi_define_properties(env, exports, count, g_descriptors) != napi_ok) {
        RCP_LOGE("InitModule failed");
        ThrowNapiError(env, Error::Internal);
        return exports;
    }

    NapiManager::GetInstance(env)->NotifyNewModuleCreated();

#ifndef NODE_RCP
    auto threadsafeFunc = NapiManager::GetInstance(env)->GetThreadsafeFunc();
#else
    auto manager = NapiManager::GetInstance(env);
#endif

    auto moduleId = NapiManager::GetInstance(env)->GetModuleId();
    auto tid = CommonUtils::GetCurrentThreadId();

#ifndef NODE_RCP
    CallbackRunner runner = [moduleId, threadsafeFunc, env, tid](const std::function<void()> &handler) {
#else
    CallbackRunner runner = [moduleId, manager, env, tid](const std::function<void()> &handler) {
#endif
        if (CommonUtils::GetCurrentThreadId() == tid) {
            RCP_LOGD("Runner. Flush handlers queue");
            NapiUtils::ThreadSafeJsCallback(env, nullptr, nullptr, nullptr);
            handler();
        } else {
#ifdef NODE_RCP
            auto threadsafeFunc = manager->GetThreadsafeFunc();
#endif
            if (threadsafeFunc) {
                RCP_LOGD("Runner. Enqueue handler");
                NapiUtils::NapiCallThreadsafeFunction(env, threadsafeFunc, handler, moduleId);
            }
        }
    };

    g_sessionFactory = std::make_unique<DefaultSessionFactory>(runner);
    return exports;
}
} // namespace OHOS::NetStackExt::Rcp

#ifndef NODE_RCP
static napi_module_with_js g_rcpModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = OHOS::NetStackExt::Rcp::InitModule,
    .nm_modname = "collaboration.rcp",
    .nm_priv = nullptr,
    .nm_get_abc_code = NAPI_collaboration_rcp_GetABCCode,
    .nm_get_js_code = NAPI_collaboration_rcp_GetJSCode,
};
#else
static napi_module g_rcpModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = OHOS::NetStackExt::Rcp::InitModule,
    .nm_modname = "collaboration.rcp",
    .nm_priv = nullptr,
    .reserved = {nullptr},
};
#endif

extern "C" __attribute__((constructor)) void RegisterRcpModule(void)
{
    RCP_LOGD("Rcp RegisterRcpModule");
#ifndef NODE_RCP
    napi_module_with_js_register(&g_rcpModule);
#else
    napi_module_register(&g_rcpModule);
#endif
}

extern "C" __attribute__((destructor)) void UnregisterRcpModule()
{
    RCP_LOGD("Rcp UnregisterRcpModule");
}
