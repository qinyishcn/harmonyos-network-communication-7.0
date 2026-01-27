/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp.h"
#include "rcp_inner_types.h"

uint32_t HMS_Rcp_CallNextRequestHandler(Rcp_Request *request, const Rcp_RequestHandler *next,
                                        const Rcp_ResponseCallbackObject *responseCallback)
{
    if (next == NULL || next->handle == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    return next->handle(next->requestHandlerPrivate, request, responseCallback);
}

Rcp_Response *HMS_Rcp_CallNextSyncRequestHandler(Rcp_Request *request, const Rcp_SyncRequestHandler *next,
                                                 uint32_t *errCode)
{
    if (next == NULL || next->handle == NULL) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return NULL;
    }
    return next->handle(next->syncRequestHandlerPrivate, request, errCode);
}