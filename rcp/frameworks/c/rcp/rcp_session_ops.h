/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_SESSION_OPS_C_H
#define RCP_SESSION_OPS_C_H

#include "rcp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Rcp_SessionOps {
    Rcp_Session *(*HMS_Rcp_CreateSession)(struct Rcp_SessionOps *ops, const Rcp_SessionConfiguration *configuration,
                                          uint32_t *errCode);

    char *(*HMS_Rcp_GetSessionId)(Rcp_Session *session);
    const Rcp_SessionConfiguration *(*HMS_Rcp_GetSessionConfiguration)(Rcp_Session *session);

    Rcp_Response *(*HMS_Rcp_FetchSync)(Rcp_Session *session, Rcp_Request *request, uint32_t *errCode);

    uint32_t (*HMS_Rcp_Fetch)(Rcp_Session *session, Rcp_Request *request,
                              const Rcp_ResponseCallbackObject *responseCallback);

    uint32_t (*HMS_Rcp_CancelRequest)(Rcp_Session *session, const Rcp_Request *request);
    uint32_t (*HMS_Rcp_CancelSession)(Rcp_Session *session);
    uint32_t (*HMS_Rcp_CloseSession)(Rcp_Session **session);
} Rcp_SessionOps;

void HMS_Rcp_RegisterSessionOps(Rcp_SessionType type, Rcp_SessionOps *sessionOps);
Rcp_SessionOps *HMS_Rcp_GetSessionOps(Rcp_SessionType type);

#ifdef __cplusplus
}
#endif

#endif