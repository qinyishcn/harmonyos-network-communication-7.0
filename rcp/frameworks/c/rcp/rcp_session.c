/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include <stdio.h>

#include "rcp.h"
#include "rcp_inner_types.h"
#include "rcp_session_ops.h"

Rcp_Session *HMS_Rcp_CreateSession(const Rcp_SessionConfiguration *configuration, uint32_t *errCode)
{
    if (errCode == NULL) {
        return NULL;
    }
    *errCode = 0;
    Rcp_SessionOps *ops = HMS_Rcp_GetSessionOps(configuration == NULL ? RCP_SESSION_TYPE_HTTP : configuration->type);
    if (ops == NULL) {
        *errCode = RCP_CODE_INVALID_PARAM;
        return NULL;
    } else {
        return ops->HMS_Rcp_CreateSession(ops, configuration, errCode);
    }
}

const char *HMS_Rcp_GetSessionId(Rcp_Session *session)
{
    if (HMS_Rcp_ValidateSession(session)) {
        return NULL;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_GetSessionId(session);
}

const Rcp_SessionConfiguration *HMS_Rcp_GetSessionConfiguration(Rcp_Session *session)
{
    if (HMS_Rcp_ValidateSession(session)) {
        return NULL;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_GetSessionConfiguration(session);
}

Rcp_Response *HMS_Rcp_FetchSync(Rcp_Session *session, Rcp_Request *request, uint32_t *errCode)
{
    if (errCode == NULL) {
        return NULL;
    }
    if ((*errCode = HMS_Rcp_ValidateSession(session)) != RCP_CODE_SUCCESS) {
        return NULL;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_FetchSync(session, request, errCode);
}

uint32_t HMS_Rcp_Fetch(Rcp_Session *session, Rcp_Request *request, const Rcp_ResponseCallbackObject *responseCallback)
{
    uint32_t errCode;
    if ((errCode = HMS_Rcp_ValidateSession(session)) != RCP_CODE_SUCCESS) {
        return errCode;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_Fetch(session, request, responseCallback);
}

uint32_t HMS_Rcp_CancelRequest(Rcp_Session *session, const Rcp_Request *request)
{
    uint32_t errCode;
    if ((errCode = HMS_Rcp_ValidateSession(session)) != RCP_CODE_SUCCESS) {
        return errCode;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_CancelRequest(session, request);
}

uint32_t HMS_Rcp_CancelSession(Rcp_Session *session)
{
    uint32_t errCode;
    if ((errCode = HMS_Rcp_ValidateSession(session)) != RCP_CODE_SUCCESS) {
        return errCode;
    }
    return RCP_SESSION_OPS(session)->HMS_Rcp_CancelSession(session);
}

uint32_t HMS_Rcp_CloseSession(Rcp_Session **session)
{
    if (session == NULL || HMS_Rcp_ValidateSession(*session)) {
        return RCP_CODE_SESSION_CLOSED_OR_INVALID;
    }
    return RCP_SESSION_OPS(*session)->HMS_Rcp_CloseSession(session);
}