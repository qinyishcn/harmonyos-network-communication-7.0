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

#include "api.h"
#include "log.h"

#include "proto.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_PROTO

static EAT_ProtoOps *g_eatProtoOpsTable[EAT_MAX_COUNT_OF_PROTO_TYPE] = {0};

static const char *g_eatProtoDesc[EAT_MAX_COUNT_OF_PROTO_TYPE] = {
    "GENERIC",     // EAT_PROTO_GENERIC
    "UNIFIED_BUS", // EAT_PROTO_UNIFIED_BUS
};

const char *EAT_GetProtoDesc(EAT_ProtoType protoType)
{
    if (protoType >= EAT_PROTO_MAX) {
        return "INVALID";
    }

    return g_eatProtoDesc[(int)protoType];
}

void EAT_RegisterProtoOps(EAT_ProtoType protoType, EAT_ProtoOps *ops)
{
    int t = ((int)protoType);
    if (t >= EAT_MAX_COUNT_OF_PROTO_TYPE) {
        EAT_LOG_ERR("invalid proto type %d when register proto ops", t);
        return;
    }

    if (g_eatProtoOpsTable[t] != NULL) {
        EAT_LOG_WARN("proto ops for proto %s is not null, replace it", EAT_GetProtoDesc(t));
    }
    g_eatProtoOpsTable[t] = ops;

    EAT_LOG_INFO("register proto ops successfully for proto %s", EAT_GetProtoDesc(t));
}

void EAT_UnregisterProtoOps(EAT_ProtoType protoType)
{
    int t = ((int)protoType);
    if (t >= EAT_MAX_COUNT_OF_PROTO_TYPE) {
        EAT_LOG_ERR("invalid proto type %d when unregister proto ops", t);
        return;
    }

    g_eatProtoOpsTable[t] = NULL;
}

EAT_ProtoOps *EAT_GetProtoOps(EAT_ProtoType protoType)
{
    int t = ((int)protoType);
    if (t >= EAT_MAX_COUNT_OF_PROTO_TYPE) {
        EAT_LOG_ERR("invalid proto type %d when unregister proto ops", t);
        return NULL;
    }

    return g_eatProtoOpsTable[t];
}

EAT_ErrorCode EAT_ProtoInit(EAT_ProtoType type, EAT_Proto *proto)
{
    if (type >= EAT_PROTO_MAX) {
        EAT_LOG_ERR("invalid proto type %d", (int)type);
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_ProtoOps *ops = EAT_GetProtoOps(type);
    if (ops == NULL) {
        EAT_LOG_ERR("proto %s is not registered", EAT_GetProtoDesc(type));
        return EAT_ERROR_CODE_FAILED;
    }

    proto->type = type;
    proto->ops = ops;
    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_ProtoUninit(EAT_Proto *proto)
{
    proto->type = EAT_PROTO_MAX;
    proto->ops = NULL;
}
