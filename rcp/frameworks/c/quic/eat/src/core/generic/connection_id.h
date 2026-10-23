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

#ifndef EAT_CONNECTION_ID_H
#define EAT_CONNECTION_ID_H

#include <stdint.h>
#include "defines.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_ConnectionId {
    union {
        uint8_t flags;
        struct {
            // for source CIDs, means peer has sent a packet use it.
            // for destination CIDs means local has sent a packet use it.
            uint8_t isUsed : 1;
            // need to be sent either it has never been sent or it was previously lost and need retransmite.
            uint8_t isNeedSend : 1;
            // previously sent and has been acknowledged by the peer.
            uint8_t isAcked : 1;
            uint8_t isRetired : 1;
            uint8_t hasRestToken : 1;
        };
    } state;

    uint64_t seqNumber;
    uint8_t length;
    uint8_t data[EAT_CID_MAX_LEN];
    uint8_t resetToken[EAT_STATELESS_RESET_TOKEN_LEN];
} EAT_ConnectionId;

static inline uint64_t EAT_ConnCidToUint(const EAT_ConnectionId *cid)
{
    int size = EAT_MIN((uint8_t)sizeof(uint64_t), cid->length);
    uint64_t ret = 0;
    uint8_t *ptr = (uint8_t *)&ret;
    for (int i = 0; i < size; i++) {
        ptr[i] = cid->data[i];
    }
    return ret;
}

EAT_ConnectionId *EAT_ConnNewRandomCid(uint32_t tpgn, uint8_t tpgnFlag);

#ifdef __cplusplus
}
#endif
#endif
