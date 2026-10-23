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

#include "packet_sent_manager.h"

#include "log.h"
#include "sender.h"
#include "clock.h"
#include "connection.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_SENT_MANAGER

#define EAT_SMALL_PACKET_NUMBER_QUEUE_SIZE 128

static inline EAT_SerializedPacket *EAT_GetSerialPacket(PacketNumberQueue *unAckedPackets, uint64_t packetNumber)
{
    PacketNumberQueueNode *node = PacketNumberQueueFind(unAckedPackets, packetNumber);
    if (node == NULL) {
        return NULL;
    }
    return EAT_CONTAINER_OF(node, EAT_SerializedPacket, unackedNode);
}

static inline void EAT_PacketSentManagerClearAckedPackets(EAT_PacketSentManager *sentManager)
{
    EAT_AckedPacket *acked = NULL;
    HLIST_FOR_EACH_POP(acked, EAT_AckedPacket, node, &sentManager->ackedPackets)
    {
        EAT_CacheFree(&sentManager->packetCache, acked);
    }
}

static inline void EAT_PacketSentManagerCleaLostPackets(EAT_PacketSentManager *sentManager)
{
    EAT_LostPacket *lostPacket = NULL;
    HLIST_FOR_EACH_POP(lostPacket, EAT_LostPacket, node, &sentManager->lostPackets)
    {
        EAT_CacheFree(&sentManager->packetCache, lostPacket);
    }
}

void EAT_PacketSentManagerInvokeLossDetection(
    EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space, uint64_t receiveTime)
{
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }
    // empty the lostPackets
    EAT_PacketSentManagerCleaLostPackets(sentManager);

    // spurious loss
    EAT_LossDetectorSpuriousLossesDetect(
        &sentManager->lossDetectors[space], space, sentManager->largestAckedPackets[space], receiveTime);

    // start to detect lost packets
    EAT_LossDetectorLossesDetect(&sentManager->lossDetectors[space], space, receiveTime);

    // marking packet loss retransmission
    EAT_LostPacket *lost = NULL;
    EAT_SerializedPacket *packet = NULL;
    HLIST_FOR_EACH(lost, EAT_LostPacket, node, &sentManager->lostPackets)
    {
        packet = EAT_GetSerialPacket(&sentManager->unAckedPackets[space], lost->packetNumber);
        if (packet == NULL) {
            break;
        }
        (void)EAT_PacketSentManagerMarkRetransmission(sentManager, packet, EAT_RETRANSMISSION_LOSS);
        packet->firstSentAfterLoss = sentManager->largestSentPackets[space] + 1;
        if (packet->hasReTransmittableFrames == 1 && (packet->inFlight == 1)) {
            sentManager->inFlightBytes = EAT_BytesMinus(sentManager->inFlightBytes, packet->encryptedLen);
            sentManager->ackElicitingInflightBytes[space] =
                EAT_BytesMinus(sentManager->ackElicitingInflightBytes[space], packet->encryptedLen);
            packet->inFlight = 0;
        }
        if (packet->hasReTransmittableFrames != 1) {
            EAT_PacketSentManagerRemoveSentPacket(sentManager, packet);
        }
    }
    EAT_ConnSetPacingAlarm(sentManager->conn);
}

uint64_t EAT_PacketSentManagerGetLossTime(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace *space)
{
    uint64_t lossTime = EAT_LossDetectorGetTimeout(&sentManager->lossDetectors[0]);
    *space = EAT_PKT_NUM_SPC_INITIAL;

    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        uint64_t timeout = EAT_LossDetectorGetTimeout(&sentManager->lossDetectors[i]);
        if (timeout != 0 && (lossTime == 0 || lossTime > timeout)) {
            lossTime = timeout;
            *space = i;
        }
    }
    return lossTime;
}

uint64_t EAT_PacketSentManagerGetPtoTime(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace *space)
{
    uint64_t ptoTimeout = UINT64_MAX;
    *space = EAT_PKT_NUM_SPC_NUMS;
    if (sentManager->notifier == NULL || sentManager->notifier->handler == NULL) {
        return ptoTimeout;
    }

    uint32_t rttVar = sentManager->rtt.rttVariation * EAT_PTO_TIME_MULTIPLES;
    uint64_t duration = (sentManager->rtt.smoothedRtt +
                         EAT_MAX(rttVar, (uint32_t)sentManager->conn->base.config.granularityTimeUs << 1) +
                         sentManager->rtt.maxAckDelay * EAT_US_PER_MS) *
                        (1U << sentManager->ptoCount);

    if (sentManager->inFlightBytes == 0U) {
        if (EAT_ConnIsPeerCompleteAddressValidation(sentManager->notifier->handler)) {
            return ptoTimeout;
        }

        ptoTimeout = EAT_CurrentTimeUs64() + duration;
        if (EAT_ConnIsEncryptionKeyAvailable(sentManager->notifier->handler, EAT_ENCRYPTION_LEVEL_HANDSHAKE)) {
            *space = EAT_PKT_NUM_SPC_HANDSHAKE;
        } else {
            *space = EAT_PKT_NUM_SPC_INITIAL;
        }
    } else {
        uint64_t time = UINT64_MAX;
        *space = EAT_PKT_NUM_SPC_INITIAL;
        PACKET_NUMBER_SPACE_FOR_EACH(i)
        {
            if (sentManager->ackElicitingInflightBytes[i] == 0 ||
                sentManager->timeOfLastAckElicitingPacket[i] == UINT64_MAX) {
                continue;
            }
            if (i == EAT_PKT_NUM_SPC_APP_DATA && !EAT_ConnIsHandshakeCompleted(sentManager->notifier->handler)) {
                continue;
            }
            if (i != EAT_PKT_NUM_SPC_APP_DATA && !EAT_ConnIsHandshakeCompleted(sentManager->notifier->handler)) {
                time = sentManager->timeOfLastAckElicitingPacket[i] +
                       EAT_MIN(EAT_MSTOUS(sentManager->conn->base.config.handshakePtoTimeoutMs), duration);
            } else {
                time = sentManager->timeOfLastAckElicitingPacket[i] + duration;
            }
            if (time < ptoTimeout) {
                ptoTimeout = time;
                *space = i;
            }
        }
    }

    return ptoTimeout;
}

void EAT_PacketSentManagerRemoveSentPacket(EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet)
{
    if (sentManager == NULL || packet == NULL) {
        return;
    }
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    EAT_LOG_DTL(
        "in packet space %u , removing the packet %lu from sent packet list .", (uint32_t)space, packet->packetNumber);
    PacketNumberQueueRemove(&sentManager->unAckedPackets[space], packet->packetNumber);
    EAT_SerializedPacketDelete(packet, sentManager->conn);
}

EAT_ErrorCode EAT_PacketSentManagerInitialize(EAT_PacketSentManager *sentManager)
{
    EAT_LOG_DTL("initializing sent packet manager");
    EAT_Sender *sender = EAT_CONTAINER_OF(sentManager, EAT_Sender, sentManager);
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    sentManager->conn = conn;
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        if (i == EAT_PKT_NUM_SPC_APP_DATA) {
            PacketNumberQueueInit(&sentManager->unAckedPackets[i], EAT_PACKET_NUMBER_QUEUE_INITIAL_SIZE);
        } else {
            PacketNumberQueueInit(&sentManager->unAckedPackets[i], EAT_SMALL_PACKET_NUMBER_QUEUE_SIZE);
        }
        sentManager->largestAckedPackets[i] = UINT64_MAX;
        sentManager->largestSentPackets[i] = UINT64_MAX;
        sentManager->timeOfLastAckElicitingPacket[i] = 0U;
        sentManager->ackElicitingInflightBytes[i] = 0U;
        sentManager->leastUnAckedPackets[i] = 0U;
        sentManager->largestPacketsPeerKnowsIsAcked[i] = 0U;
        EAT_LossDetectorInitialize(&sentManager->lossDetectors[i]);
    }

    HLIST_INIT(&sentManager->ackedPackets);
    HLIST_INIT(&sentManager->lostPackets);
    EAT_RttInitialize(&sentManager->rtt);
    sentManager->inFlightBytes = 0U;
    sentManager->ptoCount = 0U;
    sentManager->notifier = NULL;
    sentManager->firstAckElicitingOneRttPacket = UINT64_MAX;
    sentManager->packetLost = 0U;
    EAT_CacheInit(&sentManager->packetCache, EAT_MAX(sizeof(EAT_AckedPacket), sizeof(EAT_LostPacket)));
    EAT_CacheInit(&sentManager->samplerCache, EAT_MAX(sizeof(EAT_BandwidthSampleState), sizeof(EAT_BandwidthSample)));
    sentManager->totalSentBytes = 0U;

    EAT_PacketPacingInitialize(&sentManager->pacing);
    if (conn->base.config.powerStartBytes > 0U && conn->base.config.powerStartRate > 0U) {
        sentManager->isPowerStartEnable = true;
        sentManager->remainPowerStartBytes = conn->base.config.powerStartBytes;
        sentManager->powerStartRate = conn->base.config.powerStartRate;
        EAT_LOG_INFO(
            "PowerStart bytes: %lu, rate: %lu", sentManager->remainPowerStartBytes, sentManager->powerStartRate);
    }
    EAT_CongestionControlConfig config = {
        .cc = conn->base.config.ccAlgorithm,
        .rttStats = &sentManager->rtt,
        .cache = &sentManager->samplerCache,
        .mtu = conn->base.config.mtu,
        .enableUpdateStats = conn->base.config.enableUpdateStats,
    };
    EAT_ErrorCode err = EAT_CongestionSenderInitialize(&sentManager->ccSender, &config);
    return err;
}

void EAT_PacketSentManagerFinalize(EAT_PacketSentManager *sentManager)
{
    EAT_SerializedPacket *pkt = NULL;
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[i];
        PACKET_NUMBER_QUEUE_FOR_EACH(idx, unAckedPackets)
        {
            PacketNumberQueueNode *node = PacketNumberQueueFind(unAckedPackets, idx);
            if (node == NULL) {
                continue;
            }

            pkt = EAT_CONTAINER_OF(node, EAT_SerializedPacket, unackedNode);
            EAT_SerializedPacketDelete(pkt, sentManager->conn);
        }
        PacketNumberQueueUninit(&sentManager->unAckedPackets[i]);
    }

    EAT_CongestionSenderFinalize(&sentManager->ccSender);
    EAT_PacketSentManagerClearAckedPackets(sentManager);
    EAT_PacketSentManagerCleaLostPackets(sentManager);
    EAT_CacheUninit(&sentManager->packetCache);
    EAT_CacheUninit(&sentManager->samplerCache);
    free(sentManager->ecnState);
    sentManager->ecnState = NULL;
    EAT_LOG_DTL("sent packet manager was destroyed");
}

void EAT_PacketSentManagerSetConnectionNotifier(EAT_PacketSentManager *sentManager, EAT_ConnectionNotifier *notifier)
{
    sentManager->notifier = notifier;
}

void EAT_PacketSentManagerOnPacketSent(EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        EAT_SerializedPacketDelete(packet, sentManager->conn);
        return;
    }

    uint64_t preBytesInFlight = sentManager->inFlightBytes;
    packet->hasReTransmittableFrames = EAT_SerializedPacketHasReTransmittableFrames(packet) ? 1 : 0;
    if (packet->hasReTransmittableFrames == 1) {
        sentManager->inFlightBytes += packet->encryptedLen;
        packet->inFlight = 1;
        if (packet->isAckEliciting == 1) {
            sentManager->timeOfLastAckElicitingPacket[space] = packet->sentTime;
            sentManager->ackElicitingInflightBytes[space] += packet->encryptedLen;
            if (sentManager->firstAckElicitingOneRttPacket == UINT64_MAX &&
                packet->encryptLevel == EAT_ENCRYPTION_LEVEL_1_RTT) {
                sentManager->firstAckElicitingOneRttPacket = packet->packetNumber;
                EAT_LOG_DTL("OnPacketSent: first ack eliciting 1-RTT packet is %lu", packet->packetNumber);
            }
        }
    }

    PacketNumberQueue *sentPackets = &sentManager->unAckedPackets[space];
    sentManager->largestSentPackets[space] = packet->packetNumber;
    if (packet->isAckEliciting == 1 && !PacketNumberQueueInsert(sentPackets, &packet->unackedNode)) {
        EAT_LOG_ERR("failed to insert packet %lu to sent packet queue", packet->packetNumber);
        EAT_SerializedPacketDelete(packet, sentManager->conn);
        return;
    }
    EAT_LOG_DTL("OnPacketSent: space:%u pkn:%lu sentTime:%lu hasReTransmittableFrames:%u isAckEliciting:%u hasTa:%u",
        (int)space, packet->packetNumber, packet->sentTime, packet->hasReTransmittableFrames, packet->isAckEliciting,
        packet->hasTa);

    if (EAT_ConnIsCongestionControlEnabled(sentManager->conn) && space == EAT_PKT_NUM_SPC_APP_DATA) {
        EAT_PacketPacingOnPacketSent(&sentManager->pacing, packet, preBytesInFlight);
    }

    // 如果已有ACK发送，则重置tracker->lastReceivedPktIsAckEliciting
    if (packet->largestAckedIfContainsAck != 0) {
        EAT_AckTracker *tracker = &sentManager->conn->packetReceiver.receivedManager.ackTrackers[space];
        tracker->lastReceivedPktIsAckEliciting = false;
    }
    sentManager->lastSentPacket = packet->packetNumber;

    if (packet->isAckEliciting == 0) {
        EAT_SerializedPacketDelete(packet, sentManager->conn);
    }
}

void EAT_PacketSentManagerOnEcn(EAT_PacketSentManager *sentManager, const EAT_AckECN *ecn, EAT_PacketNumberSpace space,
    uint64_t now, uint64_t ackDelay)
{
    if (sentManager->ecnState == NULL || ecn == NULL || !EAT_ConnIsCongestionControlEnabled(sentManager->conn)) {
        return;
    }

    EAT_EcnState *ecnState = sentManager->ecnState;
    EAT_EcnEvent ecnEvent = {
        .ackedBytes = EAT_BytesMinus(sentManager->inFlightBytesAtAckStart, sentManager->inFlightBytesAtAckEnd),
        .ceBytes = sentManager->isLargestAck ? (ecn->ceBytes - ecnState->ceBytes[space]) : 0U,
        .ackDelay = ackDelay,
        .largestAckedPacketSentTime = sentManager->largestAckedPacketSentTime,
        .now = now,
    };

    EAT_CongestionSenderOnEcn(&sentManager->ccSender, &ecnEvent);
    ecnState->ceBytes[space] = ecn->ceBytes;
    EAT_LOG_DTL("OnEcn ackedBytes:%lu ceBytes:%lu", ecnEvent.ackedBytes, ecnEvent.ceBytes);
}

void EAT_PacketSentManagerOnApplicationLimited(EAT_PacketSentManager *sentManager)
{
    EAT_CongestionSenderOnApplicationLimited(&sentManager->ccSender, sentManager->inFlightBytes);
}

void EAT_PacketSentManagerOnPacketSpaceDiscarded(EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space)
{
    if (sentManager == NULL || space >= EAT_PKT_NUM_SPC_APP_DATA) {
        return;
    }
    EAT_LOG_DTL("OnPacketSpaceDiscarded : space %d is discarded ", (int)space);

    // empty the packets sent in this packet number space.
    PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[space];
    if (PacketNumberQueueGetSize(unAckedPackets) != 0) {
        PACKET_NUMBER_QUEUE_FOR_EACH(idx, unAckedPackets)
        {
            PacketNumberQueueNode *node = PacketNumberQueueFind(unAckedPackets, idx);
            if (node == NULL) {
                continue;
            }
            EAT_SerializedPacket *packet = EAT_CONTAINER_OF(node, EAT_SerializedPacket, unackedNode);
            if (packet->hasReTransmittableFrames == 1 && (packet->inFlight == 1)) {
                sentManager->inFlightBytes = EAT_BytesMinus(sentManager->inFlightBytes, packet->encryptedLen);
                sentManager->ackElicitingInflightBytes[space] =
                    EAT_BytesMinus(sentManager->ackElicitingInflightBytes[space], packet->encryptedLen);
                packet->inFlight = 0;
            }
            EAT_SerializedPacketDelete(packet, sentManager->conn);
        }
        PacketNumberQueueReset(&sentManager->unAckedPackets[space]);
    }

    // reset the loss detector
    EAT_LossDetectorReset(&sentManager->lossDetectors[space]);
    sentManager->ptoCount = 0U;
    sentManager->timeOfLastAckElicitingPacket[space] = 0U;
    sentManager->ackElicitingInflightBytes[space] = 0U;
    sentManager->inFlightBytes =
        EAT_BytesMinus(sentManager->inFlightBytes, sentManager->ackElicitingInflightBytes[space]);

    // reset the loss detection timer
    if (sentManager->notifier != NULL) {
        EAT_ConnSetLossDetectionAlarm(sentManager->notifier->handler, EAT_CurrentTimeUs64());
    }
}

void EAT_PacketSentManagerOnAckFrameStart(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level,
    uint64_t largestAcked, uint64_t ackDelayTime, uint64_t ackReceiveTime)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[space];
    EAT_SerializedPacket *ackedPacket = EAT_GetSerialPacket(unAckedPackets, largestAcked);
    if (sentManager->largestAckedPackets[space] == UINT64_MAX ||
        largestAcked > sentManager->largestAckedPackets[space]) {
        sentManager->largestAckedPackets[space] = largestAcked;
        sentManager->isLargestAck = true;
        sentManager->largestAckedPacketSentTime = ackedPacket != NULL ? ackedPacket->sentTime : 0U;
    } else {
        sentManager->isLargestAck = false;
        sentManager->largestAckedPacketSentTime = 0;
    }

    if (ackedPacket != NULL && ackedPacket->packetNumber == sentManager->largestAckedPackets[space]) {
        EAT_UpdateRtt(&sentManager->rtt, (uint32_t)(ackReceiveTime - ackedPacket->sentTime), (uint32_t)ackDelayTime,
            ackReceiveTime);
    }

    sentManager->inFlightBytesAtAckStart = sentManager->inFlightBytes;
    sentManager->lastAckedPacket = largestAcked;
}

static void EAT_ProcessAckedPacket(EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet)
{
    if (packet == NULL) {
        return;
    }
    const EAT_Frame *frame = NULL;
    HLIST_FOR_EACH(frame, EAT_Frame, node, &packet->retransmittableFrames)
    {
        if (sentManager->notifier != NULL) {
            sentManager->notifier->onFrameAcked(sentManager->notifier->handler, frame);
        }
    }

    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    if (packet->hasReTransmittableFrames == 1 && (packet->inFlight == 1)) {
        sentManager->inFlightBytes = EAT_BytesMinus(sentManager->inFlightBytes, packet->encryptedLen);
        sentManager->ackElicitingInflightBytes[space] =
            EAT_BytesMinus(sentManager->ackElicitingInflightBytes[space], packet->encryptedLen);
        packet->inFlight = 0;
    }
    EAT_PacketSentManagerRemoveSentPacket(sentManager, packet);
}

// 刷新对端已接收的LargestAcked
static void EAT_SentManagerUpdateLargestPeerKnowsAcked(EAT_PacketSentManager *sentManager,
    PacketNumberQueue *unAckedPackets, EAT_PacketNumberSpace space, EAT_AckedPacket *ackedPacket)
{
    // 1.获取pktNum与largestAcked关联关系
    EAT_SerializedPacket *unAckedPkt = EAT_GetSerialPacket(unAckedPackets, ackedPacket->packetNumber);
    if (unAckedPkt == NULL) {
        return;
    }
    EAT_LOG_DTL("pktNum: %lu, unAckedPkt->largestAckedIfContainsAck: %lu.", ackedPacket->packetNumber,
        unAckedPkt->largestAckedIfContainsAck);

    // 2.刷新largestPacketsPeerKnowsIsAcked
    sentManager->largestPacketsPeerKnowsIsAcked[space] =
        EAT_MAX(sentManager->largestPacketsPeerKnowsIsAcked[space], unAckedPkt->largestAckedIfContainsAck);
}

static void EAT_UpdateSentManagerLossDetectors(
    EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level, EAT_PacketNumberSpace space, uint64_t pktNumber)
{
    EAT_LostPacket *lostPacket = NULL;
    HLIST_FOR_EACH(lostPacket, EAT_LostPacket, node, &sentManager->lostPackets)
    {
        if (sentManager->lossDetectors[space].spuriousLossDetected) {
            break;
        }
        if (lostPacket->packetNumber == pktNumber && lostPacket->encryptLevel == level) {
            sentManager->lossDetectors[space].spuriousLossDetected = true;
            sentManager->lossDetectors[space].spuriousLossPacketNumber = lostPacket->packetNumber;
            sentManager->lossDetectors[space].spuriousLossSentTime = lostPacket->sentTime;
            break;
        }
    }
}

void EAT_PacketSentManagerOnAckRange(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level, uint64_t start,
    uint64_t end, uint64_t ackReceiveTime)
{
    EAT_LOG_DTL("PacketSenderOnAckRange: encryption level %d, range [%lu, %lu)", (int)level, start, end);

    // Process ack of MTUD
    if (sentManager->conn->base.config.enableDiscoverMtu && level == EAT_ENCRYPTION_LEVEL_1_RTT) {
        EAT_HandleDiscoverMtu(sentManager->conn, start, end);
    }

    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    bool updateRangeWithPeerKnowsLargestAck = sentManager->conn->base.config.updateRangeWithPeerKnowsLargestAck;
    uint64_t unProcessRangeStart = sentManager->leastUnAckedPackets[space];
    PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[space];
    for (uint64_t n = start; n < end; n++) {
        EAT_SerializedPacket *pkt = EAT_GetSerialPacket(unAckedPackets, n);
        if (pkt == NULL) {
            EAT_LOG_DTL("sent pkt %lu doesn't exist when processing ack range", n);
            continue;
        }

        EAT_UpdateSentManagerLossDetectors(sentManager, level, space, n);
        if (updateRangeWithPeerKnowsLargestAck && n < unProcessRangeStart) {
            continue;
        }

        if (EAT_ConnIsCongestionControlEnabled(sentManager->conn)) {
            EAT_OnPacketSentInfo info = {.packetNumber = pkt->packetNumber,
                .sentTime = pkt->sentTime,
                .hasReTransmittableFrames = (bool)pkt->hasReTransmittableFrames,
                .packetLen = pkt->encryptedLen,
                .isRetransmit = 0U,
                .packetOutState = &pkt->packetOutState};
            EAT_CongestionSenderOnAcked(&sentManager->ccSender, &info, ackReceiveTime, sentManager->lostPackets.size);
            EAT_AckedPacket *ackedPkt = (EAT_AckedPacket *)EAT_CacheAlloc(&sentManager->packetCache);
            if (ackedPkt == NULL) {
                EAT_LOG_ERR("failed to allocate memory for acked packet %lu", n);
                break;
            }

            ackedPkt->packetNumber = n;
            ackedPkt->bytesAcked = pkt->encryptedLen;
            ackedPkt->sentTime = pkt->sentTime;
            EAT_LOG_DTL("space %d, add packet %lu to acked packet list", (int)space, pkt->packetNumber);
            HlistAddHead(&sentManager->ackedPackets, &ackedPkt->node);

            if (updateRangeWithPeerKnowsLargestAck) {
                // 刷新对端已感知的最大ack
                EAT_SentManagerUpdateLargestPeerKnowsAcked(sentManager, unAckedPackets, space, ackedPkt);
            }
        }

        EAT_ProcessAckedPacket(sentManager, pkt);
    }
}

static void UnAckedRemoveObsoletePackets(EAT_PacketSentManager *sentManager, PacketNumberQueue *unAckedPackets)
{
    EAT_SerializedPacket *packet = NULL;
    while (PacketNumberQueueGetSize(unAckedPackets) > 0) {
        uint64_t leastUnAcked = PacketNumberQueueGetLeast(unAckedPackets);
        if (leastUnAcked == UINT64_MAX) {
            break;
        }
        packet = EAT_GetSerialPacket(unAckedPackets, leastUnAcked);
        if (packet == NULL) {
            break;
        }

        EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel);
        if (space >= EAT_PKT_NUM_SPC_NUMS) {
            break;
        }

        if (packet->isAckEliciting) {
            if (packet->inFlight == 1) {
                break;
            }

            // after packet is loss, the packet info should be in queue within 1-RTT.
            if (packet->firstSentAfterLoss != 0 &&
                packet->firstSentAfterLoss > sentManager->largestAckedPackets[space]) {
                break;
            }
        }

        if (packet->hasReTransmittableFrames == 1 && (packet->inFlight == 1)) {
            sentManager->inFlightBytes = EAT_BytesMinus(sentManager->inFlightBytes, packet->encryptedLen);
            sentManager->ackElicitingInflightBytes[space] =
                EAT_BytesMinus(sentManager->ackElicitingInflightBytes[space], packet->encryptedLen);
            packet->inFlight = 0;
        }
        EAT_PacketSentManagerRemoveSentPacket(sentManager, packet);
    }
}

static inline void SentManagerUpdateLeastUnAcked(
    EAT_PacketSentManager *sentManager, PacketNumberQueue *unAckedPackets, EAT_PacketNumberSpace space)
{
    uint64_t leastUnAcked = PacketNumberQueueGetLeast(unAckedPackets);
    if (leastUnAcked != UINT64_MAX) {
        sentManager->leastUnAckedPackets[space] = leastUnAcked;
    } else {
        sentManager->leastUnAckedPackets[space] = sentManager->largestSentPackets[space] + 1;
    }
    EAT_LOG_DTL("space %d, set to leastUnAckedPacket to %lu", (int)space, sentManager->leastUnAckedPackets[space]);
}

void EAT_PacketSentManagerOnAckFrameEnd(EAT_PacketSentManager *sentManager, EAT_EncryptionLevel level,
    const EAT_AckECN *ecn, uint64_t ackReceiveTime, uint64_t ackDelay)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }
    sentManager->inFlightBytesAtAckEnd = sentManager->inFlightBytes;
    EAT_PacketSentManagerOnEcn(sentManager, ecn, space, ackReceiveTime, ackDelay);
    EAT_PacketSentManagerInvokeLossDetection(sentManager, space, ackReceiveTime);

    // remove useless packet from unAckedPackets
    PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[space];
    UnAckedRemoveObsoletePackets(sentManager, unAckedPackets);
    SentManagerUpdateLeastUnAcked(sentManager, unAckedPackets, space);

    if (EAT_ConnIsCongestionControlEnabled(sentManager->conn)) {
        EAT_OnAckedEndInfo info = {
            .sentManager = sentManager,
            .bytesInFlight = sentManager->inFlightBytes,
            .priorInFlight = sentManager->inFlightBytesAtAckStart,
            .afterAckedInFlight = sentManager->inFlightBytesAtAckEnd,
            .ackTime = ackReceiveTime,
            .space = (uint8_t)space,
        };
        EAT_CongestionSenderOnAckedEnd(&sentManager->ccSender, &info);
    }

    if (sentManager->notifier != NULL) {
        if (EAT_ConnIsPeerCompleteAddressValidation(sentManager->notifier->handler)) {
            sentManager->ptoCount = 0U;
        }
        EAT_ConnSetLossDetectionAlarm(sentManager->notifier->handler, ackReceiveTime);
    }
    EAT_PacketSentManagerClearAckedPackets(sentManager);
}

uint64_t EAT_PacketSentManagerGetLargestPktPeerKnowsIsAcked(
    EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space)
{
    return sentManager->largestPacketsPeerKnowsIsAcked[space];
}

bool EAT_PacketSentManagerMarkRetransmission(
    EAT_PacketSentManager *sentManager, EAT_SerializedPacket *packet, EAT_RetransmissionType type)
{
    if (packet == NULL || type >= EAT_RETRANSMISSION_NUMS) {
        return false;
    }

    if ((packet->encryptLevel == EAT_ENCRYPTION_LEVEL_INITIAL ||
            packet->encryptLevel == EAT_ENCRYPTION_LEVEL_HANDSHAKE) &&
        sentManager->largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA] != UINT64_MAX &&
        sentManager->firstAckElicitingOneRttPacket != UINT64_MAX &&
        sentManager->largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA] >= sentManager->firstAckElicitingOneRttPacket) {
        // If the endpoint has received 1-rtt ack , it means that 1-rtt read and write keys of the peer are available.
        // The endpoint do not need to retransmit the initial or handshake packet.
        EAT_LOG_DTL("In space %u , packet %lu don't need to retransmit, retransmission type is %u , first 1-rtt "
                    "packet is %lu , largest acked 1-rtt packet is %lu",
            (uint32_t)EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel), packet->packetNumber, (uint32_t)type,
            sentManager->firstAckElicitingOneRttPacket, sentManager->largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA]);
        return false;
    }

    EAT_LOG_DTL("Retransmitted : space %u , pkt %lu , retransmission type : %d",
        (uint32_t)EAT_EncryptionLevelToPktNumSpace(packet->encryptLevel), packet->packetNumber, (int)type);

    const EAT_Frame *frame = NULL;
    bool ret = false;
    HLIST_FOR_EACH(frame, EAT_Frame, node, &packet->retransmittableFrames)
    {
        if (sentManager->notifier != NULL) {
            ret |= sentManager->notifier->onFrameRetransmit(sentManager->notifier->handler, frame, type);
        }
    }
    return ret;
}

void EAT_PacketSentManagerAddLost(EAT_PacketSentManager *sentManager, const EAT_SerializedPacket *unAcked, bool isRto)
{
    if (sentManager == NULL || unAcked == NULL || unAcked->hasReTransmittableFrames != 1) {
        return;
    }
    EAT_LostPacket *lostPacket = (EAT_LostPacket *)EAT_CacheAlloc(&sentManager->packetCache);
    if (lostPacket == NULL) {
        EAT_LOG_ERR("AddLost : failed to allocate memory for lost pkt %lu", unAcked->packetNumber);
        return;
    }

    lostPacket->packetNumber = unAcked->packetNumber;
    lostPacket->bytesLost = unAcked->encryptedLen;
    lostPacket->encryptLevel = unAcked->encryptLevel;
    lostPacket->sentTime = unAcked->sentTime;
    sentManager->packetLost++;
    if (isRto) {
        sentManager->rtoPacket++;
    }
    HlistAddTail(&sentManager->lostPackets, &lostPacket->node);
    EAT_LOG_DTL("AddLost : encryption level %d, pkt %lu, length %u", (int)lostPacket->encryptLevel,
        lostPacket->packetNumber, lostPacket->bytesLost);
}
