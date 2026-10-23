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

#ifndef EAT_PACKET_SENT_MANAGER_H
#define EAT_PACKET_SENT_MANAGER_H

#include "packet.h"
#include "rtt.h"
#include "packet_number_queue.h"
#include "hlist.h"
#include "connection_notifier.h"
#include "loss_detector.h"
#include "cache.h"
#include "packet_pacing.h"
#include "congestion_sender.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_MAX_OUTGOING_PACKETS 10000
#define SEND_INTERVAL_THRESHOLD 3
#define MBPS_TO_BPS 23  // 1MB/s转换为为8*1000*1000bps

typedef struct EAT_PacketSentManager {
    EAT_Connection *conn;
    EAT_EcnState *ecnState;
    EAT_PacketPacing pacing;
    EAT_CongestionSender ccSender;
    EAT_Rtt rtt;
    // The loss detector in every packet number space.
    EAT_LossDetector lossDetectors[EAT_MAX_PKT_NUM_SPACE_COUNT];
    // The packet that is not acked in every packet number space.
    PacketNumberQueue unAckedPackets[EAT_MAX_PKT_NUM_SPACE_COUNT];

    // The largest acked packet number in every packet number space.
    uint64_t largestAckedPackets[EAT_MAX_PKT_NUM_SPACE_COUNT];
    // The largest sent packet number in every packet number space.
    uint64_t largestSentPackets[EAT_MAX_PKT_NUM_SPACE_COUNT];
    // The least unAcked packet number in every packet number space.
    uint64_t leastUnAckedPackets[EAT_MAX_PKT_NUM_SPACE_COUNT];
    // The time that the most recent ack-eliciting packet was sent.
    uint64_t timeOfLastAckElicitingPacket[EAT_MAX_PKT_NUM_SPACE_COUNT];
    // The packet counts towards bytes in flight in every packet number space.
    uint64_t ackElicitingInflightBytes[EAT_MAX_PKT_NUM_SPACE_COUNT];

    uint64_t largestPacketsPeerKnowsIsAcked[EAT_MAX_PKT_NUM_SPACE_COUNT];

    // The first sent 1-rtt packet number.
    uint64_t firstAckElicitingOneRttPacket;

    // list element is EAT_AckedPacket
    Hlist ackedPackets;
    // list element is EAT_LostPacket
    Hlist lostPackets;

    EAT_ConnectionNotifier *notifier;

    // The packet counts towards bytes in flight in al packet number space.
    uint64_t inFlightBytes;
    uint64_t inFlightBytesAtAckStart;
    uint64_t inFlightBytesAtAckEnd;
    uint16_t ptoCount;

    bool isLargestAck;
    bool isPowerStartEnable;
    uint64_t largestAckedPacketSentTime;
    uint64_t powerStartRate;
    uint64_t remainPowerStartBytes;

    EAT_Cache packetCache;
    EAT_Cache samplerCache;
    uint64_t packetLost;
    // The most recently acked packet.
    uint64_t lastAckedPacket;
    uint64_t lastSentPacket;
    // Used to calculate packetSentRate, equals to the length of sent packets from last calculate time. Unit: byte
    uint64_t totalSentBytes;
    uint64_t rtoPacket;

    // This parameter is used to calculate the sending rate of samples in an SRtt.
    uint64_t samplingBytes;
    uint64_t samplingLastTime;
    uint64_t samplingPacketSendRate;
} EAT_PacketSentManager;

EAT_ErrorCode EAT_PacketSentManagerInitialize(EAT_PacketSentManager *sentManager);
void EAT_PacketSentManagerFinalize(EAT_PacketSentManager *sentManager);
void EAT_PacketSentManagerSetConnectionNotifier(EAT_PacketSentManager *sentManager, EAT_ConnectionNotifier *notifier);

void EAT_PacketSentManagerInvokeLossDetection(
    EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space, uint64_t receiveTime);
uint64_t EAT_PacketSentManagerGetLossTime(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace *space);
uint64_t EAT_PacketSentManagerGetPtoTime(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace *space);

void EAT_PacketSentManagerRemoveSentPacket(EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet);
bool EAT_PacketSentManagerMarkRetransmission(
    EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet, EAT_RetransmissionType type);
void EAT_PacketSentManagerAddLost(EAT_PacketSentManager *sentManager, const EAT_SerializedPacket *unAcked, bool isRto);

void EAT_PacketSentManagerOnPacketSent(EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet);
void EAT_PacketSentManagerOnEcn(EAT_PacketSentManager *sentManager, const EAT_AckECN *ecn, EAT_PacketNumberSpace space,
    uint64_t now, uint64_t ackDelay);
void EAT_PacketSentManagerOnApplicationLimited(EAT_PacketSentManager *sentManager);
// when initial and handshake packet protection keys are discarded, this function need to be called because all packets
// that were sent with those keys can no longer be acked or the endpoint can not deal with the ack of those packets.
void EAT_PacketSentManagerOnPacketSpaceDiscarded(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space);

// Called when an ack frame is initially parsed.
void EAT_PacketSentManagerOnAckFrameStart(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level,
    uint64_t largestAcked, uint64_t ackDelayTime, uint64_t ackReceiveTime);
// Called when ack range [start, end) is received.
void EAT_PacketSentManagerOnAckRange(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level, uint64_t start,
    uint64_t end, uint64_t ackReceiveTime);
// Called when an ack frame is parsed completely.
void EAT_PacketSentManagerOnAckFrameEnd(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level,
    const EAT_AckECN *ecn, uint64_t ackReceiveTime, uint64_t ackDelay);

// 获取对端已确认最大Ack
uint64_t EAT_PacketSentManagerGetLargestPktPeerKnowsIsAcked(
    EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space);

static inline void EAT_PacketSentManagerDecreasePowerStartBytes(EAT_PacketSentManager *sentManager, uint16_t bytes)
{
    if (sentManager->remainPowerStartBytes == 0U) {
        return;
    }
    sentManager->remainPowerStartBytes = EAT_BytesMinus(sentManager->remainPowerStartBytes, bytes);
}

static inline bool EAT_PacketSentManagerIsInPowerStart(EAT_PacketSentManager *sentManager)
{
    if (sentManager->isPowerStartEnable && sentManager->remainPowerStartBytes == 0U) {
        sentManager->isPowerStartEnable = false;
        sentManager->powerStartRate = 0U;
    }
    return sentManager->isPowerStartEnable;
}

static inline EAT_Ecn EAT_PacketSentManagerGetEcn(const EAT_PacketSentManager *sentManager)
{
    if (sentManager == NULL || sentManager->ecnState == NULL || !sentManager->ecnState->useEcn) {
        return ECN_NON_ECT;
    }
    return ECN_ECT_1;
}

#ifdef __cplusplus
}
#endif
#endif
