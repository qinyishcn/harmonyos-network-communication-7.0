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

#ifndef EAT_PROTO_H
#define EAT_PROTO_H

#include "proto_provider.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_Proto {
    EAT_ProtoType type;
    EAT_ProtoOps *ops;
} EAT_Proto;

EAT_ErrorCode EAT_ProtoInit(EAT_ProtoType type, EAT_Proto *proto);
void EAT_ProtoUninit(EAT_Proto *proto);

static inline EAT_ProtoType EAT_HeaderVersionToProtoType(EAT_HeadVersion headerVersion)
{
    switch (headerVersion) {
        case EAT_HEAD_VERSION_IETF_V1:
        case EAT_HEAD_VERSION_V1:
            return EAT_PROTO_GENERIC;
        case EAT_HEAD_VERSION_MAX:
        default:
            return EAT_PROTO_MAX;
    }
}

static inline EAT_ErrorCode EAT_ProtoRun(const EAT_Proto *proto, EAT *eat, uint64_t currentTimeUs, uint64_t *timerUs)
{
    // do not check input pointers here for performance
    return proto->ops->run(eat, currentTimeUs, timerUs);
}

#ifdef __cplusplus
}
#endif

#endif