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

#ifndef RCP_REQUEST_CONTENT_INNER_C_H
#define RCP_REQUEST_CONTENT_INNER_C_H

#include "rcp.h"
#include "rcp_hash_map.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum RcpErrorCode {
    /** Success. */
    RCP_CODE_SUCCESS = 0,
    /** Permission denied. */
    RCP_CODE_PERMISSION_DENIED = 201,
    /** Parameter error. */
    RCP_CODE_INVALID_PARAM = 401,
    /** Out of memory. */
    RCP_CODE_NO_MEMORY = 1007900027,
    /** Parameter error. */
    RCP_CODE_PARAM_ERR = 1007900401,
    /** Request is canceled. */
    RCP_CODE_REQUEST_CANCELED = 1007900992,
    /** Session is closed or invalid. */
    RCP_CODE_SESSION_CLOSED_OR_INVALID = 1007900993,
} RcpErrorCode;

typedef struct Rcp_Headers {
    Rcp_HashMap *fields;
} Rcp_Headers;

typedef struct Rcp_Form {
    Rcp_HashMap *fields;
    Rcp_FormOrder order;
} Rcp_Form;

typedef struct Rcp_MultipartForm {
    Rcp_HashMap *fields;
    Rcp_FormOrder order;
} Rcp_MultipartForm;

typedef struct Rcp_RequestCookies {
    Rcp_HashMap *fields;
} Rcp_RequestCookies;

typedef struct Rcp_CookieAttributes {
    Rcp_HashMap *fields;
} Rcp_CookieAttributes;

typedef struct Rcp_Session {
    void *ops;
    void *sessionPrivate;
} Rcp_Session;

typedef struct Rcp_RequestPrivate {
    Rcp_OnBinaryReceiveCallback onBinaryReceiveCallback;
    Rcp_OnStatusCodeReceiveCallback onStatusCodeReceiveCallback;
    bool connectOnly;
    Rcp_OnGetDataCallback getDataCallback;
} Rcp_RequestPrivate;

typedef struct Rcp_RequestHandler {
    uint32_t (*handle)(void *requestHandlerPrivate, Rcp_Request *request,
                       const Rcp_ResponseCallbackObject *responseCallback);
    void *requestHandlerPrivate;
} Rcp_RequestHandler;

typedef struct Rcp_SyncRequestHandler {
    Rcp_Response *(*handle)(void *syncRequestHandlerPrivate, Rcp_Request *request, uint32_t *errCode);
    void *syncRequestHandlerPrivate;
} Rcp_SyncRequestHandler;

typedef struct Rcp_SessionOps Rcp_SessionOps;
#define RCP_SESSION_OPS(p) ((Rcp_SessionOps *)((p)->ops))

static inline uint32_t HMS_Rcp_ValidateSession(Rcp_Session *session)
{
    if (session == NULL || RCP_SESSION_OPS(session) == NULL) {
        return RCP_CODE_SESSION_CLOSED_OR_INVALID;
    }
    return RCP_CODE_SUCCESS;
}

#ifdef __cplusplus
}
#endif

#endif