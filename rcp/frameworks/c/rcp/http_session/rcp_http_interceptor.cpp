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

#include <cstdlib>

#include "rcp_http_interceptor.h"
#include "rcp_inner_types.h"

namespace OHOS::NetStackExt::RcpC {
static uint32_t RcpInterceptorBasedHandlerFunction(void *requestHandlerPrivate, Rcp_Request *request,
                                                   const Rcp_ResponseCallbackObject *responseCallback)
{
    // Rcp_Interceptor *cInterceptor, Rcp_RequestHandler *cNextHandler,
    // const Rcp_Request *request, const Rcp_ResponseCallback responseCallback
    if (requestHandlerPrivate == nullptr || request == nullptr || responseCallback == nullptr) {
        return RCP_CODE_INVALID_PARAM;
    }
    auto httpRequestHandler = static_cast<RcpHttpRequestHandler *>(requestHandlerPrivate);
    if (httpRequestHandler->type != RCP_INTERCEPTOR_BASED_HANDLER ||
        httpRequestHandler->data.interceptorHandlerParam == nullptr) {
        return RCP_CODE_INVALID_PARAM;
    }
    auto interceptorHandlerParam = httpRequestHandler->data.interceptorHandlerParam;
    return interceptorHandlerParam->interceptor->intercept(request, interceptorHandlerParam->nextHandler,
                                                           responseCallback);
}

static Rcp_Response *RcpInterceptorBasedSyncHandlerFunction(void *syncRequestHandlerPrivate, Rcp_Request *request,
                                                            uint32_t *errCode)
{
    if (errCode == nullptr) {
        return nullptr;
    }
    if (syncRequestHandlerPrivate == nullptr || request == nullptr) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return nullptr;
    }
    auto syncHttpRequestHandler = static_cast<RcpSyncHttpRequestHandler *>(syncRequestHandlerPrivate);
    if (syncHttpRequestHandler->type != RCP_INTERCEPTOR_BASED_SYNC_HANDLER ||
        syncHttpRequestHandler->data.interceptorSyncHandlerParam == nullptr) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return nullptr;
    }
    RcpInterceptorSyncHandlerParam *interceptorSyncHandlerParam =
        syncHttpRequestHandler->data.interceptorSyncHandlerParam;
    return interceptorSyncHandlerParam->interceptor->intercept(request, interceptorSyncHandlerParam->nextHandler,
                                                               errCode);
}

static Rcp_RequestHandler *RcpMakeNewHandler(Rcp_Interceptor *interceptor, Rcp_RequestHandler *next)
{
    // generate request handler
    auto requestHandler = static_cast<Rcp_RequestHandler *>(malloc(sizeof(Rcp_RequestHandler)));
    if (requestHandler == nullptr) {
        return nullptr;
    }
    requestHandler->handle = RcpInterceptorBasedHandlerFunction;

    // expand http request handler parameters
    auto httpRequestHandler = static_cast<RcpHttpRequestHandler *>(malloc(sizeof(RcpHttpRequestHandler)));
    if (httpRequestHandler == nullptr) {
        free(requestHandler);
        return nullptr;
    }
    requestHandler->requestHandlerPrivate = static_cast<void *>(httpRequestHandler);
    httpRequestHandler->type = RCP_INTERCEPTOR_BASED_HANDLER;
    auto newHandler = static_cast<RcpInterceptorHandlerParam *>(malloc(sizeof(RcpInterceptorHandlerParam)));
    if (newHandler == nullptr) {
        free(httpRequestHandler);
        free(requestHandler);
        return nullptr;
    }
    httpRequestHandler->data.interceptorHandlerParam = newHandler;
    newHandler->interceptor = interceptor;
    newHandler->nextHandler = next;
    return requestHandler;
}

static Rcp_SyncRequestHandler *RcpMakeNewSyncHandler(Rcp_SyncInterceptor *interceptor, Rcp_SyncRequestHandler *next)
{
    // generate sync request handler
    auto syncRequestHandler = static_cast<Rcp_SyncRequestHandler *>(malloc(sizeof(Rcp_SyncRequestHandler)));
    if (syncRequestHandler == nullptr) {
        return nullptr;
    }
    syncRequestHandler->handle = RcpInterceptorBasedSyncHandlerFunction;

    // expand http request handler parameters
    auto syncHttpRequestHandler = static_cast<RcpSyncHttpRequestHandler *>(malloc(sizeof(RcpSyncHttpRequestHandler)));
    if (syncHttpRequestHandler == nullptr) {
        free(syncRequestHandler);
        return nullptr;
    }
    syncRequestHandler->syncRequestHandlerPrivate = syncHttpRequestHandler;
    syncHttpRequestHandler->type = RCP_INTERCEPTOR_BASED_SYNC_HANDLER;
    auto newHandler = static_cast<RcpInterceptorSyncHandlerParam *>(malloc(sizeof(RcpInterceptorSyncHandlerParam)));
    if (newHandler == nullptr) {
        free(syncHttpRequestHandler);
        free(syncRequestHandler);
        return nullptr;
    }
    syncHttpRequestHandler->data.interceptorSyncHandlerParam = newHandler;
    newHandler->interceptor = interceptor;
    newHandler->nextHandler = next;
    return syncRequestHandler;
}

void RcpDestroyHandlersChain(Rcp_RequestHandler *handler)
{
    if (handler == nullptr) {
        return;
    }
    if (handler->requestHandlerPrivate == nullptr) {
        return;
    }
    auto httpRequestHandler = static_cast<RcpHttpRequestHandler *>(handler->requestHandlerPrivate);
    if (httpRequestHandler->data.interceptorHandlerParam == nullptr) {
        return;
    }
    Rcp_RequestHandler *nextHandler = nullptr;
    if (httpRequestHandler->type == RCP_INTERCEPTOR_BASED_HANDLER) {
        // point to next handler
        nextHandler = httpRequestHandler->data.interceptorHandlerParam->nextHandler;
        httpRequestHandler->data.interceptorHandlerParam->nextHandler = nullptr;
        // free this handler
        if (httpRequestHandler->data.interceptorHandlerParam != nullptr) {
            free(httpRequestHandler->data.interceptorHandlerParam);
            httpRequestHandler->data.interceptorHandlerParam = nullptr;
        }
        free(httpRequestHandler);
        handler->requestHandlerPrivate = nullptr;
        free(handler);
    } else {
        // last node
        if (httpRequestHandler->data.sessionHandlerParam != nullptr) {
            free(httpRequestHandler->data.sessionHandlerParam);
            httpRequestHandler->data.interceptorHandlerParam = nullptr;
        }
        free(httpRequestHandler);
        handler->requestHandlerPrivate = nullptr;
        free(handler);
    }

    if (nextHandler != nullptr) {
        RcpDestroyHandlersChain(nextHandler);
    }
}

Rcp_RequestHandler *RcpCreateHandlersChain(Rcp_RequestHandler *sessionBasedHandler,
                                           const Rcp_InterceptorArray *interceptorsArray)
{
    Rcp_RequestHandler *prevHandler = sessionBasedHandler;
    if (interceptorsArray == nullptr) {
        return prevHandler;
    }
    for (int i = interceptorsArray->size - 1; i >= 0; i--) {
        if (interceptorsArray->interceptors == nullptr || interceptorsArray->interceptors[i].intercept == nullptr) {
            continue;
        }
        auto interceptor = &interceptorsArray->interceptors[i];
        Rcp_RequestHandler *newRequestHandler = RcpMakeNewHandler(interceptor, prevHandler);
        if (newRequestHandler == nullptr) {
            RcpDestroyHandlersChain(prevHandler);
            return nullptr;
        }
        prevHandler = newRequestHandler;
    }
    return prevHandler;
}

void RcpDestroySyncHandlersChain(Rcp_SyncRequestHandler *syncHandler)
{
    if (syncHandler == nullptr) {
        return;
    }
    if (syncHandler->syncRequestHandlerPrivate == nullptr) {
        return;
    }
    auto syncHttpRequestHandler = static_cast<RcpSyncHttpRequestHandler *>(syncHandler->syncRequestHandlerPrivate);
    if (syncHttpRequestHandler->data.interceptorSyncHandlerParam == nullptr) {
        return;
    }
    Rcp_SyncRequestHandler *nextSyncHandler = nullptr;
    if (syncHttpRequestHandler->type == RCP_INTERCEPTOR_BASED_SYNC_HANDLER) {
        // point to next handler
        nextSyncHandler = syncHttpRequestHandler->data.interceptorSyncHandlerParam->nextHandler;
        // free this handler
        if (syncHttpRequestHandler->data.interceptorSyncHandlerParam != nullptr) {
            free(syncHttpRequestHandler->data.interceptorSyncHandlerParam);
        }
        free(syncHttpRequestHandler);
        free(syncHandler);
    } else {
        // last node
        if (syncHttpRequestHandler->data.sessionHandlerParam != nullptr) {
            free(syncHttpRequestHandler->data.sessionHandlerParam);
        }
        free(syncHttpRequestHandler);
        free(syncHandler);
    }

    if (nextSyncHandler != nullptr) {
        RcpDestroySyncHandlersChain(nextSyncHandler);
    }
}

Rcp_SyncRequestHandler *RcpCreateSyncHandlersChain(Rcp_SyncRequestHandler *sessionBasedSyncHandler,
                                                   const Rcp_SyncInterceptorArray *interceptorsArray)
{
    Rcp_SyncRequestHandler *prevHandler = sessionBasedSyncHandler;
    if (interceptorsArray == nullptr) {
        return prevHandler;
    }
    for (int i = interceptorsArray->size - 1; i >= 0; i--) {
        if (interceptorsArray->interceptors == nullptr || interceptorsArray->interceptors[i].intercept == nullptr) {
            continue;
        }
        auto interceptor = &interceptorsArray->interceptors[i];
        Rcp_SyncRequestHandler *newRequestHandler = RcpMakeNewSyncHandler(interceptor, prevHandler);
        if (newRequestHandler == nullptr) {
            RcpDestroySyncHandlersChain(prevHandler);
            return nullptr;
        }
        prevHandler = newRequestHandler;
    }
    return prevHandler;
}
} // namespace OHOS::NetStackExt::RcpC