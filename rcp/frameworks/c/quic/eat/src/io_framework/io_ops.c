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

#include "eat.h"
#include "log.h"
#include "huio_api_epoll.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

static EAT_IoOps *g_eatIoOpsVec[1] = {NULL};

void EAT_RegisterIoOps(EAT_IoType opsType, EAT_IoOps *ioOps)
{
    if (opsType == EAT_IO_TYPE_SOCKET) {
        g_eatIoOpsVec[0] = ioOps;
    } else {
        EAT_LOG_WARN("register ioOps with invalid opsType");
    }
}

EAT_IoOps *EAT_GetIoOps(EAT_IoType opsType)
{
    if (opsType == EAT_IO_TYPE_SOCKET) {
        if (g_eatIoOpsVec[0] == NULL) {
            huio_epoll_constructor();
        }
        return g_eatIoOpsVec[0];
    }
    return NULL;
}