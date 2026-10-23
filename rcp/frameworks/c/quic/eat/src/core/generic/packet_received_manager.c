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

#include "packet_received_manager.h"
#include "log.h"
#include "clock.h"
#include "securec.h"
#include "hlist.h"
#include "connection.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_RECEIVED_MANAGER

static void AckTrackerClearAckFrame(EAT_AckTracker *tracker)
{
    EAT_AckFrame *f = &tracker->ackFrame;
    if (f->ranges != NULL) {
        free(f->ranges);
        f->ranges = NULL;
    }
    (void)memset_s(f, sizeof(EAT_AckFrame), 0, sizeof(EAT_AckFrame));
    f->frame.frameType = EAT_FRAME_ACK_WITH_ECN;
    HLIST_INIT_NODE(&f->frame.node);
    f->largestAcked = UINT64_MAX;
}

EAT_ErrorCode EAT_PacketReceivedManagerInitialize(EAT_PacketReceivedManager *manager)
{
    EAT_LOG_DTL("initializing received packet manager");
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        EAT_AckTracker *tracker = &manager->ackTrackers[i];
        if (!EAT_RangeInit(&tracker->packetNumbersToAck, EAT_MAX_ALLOCATE_RANGE_COUNT)) {
            // Uninit the ranges of previously initialized number spaces
            for (EAT_PacketNumberSpace j = EAT_PKT_NUM_SPC_INITIAL; j < i; ++j) {
                EAT_RangeUninit(&manager->ackTrackers[j].packetNumbersToAck);
            }
            return EAT_ERROR_CODE_OUT_OF_MEM;
        }

        tracker->space = i;
        tracker->largestAckedReceiveTime = 0;
        tracker->leastUnAcked = UINT64_MAX;
        tracker->largestReceivedPacketWithAck = UINT64_MAX;
        tracker->numReTransmittablePacketsReceivedSinceLastAckSent = 0;
        tracker->ackTimeout = 0;
        tracker->ackFrequency = 0;
        tracker->delayedAckTimeoutUs = 0;
        tracker->lastReceivedPktIsAckEliciting = false;
        tracker->ackFrame.ranges = NULL;

        AckTrackerClearAckFrame(tracker);
    }
    manager->lastPacketIsAckEliciting = false;
    EAT_Receiver *r = EAT_CONTAINER_OF(manager, EAT_Receiver, receivedManager);
    manager->conn = EAT_CONTAINER_OF(r, EAT_Connection, packetReceiver);
    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_PacketReceivedManagerSetAckConfig(
    EAT_PacketReceivedManager *manager, uint64_t ackFrequency, uint64_t delayedAckTimeoutUs)
{
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        EAT_AckTracker *tracker = &manager->ackTrackers[i];
        tracker->ackFrequency = ackFrequency;
        tracker->delayedAckTimeoutUs = delayedAckTimeoutUs;
    }
}

void EAT_PacketReceivedManagerFinalize(EAT_PacketReceivedManager *manager)
{
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        EAT_AckTracker *tracker = &manager->ackTrackers[i];
        tracker->leastUnAcked = UINT64_MAX;
        tracker->largestReceivedPacketWithAck = UINT64_MAX;
        AckTrackerClearAckFrame(tracker);

        EAT_RangeUninit(&tracker->packetNumbersToAck);
    }
    EAT_LOG_DTL("received packet manager was destroyed");
}

void EAT_PacketReceivedManagerOnPacketReceived(
    EAT_PacketReceivedManager *manager, const EAT_ReceivedHeaderInfo *headerInfo, uint64_t receiptTime)
{
    EAT_EncryptionLevel level = EAT_PktTypeToEncryptionLevel(headerInfo->packetType);
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);

    EAT_AckTracker *tracker = &manager->ackTrackers[space];
    tracker->largestAckedReceiveTime = receiptTime;
    tracker->ackFrame.largestAcked = headerInfo->packetNumber;
    tracker->unackedPacketsCnt++;
    EAT_LOG_DTL("OnPacketReceived : space %d, pkn %lu, unAckedPacketsCnt %lu", (int)space, headerInfo->packetNumber,
        tracker->unackedPacketsCnt);

    if (manager->lastPacketIsAckEliciting) {
        EAT_LOG_DTL("mark ack-eliciting packet %lu received", headerInfo->packetNumber);
        EAT_RangeAddValue(&tracker->packetNumbersToAck, headerInfo->packetNumber);

        tracker->numReTransmittablePacketsReceivedSinceLastAckSent++;
        tracker->lastReceivedPktIsAckEliciting = true;
    }

    switch (headerInfo->ecn) {
        case ECN_ECT_1:
            tracker->isReceivedEcn = true;
            tracker->receivedEcn.ect1Bytes += headerInfo->bufferLen;
            break;
        case ECN_ECT_0:
            tracker->isReceivedEcn = true;
            tracker->receivedEcn.ect0Bytes += headerInfo->bufferLen;
            break;
        case ECN_CE:
            tracker->isReceivedEcn = true;
            tracker->receivedEcn.ceBytes += headerInfo->bufferLen;
            break;
        case ECN_NON_ECT:
            break;
        default:
            break;
    }
    if (tracker->isReceivedEcn) {
        EAT_LOG_DTL("space %d receive ecn:%d ect0Bytes:%lu ect1Bytes:%lu ceBytes:%lu", (int)space,
            (uint8_t)headerInfo->ecn, tracker->receivedEcn.ect0Bytes, tracker->receivedEcn.ect1Bytes,
            tracker->receivedEcn.ceBytes);
    }
}

static uint64_t EAT_GetSubRangeSizeByOffset(EAT_SubRange *sub, uint64_t leastUnAckedPktNum)
{
    if (sub->end < sub->start || sub->end < leastUnAckedPktNum) {
        return 0;
    }
    return (sub->end - EAT_MAX(leastUnAckedPktNum, sub->start)) + 1;
}

static bool EAT_AppendAckFrameAdditionalRanges(EAT_AckTracker *tracker, EAT_AckFrame *frame, EAT_Range *ackRanges,
    bool updateRangeWithPeerKnowsLargestAck, uint64_t leastUnAckedPktNum)
{
    frame->ranges = (EAT_AckRange *)malloc(frame->ackRangeCount * sizeof(EAT_AckRange));
    if (frame->ranges == NULL) {
        return false;
    }

    uint32_t subIdx = EAT_RangeSize(ackRanges) - 1;
    uint32_t i = 0;
    for (; subIdx > 0; subIdx--) {
        uint64_t largest = ackRanges->subRanges[subIdx].end - 1;
        uint64_t count = EAT_SubRangeSize(&ackRanges->subRanges[subIdx]);
        if (largest <= count) {
            free(frame->ranges);
            frame->ranges = NULL;
            return false;
        }
        largest -= count;

        EAT_SubRange *next = &ackRanges->subRanges[subIdx - 1];
        if ((next->end - 1) < next->start || largest < next->end) {
            free(frame->ranges);
            frame->ranges = NULL;
            return false;
        }

        frame->ranges[i].gap = largest - next->end;
        frame->ranges[i].length = (next->end - 1) - next->start;

        if (updateRangeWithPeerKnowsLargestAck) {
            tracker->unackedPacketsCnt -= EAT_GetSubRangeSizeByOffset(next, leastUnAckedPktNum);
        } else {
            tracker->unackedPacketsCnt -= EAT_SubRangeSize(next);
        }
        EAT_LOG_DTL("append additional range %d: gap %lu, length %lu, range size %lu", i, frame->ranges[i].gap,
            frame->ranges[i].length, EAT_SubRangeSize(next));
        i++;
    }

    return true;
}

EAT_AckFrame *EAT_PacketReceivedManagerGetAckFrame(
    EAT_PacketReceivedManager *manager, EAT_PacketNumberSpace space, uint64_t now)
{
    EAT_AckTracker *tracker = &manager->ackTrackers[space];
    EAT_Range *ackRanges = &tracker->packetNumbersToAck;

    if (EAT_RangeSize(ackRanges) == 0) {
        return NULL;
    }

    AckTrackerClearAckFrame(tracker);
    EAT_AckFrame *frame = &tracker->ackFrame;

    uint32_t idx = EAT_RangeSize(ackRanges) - 1;
    EAT_SubRange *lastSub = &ackRanges->subRanges[idx];

    uint64_t leastUnAckedPktNum = manager->conn->packetSender.sentManager.leastUnAckedPackets[space];

    frame->largestAcked = (lastSub->end - 1);
    uint64_t ackDelay = now > tracker->largestAckedReceiveTime ? now - tracker->largestAckedReceiveTime : 0U;
    if (manager->conn->protocol == EAT_PROTOCOL_QUIC) {
        ackDelay = ackDelay / (1ULL << manager->conn->base.config.transportParametersLocal.ackDelayExponent);
    }
    frame->ackDelay = ackDelay;
    frame->firstAckRange = (lastSub->end - 1) - lastSub->start;
    frame->ackRangeCount = idx;

    bool updateRangeWithPeerKnowsLargestAck = manager->conn->base.config.updateRangeWithPeerKnowsLargestAck;
    if (updateRangeWithPeerKnowsLargestAck) {
        tracker->unackedPacketsCnt -= EAT_GetSubRangeSizeByOffset(lastSub, leastUnAckedPktNum);
    } else {
        tracker->unackedPacketsCnt -= EAT_SubRangeSize(lastSub);
    }

    if (tracker->isReceivedEcn) {
        frame->frame.frameType = EAT_FRAME_ACK_WITH_ECN;
        frame->ackECN = tracker->receivedEcn;
    }

    EAT_LOG_DTL(
        "get ack frame for space %d: largestAcked %lu, firstAckRange %lu, ackDelay %ld, additionalRangeCount %lu, "
        "unackedPacketsCnt %lu",
        (int)space, frame->largestAcked, frame->firstAckRange, frame->ackDelay, frame->ackRangeCount,
        tracker->unackedPacketsCnt);
    if (frame->ackRangeCount == 0) {
        return &tracker->ackFrame;
    }

    // add additional ranges
    if (!EAT_AppendAckFrameAdditionalRanges(
            tracker, frame, ackRanges, updateRangeWithPeerKnowsLargestAck, leastUnAckedPktNum)) {
        return NULL;
    }
    return &tracker->ackFrame;
}

void EAT_PacketReceivedManagerOnAckSent(
    EAT_PacketReceivedManager *manager, EAT_PacketNumberSpace space, const EAT_AckFrame *ackFrame, uint64_t now)
{
    EAT_AckTracker *tracker = &manager->ackTrackers[space];

    uint64_t leastUnAcked;
    if (manager->conn->base.config.updateRangeWithPeerKnowsLargestAck) {
        leastUnAcked =
            EAT_PacketSentManagerGetLargestPktPeerKnowsIsAcked(&manager->conn->packetSender.sentManager, space) + 1;
    } else {
        leastUnAcked = ackFrame->largestAcked + 1;
    }

    if (tracker->leastUnAcked != leastUnAcked) {
        EAT_LOG_DTL("setting leastUnacked to %lu for space %d", leastUnAcked, (int)space);
        tracker->leastUnAcked = leastUnAcked;
        EAT_RangeSetMin(&tracker->packetNumbersToAck, leastUnAcked);
    }
    tracker->numReTransmittablePacketsReceivedSinceLastAckSent = 0;
    tracker->ackTimeout = now;
}

static bool EAT_CanApplicationSpaceSendAck(EAT_PacketReceivedManager *manager, uint64_t now)
{
    EAT_AckTracker *tracker = &manager->ackTrackers[EAT_PKT_NUM_SPC_APP_DATA];
    bool noNeedToSendAck = EAT_RangeSize(&tracker->packetNumbersToAck) == 0;
    if (manager->conn->base.config.updateRangeWithPeerKnowsLargestAck) {
        noNeedToSendAck = noNeedToSendAck || !tracker->lastReceivedPktIsAckEliciting;
    }
    if (noNeedToSendAck) {
        return false;
    }

    // flush ack when connection close
    if (manager->conn->state.isClosedByLocal || manager->conn->state.isClosedByPeer) {
        return true;
    }

    uint64_t deltaUs = now > tracker->ackTimeout ? now - tracker->ackTimeout : 0;
    return tracker->numReTransmittablePacketsReceivedSinceLastAckSent >= tracker->ackFrequency ||
           deltaUs >= EAT_ConnGetMaxAckDelay(manager->conn);
}

EAT_PacketNumberSpace EAT_PacketReceivedManagerGetNeedAckSpace(EAT_PacketReceivedManager *manager, uint64_t now)
{
    if (EAT_CanApplicationSpaceSendAck(manager, now)) {
        return EAT_PKT_NUM_SPC_APP_DATA;
    }

    bool updateRangeWithPeerKnowsLargestAck = manager->conn->base.config.updateRangeWithPeerKnowsLargestAck;
    EAT_AckTracker *initialTracker = &manager->ackTrackers[EAT_PKT_NUM_SPC_INITIAL];
    bool needToSendIniSpcAck = EAT_RangeSize(&initialTracker->packetNumbersToAck) != 0;
    if (updateRangeWithPeerKnowsLargestAck) {
        needToSendIniSpcAck = needToSendIniSpcAck && initialTracker->lastReceivedPktIsAckEliciting;
    }
    if (needToSendIniSpcAck) {
        return EAT_PKT_NUM_SPC_INITIAL;
    }

    EAT_AckTracker *handshakeTracker = &manager->ackTrackers[EAT_PKT_NUM_SPC_HANDSHAKE];
    bool needToSendHandShakeAck = EAT_RangeSize(&handshakeTracker->packetNumbersToAck) != 0;
    if (updateRangeWithPeerKnowsLargestAck) {
        needToSendHandShakeAck = needToSendHandShakeAck && handshakeTracker->lastReceivedPktIsAckEliciting;
    }
    if (needToSendHandShakeAck) {
        return EAT_PKT_NUM_SPC_HANDSHAKE;
    }

    return EAT_PKT_NUM_SPC_NUMS;
}
