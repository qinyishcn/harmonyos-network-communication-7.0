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

#include "defines.h"
#include <securec.h>
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_DEFINES

uint16_t EAT_EncodeVariableInt(uint64_t value, EAT_PacketBuffer *b)
{
    if (value < VAR_INT_1_BYTES_UPPER_LIMIT) {
        if (!EAT_PacketBufferPutU8(b, (uint8_t)value)) {
            goto ERR;
        }
        return sizeof(uint8_t);
    } else if (value < VAR_INT_2_BYTES_UPPER_LIMIT) {
        if (!EAT_PacketBufferPutU16(b, (uint16_t)value | HEAD_2_BYTES)) {
            goto ERR;
        }
        return sizeof(uint16_t);
    } else if (value < VAR_INT_4_BYTES_UPPER_LIMIT) {
        if (!EAT_PacketBufferPutU32(b, (uint32_t)value | HEAD_4_BYTES)) {
            goto ERR;
        }
        return sizeof(uint32_t);
    } else if (value < VAR_INT_8_BYTES_UPPER_LIMIT) {
        if (!EAT_PacketBufferPutU64(b, value | HEAD_8_BYTES)) {
            goto ERR;
        }
        return sizeof(uint64_t);
    } else {
        EAT_LOG_ERR("too huge num to encode into variable int: %llu", (unsigned long long)value);
        return 0U;
    }
ERR:
    EAT_LOG_ERR("not enough space for encode variable int");
    return 0U;
}

uint16_t EAT_DecodeVariableInt(uint64_t *value, EAT_PacketBuffer *b)
{
    uint16_t typeSize = 0;
    if (EAT_PacketBufferLeft(b) < sizeof(uint8_t)) {
        return 0U;
    }
    uint8_t typeNum = *(EAT_PacketBufferTail(b)) & GET_TYPE_BYTES;
    switch (typeNum) {
        case TYPE_1_BYTES: {
            uint8_t data;
            (void)EAT_PacketBufferPopU8(b, &data);
            *value = data & MAX_1_BYTES;
            typeSize = sizeof(uint8_t);
            break;
        }
        case TYPE_2_BYTES: {
            uint16_t data;
            if (!EAT_PacketBufferPopU16(b, &data)) {
                goto ERR;
            }
            typeSize = sizeof(uint16_t);
            *value = data & MAX_2_BYTES;
            break;
        }
        case TYPE_4_BYTES: {
            uint32_t data;
            if (!EAT_PacketBufferPopU32(b, &data)) {
                goto ERR;
            }
            typeSize = sizeof(uint32_t);
            *value = data & MAX_4_BYTES;
            break;
        }
        case TYPE_8_BYTES: {
            uint64_t data;
            if (!EAT_PacketBufferPopU64(b, &data)) {
                goto ERR;
            }
            typeSize = sizeof(uint64_t);
            *value = data & MAX_8_BYTES;
            break;
        }
        default:
            EAT_LOG_ERR("unknow type for variable int");
            return 0U;
    }
    return typeSize;
ERR:
    EAT_LOG_ERR("not enough space for decode variable int");
    return 0U;
}

const uint32_t EAT_SUPPORTED_VERSIONS[] = {
    /* QUICv1 */
    0x00000001};

inline size_t EAT_GetSupportedVersionNums(void)
{
    return sizeof(EAT_SUPPORTED_VERSIONS) / sizeof(EAT_SUPPORTED_VERSIONS[0]);
}

inline uint32_t EAT_GetSupportedVersion(size_t index)
{
    size_t nums = EAT_GetSupportedVersionNums();
    if (index >= nums) {
        return 0;
    }
    return EAT_SUPPORTED_VERSIONS[index];
}

inline bool EAT_IsSupportedVersion(uint32_t version)
{
    uint32_t i;
    size_t nums = EAT_GetSupportedVersionNums();
    for (i = 0; i < nums; i++) {
        if (EAT_SUPPORTED_VERSIONS[i] == version) {
            return true;
        }
    }
    return false;
}
