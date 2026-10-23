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

#include "loss_detector.h"
#include "log.h"
#include "connection.h"
#include "rtt.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_LOSS_DETECTOR

void EAT_LossDetectorInitialize(EAT_LossDetector *detector)
{
    detector->lossDetectionTimeout = 0U;
    detector->leastInFlightPacketNumber = 0U;
    detector->useTimeReorderThreshold = true;
    detector->usePacketReorderThreshold = true;
    detector->timeReorderThreshold = EAT_DEFAULT_LOSS_DELAY_SHIFT;
    detector->packetReorderThreshold = EAT_DEFAULT_PACKET_REORDERING_THRESHOLD;
    detector->spuriousLossDetected = false;
    detector->spuriousLossPacketNumber = 0U;
    detector->spuriousLossSentTime = 0U;
}

void EAT_LossDetectorReset(EAT_LossDetector *detector)
{
    detector->lossDetectionTimeout = 0U;
    detector->leastInFlightPacketNumber = 0U;
}

static bool EAT_LossDetectorTimeReorder(EAT_LossDetector *detector, const EAT_SerializedPacket *unAcked,
    const EAT_Rtt *rtt, uint64_t time, uint32_t granularityTimeUs)
{
    if (detector != NULL && unAcked != NULL && rtt != NULL) {
        uint32_t maxRtt = EAT_MAX(granularityTimeUs << 1, EAT_MAX(rtt->previousSRtt, rtt->latestRtt));
        uint64_t lossDelay = maxRtt + (maxRtt >> detector->timeReorderThreshold);
        uint64_t lossTime = unAcked->sentTime + lossDelay;
        if (time >= lossTime) {
            EAT_LOG_DTL("TimeReorder : pkt %lu, sentTime %lu, lossDelay  %lu", unAcked->packetNumber, unAcked->sentTime,
                lossDelay);
            return true;
        }
        if (detector->lossDetectionTimeout == 0) {
            detector->lossDetectionTimeout = lossTime;
        } else {
            detector->lossDetectionTimeout = EAT_MIN(detector->lossDetectionTimeout, lossTime);
        }
    }
    return false;
}

static inline bool EAT_LossDetectorPacketReorder(
    const EAT_LossDetector *detector, const EAT_SerializedPacket *unAcked, uint64_t largestNewlyAcked)
{
    if (detector != NULL && unAcked != NULL &&
        largestNewlyAcked - unAcked->packetNumber >= detector->packetReorderThreshold) {
        EAT_LOG_DTL("PacketReorder : pkt %lu, largestNewlyAcked %lu , packetReorderThreshold %u", unAcked->packetNumber,
            largestNewlyAcked, detector->packetReorderThreshold);
        return true;
    }
    return false;
}

static void EAT_LossDetectorJudgeLost(
    EAT_LossDetector *detector, EAT_PacketSentManager *sentManager, EAT_PacketNumberSpace space, uint64_t receiveTime)
{
    if (detector == NULL || sentManager == NULL) {
        return;
    }

    uint64_t largestNewlyAcked = sentManager->largestAckedPackets[space];
    EAT_SerializedPacket *unAcked = NULL;
    uint64_t prevLeastInFlightPacketNumber = detector->leastInFlightPacketNumber;
    detector->leastInFlightPacketNumber = UINT64_MAX;
    PACKET_NUMBER_QUEUE_FOR_EACH(i, &sentManager->unAckedPackets[space])
    {
        PacketNumberQueueNode *node = PacketNumberQueueFind(&sentManager->unAckedPackets[space], i);
        if (node == NULL) {
            continue;
        }

        unAcked = EAT_CONTAINER_OF(node, EAT_SerializedPacket, unackedNode);
        if (unAcked->packetNumber > largestNewlyAcked) {
            break;
        }

        // prevent a packet from being considered as a loss for multiple times.
        if (unAcked->packetNumber < prevLeastInFlightPacketNumber) {
            continue;
        }

        // packet threshold loss detection and time threshold loss detection.
        if (detector->usePacketReorderThreshold &&
            EAT_LossDetectorPacketReorder(detector, unAcked, largestNewlyAcked)) {
            EAT_PacketSentManagerAddLost(sentManager, unAcked, false);
            continue;
        }

        if (detector->useTimeReorderThreshold &&
            EAT_LossDetectorTimeReorder(detector, unAcked, &sentManager->rtt, receiveTime,
                sentManager->conn->base.config.granularityTimeUs)) {
            EAT_PacketSentManagerAddLost(sentManager, unAcked, true);
            continue;
        }

        if (detector->leastInFlightPacketNumber == UINT64_MAX) {
            detector->leastInFlightPacketNumber = unAcked->packetNumber;
            break;
        }
    }

    if (detector->leastInFlightPacketNumber == UINT64_MAX) {
        detector->leastInFlightPacketNumber = largestNewlyAcked + 1;
    }
}

void EAT_LossDetectorLossesDetect(EAT_LossDetector *detector, EAT_PacketNumberSpace space, uint64_t receiveTime)
{
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return;
    }

    EAT_PacketSentManager *sentManager = EAT_CONTAINER_OF(detector, EAT_PacketSentManager, lossDetectors[space]);
    if (detector == NULL || sentManager->largestAckedPackets[space] == UINT64_MAX ||
        !HLIST_EMPTY(&sentManager->lostPackets)) {
        return;
    }

    detector->lossDetectionTimeout = 0;
    if (PacketNumberQueueIsEmpty(&sentManager->unAckedPackets[space])) {
        detector->leastInFlightPacketNumber = sentManager->largestAckedPackets[space] + 1;
        return;
    }

    // skip packet loss detection if leastUnAckedNumber is greater than largestNewlyAcked.
    uint64_t largestUnAckedNumber = PacketNumberQueueGetLargest(&sentManager->unAckedPackets[space]);
    uint64_t leastUnAckedNumber = PacketNumberQueueGetLeast(&sentManager->unAckedPackets[space]);
    if (leastUnAckedNumber == UINT64_MAX || leastUnAckedNumber > largestUnAckedNumber ||
        leastUnAckedNumber > sentManager->largestAckedPackets[space] + 1) {
        EAT_LOG_DTL("LossesDetect : invalid parameters leastUnAckedNumber [%lu] , largestUnAckedNumber [%lu] , "
                    "largestNewlyAcked [%lu] .",
            leastUnAckedNumber, largestUnAckedNumber, sentManager->largestAckedPackets[space]);
        return;
    }

    EAT_LossDetectorJudgeLost(detector, sentManager, space, receiveTime);
}

void EAT_LossDetectorSpuriousLossesDetect(
    EAT_LossDetector *detector, EAT_PacketNumberSpace space, uint64_t largestAckedPacket, uint64_t receiveTime)
{
    if (detector == NULL || !detector->spuriousLossDetected) {
        return;
    }

    EAT_PacketSentManager *sentManager = EAT_CONTAINER_OF(detector, EAT_PacketSentManager, lossDetectors[space]);

    if (detector->usePacketReorderThreshold) {
        uint16_t newWaitPacket = EAT_DEFAULT_PACKET_REORDERING_THRESHOLD;
        if (largestAckedPacket > detector->spuriousLossPacketNumber) {
            newWaitPacket = (uint16_t)(largestAckedPacket + 1U - detector->spuriousLossPacketNumber);
        }
        detector->packetReorderThreshold = EAT_MAX(detector->packetReorderThreshold, newWaitPacket);
        EAT_LOG_DTL(
            "LossesDetect: space %d, new packetReorderThreshold [%u]", (int)space, detector->packetReorderThreshold);
    }

    if (detector->useTimeReorderThreshold && receiveTime > detector->spuriousLossSentTime) {
        uint64_t newWaitTime = receiveTime - detector->spuriousLossSentTime;
        uint32_t maxRtt = EAT_MAX(sentManager->rtt.previousSRtt, sentManager->rtt.latestRtt);

        while (
            detector->timeReorderThreshold > 0 && (maxRtt + (maxRtt >> detector->timeReorderThreshold)) < newWaitTime) {
            detector->timeReorderThreshold--;
        }

        EAT_LOG_DTL(
            "LossesDetect: space %d, new timeReorderThreshold [%u]", (int)space, detector->timeReorderThreshold);
    }

    detector->spuriousLossDetected = false;
}