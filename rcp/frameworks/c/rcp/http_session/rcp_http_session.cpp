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

#include <shared_mutex>

#include "rcp.h"
#include "rcp/session.h"
#include "rcp_http_configuration.h"
#include "rcp_http_interceptor.h"
#include "rcp_http_request.h"
#include "rcp_http_response.h"
#include "rcp_log.h"
#include "rcp_session_ops.h"
#include "rcp_native_common_utils.h"
#include "rcp_trace.h"

#define RCP_SESSION_ID_LENGTH 256

using namespace OHOS::NetStackExt::Rcp;

namespace OHOS::NetStackExt::RcpC {
class SafeRequestMap {
public:
    SafeRequestMap(const SafeRequestMap &) = delete;
    SafeRequestMap &operator=(const SafeRequestMap &) = delete;
    SafeRequestMap(SafeRequestMap &&) = delete;
    SafeRequestMap &operator=(SafeRequestMap &&) = delete;
    SafeRequestMap() = default;

    std::shared_ptr<Request> Get(const std::string &id)
    {
        std::shared_lock lock(requestMutex_);
        auto it = cppRequests_.find(id);
        if (it != cppRequests_.end()) {
            return it->second;
        }
        return nullptr;
    }

    void Set(const std::string &id, const std::shared_ptr<Request> &cppRequest)
    {
        if (cppRequest) {
            std::lock_guard lock(requestMutex_);
            cppRequests_[id] = cppRequest;
        }
    }

    void Erase(const std::string &id)
    {
        std::lock_guard lock(requestMutex_);
        cppRequests_.erase(id);
    }

    void Clear()
    {
        std::lock_guard lock(requestMutex_);
        cppRequests_.clear();
    }

private:
    std::unordered_map<std::string, std::shared_ptr<Request>> cppRequests_;
    std::shared_mutex requestMutex_;
};

struct Rcp_HttpSession {
    std::shared_ptr<Session> cppSession;
    char id[RCP_SESSION_ID_LENGTH] = {};
    const Rcp_SessionConfiguration *configuration = nullptr;
    Rcp_RequestHandler *handler = nullptr;
    Rcp_SyncRequestHandler *syncHandler = nullptr;
    std::shared_ptr<SafeRequestMap> cppRequests = std::make_shared<SafeRequestMap>();
    bool isDefaultSession = false;
};

#define RCP_HTTP_SESSION(p) (static_cast<Rcp_HttpSession *>((p)->sessionPrivate))
#define RCP_CPP_SESSION(p) (RCP_HTTP_SESSION(p)->cppSession)

static std::unique_ptr<SessionFactory> g_rcpHttpSessionFactory;

static bool RcpValidSession(Rcp_Session *session)
{
    return session != nullptr && RCP_HTTP_SESSION(session) != nullptr && RCP_CPP_SESSION(session) != nullptr;
}

static void RcpDoFetch(Rcp_Session *cSession, Rcp_HttpSession *httpSession, Rcp_Request *request,
                       const ResponseCallbackWithInfo &cppCallback)
{
    std::shared_ptr<Request> cppRequest = RcpToCppRequest(RCP_HTTP_SESSION(cSession)->configuration, request);
    httpSession->cppRequests->Set(request->id, cppRequest);
    RCP_CPP_SESSION(cSession)->FetchWithInfo(cppRequest, cppCallback);
}

static ResponseCallbackWithInfo RcpConstructRspCallback(const std::weak_ptr<SafeRequestMap> &cppRequests,
                                                        Rcp_Request *request, int64_t startTime,
                                                        Rcp_ResponseCallback userCallback, void *usrCtx)
{
    std::string requestId = request->id;
    return [weak = cppRequests, requestId, request, startTime, userCallback,
            usrCtx](const std::shared_ptr<Response> &response, uint32_t errCode,
                    const std::optional<ExtendResponseInfo> &info) -> void {
        {
            auto strong = weak.lock();
            if (strong) {
                strong->Erase(requestId);
            }
        }

        if (userCallback == nullptr) {
            return;
        }
        Rcp_Response *cResponse = RcpToCResponse(response, request, userCallback, usrCtx);
        userCallback(usrCtx, cResponse, errCode);
        RcpTraceApiEvent(RCP_API_RESULT_SUCCESS, (int)errCode, startTime, info);
    };
}

static uint32_t RcpSessionBasedFetchHandle(void *requestHandlerPrivate, Rcp_Request *request,
                                           const Rcp_ResponseCallbackObject *responseCallbackIn)
{
    int64_t startTime =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    if (requestHandlerPrivate == nullptr) {
        RcpTraceApiEvent(RCP_API_RESULT_FAILED, RCP_CODE_INVALID_PARAM, startTime, std::nullopt);
        return RCP_CODE_INVALID_PARAM;
    }
    auto httpRequestHandler = static_cast<RcpHttpRequestHandler *>(requestHandlerPrivate);
    if (httpRequestHandler->type != RCP_SESSION_BASED_HANDLER ||
        httpRequestHandler->data.sessionHandlerParam == nullptr) {
        RcpTraceApiEvent(RCP_API_RESULT_FAILED, RCP_CODE_INVALID_PARAM, startTime, std::nullopt);
        return RCP_CODE_INVALID_PARAM;
    }

    RcpSessionHandlerParam *sessionHandlerParam = httpRequestHandler->data.sessionHandlerParam;
    auto cSession = static_cast<Rcp_Session *>(sessionHandlerParam->session);
    if (!RcpValidSession(cSession) || request == nullptr || responseCallbackIn == nullptr) {
        RcpTraceApiEvent(RCP_API_RESULT_FAILED, RCP_CODE_INVALID_PARAM, startTime, std::nullopt);
        return RCP_CODE_INVALID_PARAM;
    }
    auto httpSession = RCP_HTTP_SESSION(cSession);
    auto cppCallback = RcpConstructRspCallback(httpSession->cppRequests, request, startTime,
                                               responseCallbackIn->callback, responseCallbackIn->usrCtx);
    RcpDoFetch(cSession, httpSession, request, cppCallback);
    return RCP_CODE_SUCCESS;
}

static Rcp_RequestHandler *RcpCreateSessionBasedHandler(Rcp_Session *session)
{
    auto requestHandler = static_cast<Rcp_RequestHandler *>(malloc(sizeof(Rcp_RequestHandler)));
    if (requestHandler == nullptr) {
        return nullptr;
    }
    auto httpRequestHandler = static_cast<RcpHttpRequestHandler *>(malloc(sizeof(RcpHttpRequestHandler)));
    if (httpRequestHandler == nullptr) {
        free(requestHandler);
        return nullptr;
    }
    requestHandler->requestHandlerPrivate = httpRequestHandler;
    requestHandler->handle = RcpSessionBasedFetchHandle;

    auto sessionHandlerParam = static_cast<RcpSessionHandlerParam *>(malloc(sizeof(RcpSessionHandlerParam)));
    if (sessionHandlerParam == nullptr) {
        free(httpRequestHandler);
        free(requestHandler);
        return nullptr;
    }
    httpRequestHandler->type = RCP_SESSION_BASED_HANDLER;
    httpRequestHandler->data.sessionHandlerParam = sessionHandlerParam;
    sessionHandlerParam->session = static_cast<void *>(session);

    return requestHandler;
}

static Rcp_Response *RcpSessionBasedFetchSyncHandle(void *syncRequestHandlerPrivate, Rcp_Request *request,
                                                    uint32_t *errCode)
{
    if (errCode == nullptr) {
        return nullptr;
    }
    if (syncRequestHandlerPrivate == nullptr) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return nullptr;
    }

    auto syncHttpRequestHandler = static_cast<RcpSyncHttpRequestHandler *>(syncRequestHandlerPrivate);
    if (syncHttpRequestHandler->type != RCP_SESSION_BASED_SYNC_HANDLER ||
        syncHttpRequestHandler->data.sessionHandlerParam == nullptr) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return nullptr;
    }

    RcpSessionHandlerParam *sessionHandlerParam = syncHttpRequestHandler->data.sessionHandlerParam;
    if (sessionHandlerParam->session == nullptr || request == nullptr) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return nullptr;
    }
    auto cSession = static_cast<Rcp_Session *>(sessionHandlerParam->session);
    // 1. convert C request to C++
    std::shared_ptr<Request> cppRequest = RcpToCppRequest(RCP_HTTP_SESSION(cSession)->configuration, request);
    // 2. call cppSession->method
    std::shared_ptr<Response> cppResponse = RCP_CPP_SESSION(cSession)->FetchSync(cppRequest, *errCode);
    // 3. convert C++ response to C
    return RcpToCResponse(cppResponse, request, nullptr, nullptr);
}

static Rcp_SyncRequestHandler *RcpCreateSessionBasedSyncHandler(Rcp_Session *session)
{
    auto syncRequestHandler = static_cast<Rcp_SyncRequestHandler *>(malloc(sizeof(Rcp_SyncRequestHandler)));
    if (syncRequestHandler == nullptr) {
        return nullptr;
    }

    auto syncHttpRequestHandler = static_cast<RcpSyncHttpRequestHandler *>(malloc(sizeof(RcpSyncHttpRequestHandler)));
    if (syncHttpRequestHandler == nullptr) {
        free(syncRequestHandler);
        return nullptr;
    }
    syncRequestHandler->syncRequestHandlerPrivate = syncHttpRequestHandler;
    syncRequestHandler->handle = RcpSessionBasedFetchSyncHandle;

    auto sessionHandlerParam = static_cast<RcpSessionHandlerParam *>(malloc(sizeof(RcpSessionHandlerParam)));
    if (sessionHandlerParam == nullptr) {
        free(syncHttpRequestHandler);
        free(syncRequestHandler);
        return nullptr;
    }

    syncHttpRequestHandler->type = RCP_SESSION_BASED_SYNC_HANDLER;
    syncHttpRequestHandler->data.sessionHandlerParam = sessionHandlerParam;
    sessionHandlerParam->session = static_cast<void *>(session);

    return syncRequestHandler;
}

static Rcp_RequestHandler *RcpCreateHandlers(Rcp_Session *session, const Rcp_SessionConfiguration *configuration,
                                             uint32_t *errCode)
{
    // create sessionBasedHandler
    Rcp_RequestHandler *sessionBasedHandler = RcpCreateSessionBasedHandler(session);
    if (sessionBasedHandler == nullptr) {
        RCP_C_LOGE("failed to alloc session based handler");
        *errCode = RCP_CODE_NO_MEMORY;
        (void)HMS_Rcp_CloseSession(&session);
        return nullptr;
    }
    Rcp_RequestHandler *requestHandlers =
        RcpCreateHandlersChain(sessionBasedHandler, configuration == nullptr ? nullptr : &configuration->interceptors);
    if (requestHandlers == nullptr) {
        RCP_C_LOGE("failed to alloc handlers chain");
        *errCode = RCP_CODE_NO_MEMORY;
        (void)HMS_Rcp_CloseSession(&session);
        return nullptr;
    }
    return requestHandlers;
}

static Rcp_SyncRequestHandler *RcpCreateSyncHandlers(Rcp_Session *session,
                                                     const Rcp_SessionConfiguration *configuration, uint32_t *errCode)
{
    // create syncSessionBasedHandler
    Rcp_SyncRequestHandler *sessionBasedSyncHandler = RcpCreateSessionBasedSyncHandler(session);
    if (sessionBasedSyncHandler == nullptr) {
        RCP_C_LOGE("failed to alloc session based sync handler");
        *errCode = RCP_CODE_NO_MEMORY;
        (void)HMS_Rcp_CloseSession(&session);
        return nullptr;
    }
    Rcp_SyncRequestHandler *syncRequestHandlers = RcpCreateSyncHandlersChain(
        sessionBasedSyncHandler, configuration == nullptr ? nullptr : &configuration->syncInterceptors);
    if (syncRequestHandlers == nullptr) {
        RCP_C_LOGE("failed to alloc sync handlers chain");
        *errCode = RCP_CODE_NO_MEMORY;
        (void)HMS_Rcp_CloseSession(&session);
        return nullptr;
    }
    return syncRequestHandlers;
}

static Rcp_Session *RcpHttpCreateSession(Rcp_SessionOps *ops, const Rcp_SessionConfiguration *configuration,
                                         uint32_t *errCode)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        *errCode = RCP_CODE_PERMISSION_DENIED;
        return nullptr;
    }
    auto session = static_cast<Rcp_Session *>(malloc(sizeof(Rcp_Session)));
    if (session == nullptr) {
        RCP_C_LOGE("failed to alloc session");
        *errCode = RCP_CODE_NO_MEMORY;
        return nullptr;
    }

    auto httpSession = new Rcp_HttpSession();
    std::shared_ptr<SessionConfiguration> sessionConfiguration = RcpToCppSessionConfiguration(configuration);
    httpSession->cppSession = g_rcpHttpSessionFactory->CreateSession(*sessionConfiguration);
    if (strcpy_s(httpSession->id, RCP_SESSION_ID_LENGTH, httpSession->cppSession->GetId().c_str()) != EOK) {
        RCP_C_LOGI("failed to copy session id to cppSession");
    }
    httpSession->configuration = configuration;

    httpSession->handler = RcpCreateHandlers(session, configuration, errCode);
    if (httpSession->handler == nullptr) {
        delete httpSession;
        free(session);
        return nullptr;
    }

    httpSession->syncHandler = RcpCreateSyncHandlers(session, configuration, errCode);
    if (httpSession->syncHandler == nullptr) {
        RcpDestroyHandlersChain(httpSession->handler);
        delete httpSession;
        free(session);
        return nullptr;
    }

    session->sessionPrivate = static_cast<void *>(httpSession);
    session->ops = ops;
    *errCode = RCP_CODE_SUCCESS;
    RCP_C_LOGD("create session %{public}s", httpSession->id);
    return session;
}

static Rcp_Session *HMS_Rcp_GetDefaultSession(Rcp_SessionOps *ops, uint32_t *errCode)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        *errCode = RCP_CODE_PERMISSION_DENIED;
        return nullptr;
    }
    auto session = static_cast<Rcp_Session *>(malloc(sizeof(Rcp_Session)));
    if (session == nullptr) {
        RCP_C_LOGE("failed to alloc default session");
        *errCode = RCP_CODE_NO_MEMORY;
        return nullptr;
    }

    auto httpSession = new Rcp_HttpSession();
    httpSession->isDefaultSession = true;
    // Obtains the pointer to the session singleton.
    httpSession->cppSession = g_rcpHttpSessionFactory->GetDefaultSessionRef();
    if (strcpy_s(httpSession->id, RCP_SESSION_ID_LENGTH, httpSession->cppSession->GetId().c_str()) != EOK) {
        RCP_C_LOGE("failed to copy default session id to cppSession");
    }

    httpSession->handler = RcpCreateHandlers(session, nullptr, errCode);
    if (httpSession->handler == nullptr) {
        delete httpSession;
        free(session);
        return nullptr;
    }

    httpSession->syncHandler = RcpCreateSyncHandlers(session, nullptr, errCode);
    if (httpSession->syncHandler == nullptr) {
        RcpDestroyHandlersChain(httpSession->handler);
        delete httpSession;
        free(session);
        return nullptr;
    }

    session->sessionPrivate = static_cast<void *>(httpSession);
    session->ops = ops;
    *errCode = RCP_CODE_SUCCESS;
    RCP_C_LOGD("get default session %{public}s", httpSession->id);
    return session;
}

static char *RcpHttpGetSessionId(Rcp_Session *session)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        return nullptr;
    }
    return RCP_HTTP_SESSION(session)->id;
}

static const Rcp_SessionConfiguration *RcpHttpGetSessionConfiguration(Rcp_Session *session)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        return nullptr;
    }
    if (RCP_HTTP_SESSION(session)->isDefaultSession) {
        return nullptr;
    }
    return RCP_HTTP_SESSION(session)->configuration;
}

static Rcp_Response *RcpHttpFetchSync(Rcp_Session *session, Rcp_Request *request, uint32_t *errCode)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        *errCode = RCP_CODE_PERMISSION_DENIED;
        return nullptr;
    }
    Rcp_HttpSession *httpSession = RCP_HTTP_SESSION(session);
    return httpSession->syncHandler->handle(httpSession->syncHandler->syncRequestHandlerPrivate, request, errCode);
}

static uint32_t RcpHttpFetch(Rcp_Session *session, Rcp_Request *request,
                             const Rcp_ResponseCallbackObject *responseCallback)
{
    int64_t startTime =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        RcpTraceApiEvent(RCP_API_RESULT_FAILED, RCP_CODE_PERMISSION_DENIED, startTime, std::nullopt);
        return RCP_CODE_PERMISSION_DENIED;
    }
    Rcp_HttpSession *httpSession = RCP_HTTP_SESSION(session);
    return httpSession->handler->handle(httpSession->handler->requestHandlerPrivate, request, responseCallback);
}

static uint32_t RcpHttpCancelRequest(Rcp_Session *session, const Rcp_Request *request)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        return RCP_CODE_PERMISSION_DENIED;
    }
    if (request == nullptr || !RcpValidSession(session)) {
        return RCP_CODE_INVALID_PARAM;
    }
    Rcp_HttpSession *httpSession = RCP_HTTP_SESSION(session);
    auto cppRequest = httpSession->cppRequests->Get(request->id);
    if (cppRequest) {
        RCP_CPP_SESSION(session)->Cancel(cppRequest);
    }
    httpSession->cppRequests->Erase(request->id);
    RCP_C_LOGD("cancel request %{public}s in session %{public}s", request->id, httpSession->id);
    return RCP_CODE_SUCCESS;
}

static uint32_t RcpHttpCancelSession(Rcp_Session *session)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        return RCP_CODE_PERMISSION_DENIED;
    }
    Rcp_HttpSession *httpSession = RCP_HTTP_SESSION(session);
    RCP_C_LOGI("cancel session %{public}s", httpSession->id);
    RCP_CPP_SESSION(session)->Cancel();
    httpSession->cppRequests->Clear();
    return RCP_CODE_SUCCESS;
}

static uint32_t RcpHttpCloseSession(Rcp_Session **sessionIn)
{
    if (!OHOS::NetStackExt::CommonUtils::HasInternetPermission()) {
        return RCP_CODE_PERMISSION_DENIED;
    }

    Rcp_Session *session = *sessionIn;
    // Default session releases only the memory of this structure and does not perform the notification operation.
    if (!RCP_HTTP_SESSION(session)->isDefaultSession) {
        RCP_CPP_SESSION(session)->Close();
        RCP_C_LOGD("close session %{public}s", RCP_HTTP_SESSION(session)->id);
    }
    // Release the reference. When all references are released, the session is automatically destructed.
    RCP_HTTP_SESSION(session)->cppSession = nullptr;
    RcpDestroyHandlersChain(static_cast<Rcp_RequestHandler *>(RCP_HTTP_SESSION(session)->handler));
    RcpDestroySyncHandlersChain(static_cast<Rcp_SyncRequestHandler *>(RCP_HTTP_SESSION(session)->syncHandler));
    delete (RCP_HTTP_SESSION(session));
    session->sessionPrivate = nullptr;
    free(session);
    *sessionIn = nullptr;
    return RCP_CODE_SUCCESS;
}

static void __attribute__((constructor)) HttpSessionConstructor()
{
    static Rcp_SessionOps httpSessionOps = {
        .HMS_Rcp_CreateSession = RcpHttpCreateSession,
        .HMS_Rcp_GetDefaultSession = HMS_Rcp_GetDefaultSession,
        .HMS_Rcp_GetSessionId = RcpHttpGetSessionId,
        .HMS_Rcp_GetSessionConfiguration = RcpHttpGetSessionConfiguration,

        .HMS_Rcp_FetchSync = RcpHttpFetchSync,
        .HMS_Rcp_Fetch = RcpHttpFetch,

        .HMS_Rcp_CancelRequest = RcpHttpCancelRequest,
        .HMS_Rcp_CancelSession = RcpHttpCancelSession,
        .HMS_Rcp_CloseSession = RcpHttpCloseSession,
    };

    HMS_Rcp_RegisterSessionOps(RCP_SESSION_TYPE_HTTP, &httpSessionOps);

    g_rcpHttpSessionFactory = std::make_unique<DefaultSessionFactory>(nullptr);
}
} // namespace OHOS::NetStackExt::RcpC