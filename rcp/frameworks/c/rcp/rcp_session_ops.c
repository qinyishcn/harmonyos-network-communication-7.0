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

#include <stdio.h>

#include "rcp.h"
#include "rcp_session_ops.h"

static Rcp_SessionOps *gSessionOps[(int)RCP_SESSION_TYPE_MAX] = {NULL};

void HMS_Rcp_RegisterSessionOps(Rcp_SessionType type, Rcp_SessionOps *sessionOps)
{
    gSessionOps[(int)type] = sessionOps;
}

Rcp_SessionOps *HMS_Rcp_GetSessionOps(Rcp_SessionType type)
{
    if (type >= RCP_SESSION_TYPE_MAX) {
        return NULL;
    }
    return gSessionOps[(int)type];
}
