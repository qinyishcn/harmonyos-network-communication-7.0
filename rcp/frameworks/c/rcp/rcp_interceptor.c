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