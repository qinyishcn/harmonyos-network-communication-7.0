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

#ifndef EAT_PROTO_PROVIDER_H
#define EAT_PROTO_PROVIDER_H

#include "eat.h"

#ifdef __cplusplus
extern "C" {
#endif

struct EAT_BaseConnection;

/* transport protocol type for EAT */
typedef enum EAT_ProtoType {
    EAT_PROTO_GENERIC = 0,
    EAT_PROTO_UNIFIED_BUS,
    EAT_PROTO_MAX,
} EAT_ProtoType;

#define EAT_MAX_COUNT_OF_PROTO_TYPE (int)EAT_PROTO_MAX

/* transport protocol operations for EAT */
typedef struct EAT_ProtoOps {
    EAT_ErrorCode (*run)(EAT *eat, uint64_t currentTimeUs, uint64_t *timerUs);
} EAT_ProtoOps;

void EAT_RegisterProtoOps(EAT_ProtoType protoType, EAT_ProtoOps *ops);
void EAT_UnregisterProtoOps(EAT_ProtoType protoType);
EAT_ProtoOps *EAT_GetProtoOps(EAT_ProtoType protoType);
const char *EAT_GetProtoDesc(EAT_ProtoType protoType);

#ifdef __cplusplus
}
#endif

#endif