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

#ifndef EAT_LOSS_DETECTOR_H
#define EAT_LOSS_DETECTOR_H

#include <stdint.h>
#include <stdbool.h>
#include "packet.h"

#ifdef __cplusplus
extern "C" {
#endif

// Default threshold of packet reordering before a packet is declared lost.
#define EAT_DEFAULT_PACKET_REORDERING_THRESHOLD 3U

// The default fraction (1/4) of the RTT that a packet waits before being lost
// due to early retransmission of time-based loss detection.
#define EAT_DEFAULT_LOSS_DELAY_SHIFT 2U

typedef struct EAT_LossDetector {
    uint64_t lossDetectionTimeout;
    uint64_t leastInFlightPacketNumber;

    bool useTimeReorderThreshold;
    uint16_t timeReorderThreshold;

    bool usePacketReorderThreshold;
    uint16_t packetReorderThreshold;

    bool spuriousLossDetected;
    uint64_t spuriousLossPacketNumber;
    uint64_t spuriousLossSentTime;
} EAT_LossDetector;

void EAT_LossDetectorInitialize(EAT_LossDetector *detector);
void EAT_LossDetectorReset(EAT_LossDetector *detector);
void EAT_LossDetectorLossesDetect(EAT_LossDetector *detector, EAT_PacketNumberSpace space, uint64_t receiveTime);
void EAT_LossDetectorSpuriousLossesDetect(
    EAT_LossDetector *detector, EAT_PacketNumberSpace space, uint64_t largestAckedPacket, uint64_t receiveTime);

static inline uint64_t EAT_LossDetectorGetTimeout(EAT_LossDetector *detector)
{
    return detector->lossDetectionTimeout;
}

static inline bool EAT_LossDetectorUseTimeReorder(EAT_LossDetector *detector)
{
    return detector->useTimeReorderThreshold;
}

static inline void EAT_LossDetectorDisableTimeReorder(EAT_LossDetector *detector)
{
    detector->useTimeReorderThreshold = false;
}

static inline bool EAT_LossDetectorUsePacketReorder(EAT_LossDetector *detector)
{
    return detector->usePacketReorderThreshold;
}

static inline void EAT_LossDetectorDisablePacketReorder(EAT_LossDetector *detector)
{
    detector->usePacketReorderThreshold = false;
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_LOSS_DETECTOR_H
