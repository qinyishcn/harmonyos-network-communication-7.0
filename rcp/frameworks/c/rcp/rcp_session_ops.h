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

#ifndef RCP_SESSION_OPS_C_H
#define RCP_SESSION_OPS_C_H

#include "rcp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Rcp_SessionOps {
    Rcp_Session *(*HMS_Rcp_CreateSession)(struct Rcp_SessionOps *ops, const Rcp_SessionConfiguration *configuration,
                                          uint32_t *errCode);

    Rcp_Session *(*HMS_Rcp_GetDefaultSession)(struct Rcp_SessionOps *ops, uint32_t *errCode);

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