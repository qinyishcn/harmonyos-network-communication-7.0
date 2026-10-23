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

#ifndef EAT_RECEIVER_H
#define EAT_RECEIVER_H

#include <stdint.h>
#include <stdbool.h>

#include "packet.h"
#include "packet_received_manager.h"
#include "platform_mutex.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_Receiver {
    EAT_PacketReceivedManager receivedManager;

    uint64_t recvWindow;
    // Sum of non-duplicate received/buffered bytes across all streams and ta. bytesReceived <= recvWindow.
    uint64_t bytesReceived;
    // An accumulator for delivered bytes across all streams and ta.
    uint64_t bytesDeliveredAccumulator;

    // Largest successfully decrypted packet number per packet number space.
    uint64_t largestPacketNumber[EAT_PKT_NUM_SPC_NUMS];
    EAT_Packet *receivedPacketList;
    EAT_Packet **receivedPacketListTail;

    uint64_t lastReceivedPacketTime;
    EAT_EncryptionLevel lastDecryptedPacketLevel;
    EAT_ReceivedHeaderInfo lastHeader;
} EAT_Receiver;

EAT_ErrorCode EAT_ReceiverInitialize(EAT_Receiver *receiver, uint64_t recvWindow);
void EAT_ReceiverFinalize(EAT_Receiver *receiver);

// Called when a packet has been received, but before it is validated or parsed.
void EAT_ReceiverOnReceivePackets(
    EAT_Receiver *receiver, EAT_Packet *receivedPackets, EAT_Packet **receivedPacketsTail);
void EAT_ReceiverProcessPendingPackets(EAT_Receiver *receiver);

// Sum of in-order received/buffered bytes across all streams.
void EAT_ReceiverOnBytesReceived(EAT_Receiver *receiver, uint64_t bytes);

// Called when bytes received from the peer are delivered to user.
// This may trigger the sending of MAX_DATA frame.
void EAT_ReceiverOnBytesDelivered(EAT_Receiver *receiver, uint64_t bytes);

static inline bool EAT_ReceiverHasPacketsToProcess(const EAT_Receiver *receiver)
{
    return receiver->receivedPacketList != NULL;
}

static inline void EAT_ReceiverSetLastPacketIsAckEliciting(EAT_Receiver *receiver, bool ackEliciting)
{
    receiver->receivedManager.lastPacketIsAckEliciting = ackEliciting;
}

static inline bool EAT_ReceiverHasPacketsToAck(EAT_Receiver *receiver, uint64_t now)
{
    EAT_PacketNumberSpace space = EAT_PacketReceivedManagerGetNeedAckSpace(&receiver->receivedManager, now);
    if (space == EAT_PKT_NUM_SPC_NUMS || EAT_PktNumSpaceToEncryptionLevel(space) > receiver->lastDecryptedPacketLevel) {
        return false;
    }
    return true;
}

static inline void EAT_ReceiverSetLargestReceivedPacketWithAck(
    EAT_Receiver *receiver, EAT_EncryptionLevel level, uint64_t packetNumber)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    receiver->receivedManager.ackTrackers[space].largestReceivedPacketWithAck = packetNumber;
}

static inline uint64_t EAT_ReceiverGetLargestReceivedPacketWithAck(EAT_Receiver *receiver, EAT_EncryptionLevel level)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return UINT64_MAX;
    }

    return receiver->receivedManager.ackTrackers[space].largestReceivedPacketWithAck;
}

#ifdef __cplusplus
}
#endif
#endif