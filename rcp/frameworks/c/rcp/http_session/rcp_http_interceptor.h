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

#ifndef RCP_HTTP_INTERCEPTOR_C_H
#define RCP_HTTP_INTERCEPTOR_C_H

#include "rcp.h"

namespace OHOS::NetStackExt::RcpC {
enum RcpRequestHandlerType { RCP_INTERCEPTOR_BASED_HANDLER, RCP_SESSION_BASED_HANDLER };

enum Rcp_SyncRequestHandlerType {
    RCP_INTERCEPTOR_BASED_SYNC_HANDLER,
    RCP_SESSION_BASED_SYNC_HANDLER
};

struct RcpInterceptorHandlerParam {
    Rcp_Interceptor *interceptor;
    Rcp_RequestHandler *nextHandler;
};

struct RcpSessionHandlerParam {
    void *session;
};

struct RcpInterceptorSyncHandlerParam {
    Rcp_SyncInterceptor *interceptor;
    Rcp_SyncRequestHandler *nextHandler;
};

// Rcp_RequestHandler.requestHandlerPrivate is RcpHttpRequestHandler
struct RcpHttpRequestHandler {
    RcpRequestHandlerType type;
    union {
        RcpInterceptorHandlerParam *interceptorHandlerParam;
        RcpSessionHandlerParam *sessionHandlerParam;
    } data;
};

// Rcp_SyncRequestHandler.syncRequestHandlerPrivate is RcpSyncHttpRequestHandler
struct RcpSyncHttpRequestHandler {
    Rcp_SyncRequestHandlerType type;
    union {
        RcpInterceptorSyncHandlerParam *interceptorSyncHandlerParam;
        RcpSessionHandlerParam *sessionHandlerParam;
    } data;
};

// create the chain of handlers
Rcp_RequestHandler *RcpCreateHandlersChain(Rcp_RequestHandler *sessionBasedHandler,
                                           const Rcp_InterceptorArray *interceptors);
Rcp_SyncRequestHandler *RcpCreateSyncHandlersChain(Rcp_SyncRequestHandler *sessionBasedSyncHandler,
                                                   const Rcp_SyncInterceptorArray *interceptors);
void RcpDestroyHandlersChain(Rcp_RequestHandler *handler);
void RcpDestroySyncHandlersChain(Rcp_SyncRequestHandler *syncHandler);
} // namespace OHOS::NetStackExt::Rcp
#endif // RCP_HTTP_INTERCEPTOR_C_H