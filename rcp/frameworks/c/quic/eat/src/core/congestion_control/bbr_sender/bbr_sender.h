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

#ifndef EAT_BBR_SENDER_H
#define EAT_BBR_SENDER_H

#include "clock.h"
#include "platform_mutex.h"
#include "bandwidth_sampler.h"
#include "windowed_filter.h"
#include "congestion_sender.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EAT_BbrMode {
    BBR_MODE_STARTUP,
    BBR_MODE_DRAIN,
    BBR_MODE_PROBE_BW,
    BBR_MODE_PROBE_RTT,
} EAT_BbrMode;

typedef enum EAT_BbrRecoveryState {
    BBR_RS_NOT_IN_RECOVERY,
    BBR_RS_CONSERVATION,
    BBR_RS_GROWTH,
} EAT_BbrRecoveryState;

typedef struct EAT_BbrSender {
    EAT_BandwidthSampler *sampler;
    const EAT_Rtt *rttStats;

    EAT_BbrMode mode;
    // The number of the round trips that have occurred during the connection.
    uint64_t roundTripCount;

    // The packet number of the most recently sent packet.
    uint64_t lastSentPacket;
    // Acknowledgement of any packet after |current_round_trip_end_| will cause
    // the round trip counter to advance.
    uint64_t currentRoundTripEnd;

    // Number of congestion events with some losses, in the current round.
    uint64_t numLossEventsInRound;

    // Number of total bytes lost in the current round.
    uint64_t bytesLostInRound;
    uint64_t bytesAckedInRound;

    // Current state of recovery.
    EAT_BbrRecoveryState recoveryState;
    // Receiving acknowledgement of a packet after |end_recovery_at_| will cause
    // BBR to exit the recovery mode.  A value above zero indicates at least one
    // loss has been detected, so it must not be set back to zero.
    uint64_t endRecoveryAt;
    // A window used to limit the number of bytes in flight during loss recovery.
    uint64_t recoveryWindow;

    uint64_t bbrRoundCount;

    uint64_t minRtt;
    uint64_t minRttTimestamp;
    uint64_t lastCycleStartTime;
    uint8_t cycleCurrentOffset;
    float pacingGain;
    float cwndGain;

    // Some extra function module switch in BBR.
    bool drainToTarget;
    bool expireAckAggregationInStartup;
    bool exitingQuiescence;
    bool detectOvershooting;
    bool enableAckAggregationDuringStartup;

    bool isAtFullBandwidth;
    bool lastSampleIsAppLimited;
    bool hasNonAppLimitedSample;
    uint64_t bandwidthAtLastRound;
    uint8_t roundWoBwGain;
    uint64_t totalBytesLostBefore;
    uint64_t totalBytesAckedBefore;
    uint64_t totalBytesLostCurrent;
    uint64_t totalBytesAckedCurrent;
    uint64_t totalBytesSentBefore;
    uint64_t currentBytesLost;
    uint64_t currentBytesAcked;
    bool exitStartupDueToLoss;

    uint64_t exitProbeRttAt;
    bool probeRttRoundPassed;
    uint64_t bytesLostWhileDetectingOvershooting;
    uint8_t bytesLostMultiplierWhileDetectingOvershooting;

    uint64_t initCwnd;
    uint64_t minCwnd;
    uint64_t maxCwnd;
    float drainGain;
    float highCwndGain;
    float highGain;

    uint64_t pacingRate;
    uint64_t cwnd;

    uint64_t bbrAggregationEpochStartTime;
    uint64_t bbrAggregationEpochBytes;
    EAT_WindowedFilter maxBandwidthFilter;
    EAT_WindowedFilter bbrMaxAckHeight;
} EAT_BbrSender;

EAT_ErrorCode EAT_BbrSenderCreate(EAT_CongestionSender *sender, const EAT_CongestionControlConfig *config);

#ifdef __cplusplus
}
#endif
#endif
