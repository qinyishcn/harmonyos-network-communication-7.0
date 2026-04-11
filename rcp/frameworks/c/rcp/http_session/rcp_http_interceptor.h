/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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