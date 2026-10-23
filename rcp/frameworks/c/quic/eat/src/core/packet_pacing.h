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

#ifndef EAT_PACKET_PACING_H
#define EAT_PACKET_PACING_H

#include "packet.h"
#include "congestion_sender.h"
#include "congestion_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_PacketPacing {
    uint32_t initialBurstSize;
    uint32_t burstTokens;
    uint32_t lumpyTokens;
    uint64_t delayRemain;
    uint64_t idealNextPacketSendTime;
    bool pacingLimited;
} EAT_PacketPacing;

void EAT_PacketPacingInitialize(EAT_PacketPacing *pacing);
void EAT_PacketPacingOnPacketSent(EAT_PacketPacing *pacing, EAT_SerializedPacket *packet, uint64_t bytesInFlight);
uint64_t EAT_PacketPacingNextSendingTime(EAT_PacketPacing *pacing, uint64_t now, uint64_t bytesInFlight);

#ifdef __cplusplus
}
#endif
#endif
