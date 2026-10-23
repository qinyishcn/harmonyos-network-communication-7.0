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

#ifndef EAT_PACKET_RECEIVED_MANAGER_H
#define EAT_PACKET_RECEIVED_MANAGER_H

#include <stdint.h>

#include "packet.h"
#include "range.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_ReceivedHeaderInfo {
    EAT_PacketType packetType;
    uint64_t packetNumber;
    uint32_t bufferLen;
    EAT_Ecn ecn;
} EAT_ReceivedHeaderInfo;

typedef struct EAT_AckTracker {
    EAT_PacketNumberSpace space;

    uint64_t unackedPacketsCnt;
    EAT_Range packetNumbersToAck;

    uint64_t largestAckedReceiveTime;
    uint64_t largestReceivedPacketWithAck;
    uint64_t leastUnAcked;

    uint64_t numReTransmittablePacketsReceivedSinceLastAckSent;
    uint64_t ackFrequency;
    // Time that an ACK needs to be sent
    uint64_t ackTimeout;
    uint64_t delayedAckTimeoutUs;

    bool isReceivedEcn;
    EAT_AckECN receivedEcn;

    // 最近接收的报文是否为需要回复ACK
    bool lastReceivedPktIsAckEliciting;

    EAT_AckFrame ackFrame;
} EAT_AckTracker;

typedef struct EAT_PacketReceivedManager {
    EAT_Connection *conn;
    EAT_AckTracker ackTrackers[EAT_MAX_PKT_NUM_SPACE_COUNT];
    bool lastPacketIsAckEliciting;
} EAT_PacketReceivedManager;

EAT_ErrorCode EAT_PacketReceivedManagerInitialize(EAT_PacketReceivedManager *manager);
void EAT_PacketReceivedManagerFinalize(EAT_PacketReceivedManager *manager);
void EAT_PacketReceivedManagerSetAckConfig(
    EAT_PacketReceivedManager *manager, uint64_t ackFrequency, uint64_t delayedAckTimeoutUs);

void EAT_PacketReceivedManagerOnPacketReceived(
    EAT_PacketReceivedManager *manager, const EAT_ReceivedHeaderInfo *headerInfo, uint64_t receiptTime);

EAT_AckFrame *EAT_PacketReceivedManagerGetAckFrame(
    EAT_PacketReceivedManager *manager, EAT_PacketNumberSpace space, uint64_t now);

void EAT_PacketReceivedManagerOnAckSent(
    EAT_PacketReceivedManager *manager, EAT_PacketNumberSpace space, const EAT_AckFrame *ackFrame, uint64_t now);

EAT_PacketNumberSpace EAT_PacketReceivedManagerGetNeedAckSpace(EAT_PacketReceivedManager *manager, uint64_t now);

#ifdef __cplusplus
}
#endif

#endif