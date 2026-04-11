/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
