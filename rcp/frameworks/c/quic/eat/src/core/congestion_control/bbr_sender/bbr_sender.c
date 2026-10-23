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

#include "bbr_sender.h"
#include "crypto.h"
#include "log.h"
#include "clock.h"
#include "congestion_common.h"
#include "hlist.h"
#include "packet_sent_manager.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CC

#define EAT_BBR_DEFAULT_RTT_STATS_INIT_RTT 100000
#define EAT_BBR_MIN_RTT_EXPIRY (10 * 1000 * 1000)
#define EAT_BBR_PROBE_RTT_TIME (200 * 1000)

// The gain used for the STARTUP, equal to 2/ln(2).
#define EAT_BBR_DEFAULT_HIGH_GAIN 2.885f
#define EAT_BBR_STARTUP_GROWTH_TARGET 1.25
#define EAT_BBR_ROUND_TRIPS_WITHOUT_GROWTH_BEFORE_EXITING_STARTUP 3
#define EAT_BBR_DEFAULT_STARTUP_FULL_LOSS_COUNT 8
#define EAT_BBR_DEFAULT_EXIT_STARTUP_LOSS_THRESHOLD 0.2
#define EAT_BBR_CWND_GAIN 2.0
#define EAT_BBR_INITIAL_BYTES_LOST_MULTIPLIER 2

#define EAT_DEFAULT_MIN_CONGESTION_WINDOW (4 * EAT_MAX_SEGMENT_SIZE)
#define EAT_INITIAL_CONGESTION_WINDOW (32 * EAT_DEFAULT_TCP_MSS)
#define EAT_WINDOWED_FILTER_DEFAULT_LENGTH 10

// Unit: bps
static const uint64_t BYTES_PER_MICROSEC_TO_BITS_PER_SEC = 8 * 1000 * 1000;

// The cycle of gains used during the PROBE_BW stage.
static const float PACING_GAIN[] = {1.25, 0.75, 1, 1, 1, 1, 1, 1};

// The length of the gain cycle.
static const size_t GAIN_CYCLE_LENGTH = sizeof(PACING_GAIN) / sizeof(PACING_GAIN[0]);

#ifdef EAT_ENABLE_DETAIL_LOG
static const char *EAT_BbrModeString(EAT_BbrMode mode)
{
    switch (mode) {
        case BBR_MODE_STARTUP:
            return "STARTUP";
        case BBR_MODE_DRAIN:
            return "DRAIN";
        case BBR_MODE_PROBE_BW:
            return "PROBE_BANDWIDTH";
        case BBR_MODE_PROBE_RTT:
            return "PROBE_RTT";
        default:
            return "";
    }
}
#endif

static inline uint64_t EAT_BbrSenderGetMinRtt(const EAT_BbrSender *bbr)
{
    if (bbr->minRtt > 0) {
        return bbr->minRtt;
    }

    if (bbr->rttStats == NULL || bbr->rttStats->minRtt == 0) {
        return EAT_BBR_DEFAULT_RTT_STATS_INIT_RTT;
    }

    return bbr->rttStats->minRtt;
}

static inline uint64_t EAT_BbrSenderGetTargetCwnd(const EAT_BbrSender *bbr, float gain)
{
    // 1. The estimate rate transfer to Mbps first
    // 2. min_rtt(unit is second) * estimate_rate(unit is Bytes per second) to get BDP.
    uint64_t bdp = (EAT_BbrSenderGetMinRtt(bbr) *
                       (EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter) >> EAT_BITS_PER_BYTE_SHIFT)) /
                   EAT_NUMBER_MICROS_PER_SECOND;
    uint64_t cwnd = (uint64_t)(gain * bdp);

    // BDP estimate will be zero if no bandwidth samples are available yet.
    if (cwnd == 0) {
        cwnd = (uint64_t)(gain * bbr->initCwnd);
    }

    return cwnd > bbr->initCwnd ? cwnd : bbr->initCwnd;
}

static inline void EAT_BbrDebugOnRoundStart(const EAT_BbrSender *bbr, const EAT_OnAckedEndInfo *info)
{
    EAT_LOG_DTL("BBR round start: mode %s, bandwidth %lu, mintRTT %lu, pacingGain %f, congestWindowGain %f, "
                "pacingRate %lu, priorInFlight %lu, targetCongestWindow %lu, latestRtt %u, smoothedRtt %u ",
        EAT_BbrModeString(bbr->mode), EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter), bbr->minRtt, bbr->pacingGain,
        bbr->cwndGain, bbr->pacingRate, info->priorInFlight, EAT_BbrSenderGetTargetCwnd(bbr, bbr->pacingGain),
        bbr->rttStats->minRtt, bbr->rttStats->smoothedRtt);
}

static inline uint64_t EAT_BbrSenderGetProbeRttCwnd(const EAT_BbrSender *bbr)
{
    return bbr->minCwnd;
}

static inline void EAT_BbrSenderOnPacketSent(
    void *congestionSender, EAT_OnPacketSentInfo *info, const uint64_t bytesInFlight)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    bbr->lastSentPacket = info->packetNumber;
    EAT_BandwidthSamplerOnPacketSent(bbr->sampler, info, bytesInFlight);
}

static inline void EAT_BbrSenderOnAcked(
    void *congestionSender, EAT_OnPacketSentInfo *info, const uint64_t ackTime, uint32_t lostPacketSize)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    EAT_BandwidthSamplerOnAcked(bbr->sampler, info, ackTime, lostPacketSize);
    bbr->totalBytesAckedCurrent += info->packetLen;
}

static inline bool EAT_BbrIsRoundStart(const EAT_BbrSender *bbr, const EAT_OnAckedEndInfo *info)
{
    return bbr->currentRoundTripEnd == UINT64_MAX ||
           info->sentManager->largestAckedPackets[info->space] > bbr->currentRoundTripEnd;
}

static void EAT_BbrSenderUpdateRecoveryState(
    EAT_BbrSender *bbr, uint64_t lastAckedPacket, bool hasLosses, bool isRoundStart)
{
    if (!bbr->isAtFullBandwidth) {
        return;
    }

    // Exit recovery when there are no losses for a round.
    if (hasLosses) {
        bbr->endRecoveryAt = bbr->lastSentPacket;
    }

    switch (bbr->recoveryState) {
        case BBR_RS_NOT_IN_RECOVERY:
            // Enter conservation on the first loss.
            if (hasLosses) {
                bbr->recoveryState = BBR_RS_CONSERVATION;
                // This will cause the |recoveryWindow| to be set to the
                // correct value in EAT_BbrSenderCalculateRecoveryWindow().
                bbr->recoveryWindow = 0;
                // Since the conservation phase is meant to be lasting for a whole
                // round, extend the current round as if it were started right now.
                bbr->currentRoundTripEnd = bbr->lastSentPacket;
            }
            break;
        case BBR_RS_CONSERVATION:
            if (isRoundStart) {
                bbr->recoveryState = BBR_RS_GROWTH;
            }
            /* Fall-through */
        case BBR_RS_GROWTH:
            // Exit recovery if appropriate.
            if (!hasLosses && lastAckedPacket > bbr->endRecoveryAt) {
                bbr->recoveryState = BBR_RS_NOT_IN_RECOVERY;
            }
            break;
    }
}

static inline void EAT_BbrSenderOnLostEvent(EAT_BbrSender *bbrSender, EAT_PacketSentManager *sentManager)
{
    EAT_LostPacket *lost = NULL;
    HLIST_FOR_EACH(lost, EAT_LostPacket, node, &sentManager->lostPackets)
    {
        bbrSender->totalBytesLostCurrent += lost->bytesLost;
    }
}

static inline bool EAT_BbrSenderMaybeUpdateMinRtt(EAT_BbrSender *bbrSender, uint64_t ackTime, uint64_t rtt)
{
    bool minRttExpired = (bbrSender->minRtt != 0) && (ackTime > (bbrSender->minRttTimestamp + EAT_BBR_MIN_RTT_EXPIRY));

    if (minRttExpired || rtt < bbrSender->minRtt || bbrSender->minRtt == 0) {
        bbrSender->minRtt = rtt;
        bbrSender->minRttTimestamp = ackTime;
    }

    return minRttExpired;
}

static uint64_t EAT_BbrSenderUpdateAckAggregationBytes(
    EAT_BbrSender *bbrSender, uint64_t newlyAckedBytes, uint64_t ackTime)
{
    uint64_t expectedBytesAcked =
        EAT_WindowedFilterGetMax(&bbrSender->maxBandwidthFilter) * (ackTime - bbrSender->bbrAggregationEpochStartTime);
    if (bbrSender->bbrAggregationEpochBytes <= expectedBytesAcked) {
        // Reset to start measuring a new aggregation epoch.
        bbrSender->bbrAggregationEpochBytes = newlyAckedBytes;
        bbrSender->bbrAggregationEpochStartTime = ackTime;
        return 0;
    }

    // Compute how many extra bytes were delivered vs max bandwidth.
    // Include the bytes most recently acknowledged to account for stretch acks.
    bbrSender->bbrAggregationEpochBytes += newlyAckedBytes;
    uint64_t diff = bbrSender->bbrAggregationEpochBytes - expectedBytesAcked;
    EAT_WindowedFilterUpdateMax(&bbrSender->bbrMaxAckHeight, diff, bbrSender->bbrRoundCount);
    return diff;
}

static void EAT_BbrSenderUpdateGainCyclePhase(
    EAT_BbrSender *bbr, uint64_t bytesInFlight, uint64_t priorInFlight, uint64_t ackTime, bool hasLoss)
{
    const uint64_t now = ackTime;
    // In most cases, the cycle is advanced after an RTT passes.
    bool shouldAdvanceGainCycling = now - bbr->lastCycleStartTime > EAT_BbrSenderGetMinRtt(bbr);

    // If the pacing gain is above 1.0, the connection is trying to probe the
    // bandwidth by increasing the number of bytes in flight to at least
    // pacingGain * BDP.  Make sure that it actually reaches the target, as
    // long as there are no losses suggesting that the buffers are not able to
    // hold that much.
    if (bbr->pacingGain > 1.0 && !hasLoss && priorInFlight < EAT_BbrSenderGetTargetCwnd(bbr, bbr->pacingGain)) {
        shouldAdvanceGainCycling = false;
    }

    /* Several optimizations are possible here: "else if" instead of "if", as
     * well as not calling EAT_BbrSenderGetTargetCwnd() if `shouldAdvanceGainCycling'
     * is already set to the target value.
     */

    // If pacing gain is below 1.0, the connection is trying to drain the extra
    // queue which could have been incurred by probing prior to it.  If the
    // number of bytes in flight falls down to the estimated BDP value earlier,
    // conclude that the queue has been successfully drained and exit this cycle
    // early.
    if (bbr->pacingGain < 1.0 && bytesInFlight <= EAT_BbrSenderGetTargetCwnd(bbr, 1)) {
        shouldAdvanceGainCycling = true;
    }

    if (shouldAdvanceGainCycling) {
        bbr->cycleCurrentOffset = (bbr->cycleCurrentOffset + 1U) % (uint8_t)GAIN_CYCLE_LENGTH;
        bbr->lastCycleStartTime = now;
        // Stay in low gain mode until the target BDP is hit.  Low gain mode
        // will be exited immediately when the target BDP is achieved.
        if ((bbr->drainToTarget) && bbr->pacingGain < 1 && PACING_GAIN[bbr->cycleCurrentOffset] == 1 &&
            bytesInFlight > EAT_BbrSenderGetTargetCwnd(bbr, 1)) {
            return;
        }
        bbr->pacingGain = PACING_GAIN[bbr->cycleCurrentOffset];
    }
}

static bool EAT_BbrSenderShouldExitStartupDueToLoss(EAT_BbrSender *bbr, uint64_t lastSendBytesInFlight)
{
    EAT_LOG_DTL("bbr->numLossEventsInRound %lu, bbr->bytesLostInRound %lu, lastSendBytesInFlight %lu",
        bbr->numLossEventsInRound, bbr->bytesLostInRound, lastSendBytesInFlight);
    if (bbr->numLossEventsInRound < EAT_BBR_DEFAULT_STARTUP_FULL_LOSS_COUNT) {
        return false;
    }

    if (lastSendBytesInFlight > 0 && bbr->bytesLostInRound > 0) {
        if (bbr->bytesLostInRound > lastSendBytesInFlight * EAT_BBR_DEFAULT_EXIT_STARTUP_LOSS_THRESHOLD) {
            EAT_LOG_DTL("ExitStartupDueToLoss is true");
            return true;
        }
    }

    return false;
}

static void EAT_BbrSenderCheckIfFullBwReached(EAT_BbrSender *bbr, uint64_t lastSendBytesInFlight)
{
    if (bbr->lastSampleIsAppLimited) {
        return;
    }

    uint64_t target = (uint64_t)(bbr->bandwidthAtLastRound * EAT_BBR_STARTUP_GROWTH_TARGET);
    if (EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter) >= target) {
        bbr->bandwidthAtLastRound = EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter);
        bbr->roundWoBwGain = 0;
        if (bbr->expireAckAggregationInStartup) {
            // Expire old excess delivery measurements now that bandwidth increased.
            EAT_WindowedFilterSample sample = {.sample = 0, .time = bbr->bbrRoundCount};
            EAT_WindowedFilterReset(&bbr->bbrMaxAckHeight, sample);
        }
        return;
    }

    bbr->roundWoBwGain++;
    EAT_LOG_DTL("bbr->roundWoBwGain %hhu", bbr->roundWoBwGain);
    if ((bbr->roundWoBwGain >= EAT_BBR_ROUND_TRIPS_WITHOUT_GROWTH_BEFORE_EXITING_STARTUP) ||
        EAT_BbrSenderShouldExitStartupDueToLoss(bbr, lastSendBytesInFlight)) {
        bbr->isAtFullBandwidth = true;
    }
}

static void EAT_BbrSenderEnterProbeBwMode(EAT_BbrSender *bbr, uint64_t now)
{
    bbr->mode = BBR_MODE_PROBE_BW;
    bbr->cwndGain = EAT_BBR_CWND_GAIN;
    EAT_LOG_DTL("BBR enters into mode %s", EAT_BbrModeString(bbr->mode));

    uint8_t randIndex = 0;
    EAT_CryptoGenerateRandomBytes(&randIndex, sizeof(randIndex));

    // Pick a random offset for the gain cycle out of {0, 2..7} range. 1 is
    // excluded because in that case increased gain and decreased gain would not
    // follow each other.
    bbr->cycleCurrentOffset = randIndex % (uint8_t)(GAIN_CYCLE_LENGTH - 1U);
    if (bbr->cycleCurrentOffset >= 1) {
        bbr->cycleCurrentOffset += 1;
    }

    bbr->lastCycleStartTime = now;
    bbr->pacingGain = PACING_GAIN[bbr->cycleCurrentOffset];
}

static inline void EAT_BbrSenderMaybeExitStartupOrDrain(EAT_BbrSender *bbr, uint64_t now, uint64_t bytesInFlight)
{
    if (bbr->mode == BBR_MODE_STARTUP && (bbr->isAtFullBandwidth)) {
        bbr->mode = BBR_MODE_DRAIN;
        bbr->pacingGain = bbr->drainGain;
        bbr->cwndGain = bbr->highCwndGain;
        EAT_LOG_DTL("BBR enters into mode %s", EAT_BbrModeString(bbr->mode));
    }

    if (bbr->mode == BBR_MODE_DRAIN && bytesInFlight <= EAT_BbrSenderGetTargetCwnd(bbr, 1)) {
        EAT_BbrSenderEnterProbeBwMode(bbr, now);
    }
}

static inline void EAT_BbrSenderEnterStartupMode(EAT_BbrSender *bbr, uint64_t now)
{
    bbr->mode = BBR_MODE_STARTUP;
    bbr->pacingGain = bbr->highGain;
    bbr->cwndGain = bbr->highCwndGain;
}

static void EAT_BbrSenderHandleProbeRttMode(EAT_BbrSender *bbr, uint64_t now, bool isRoundStart, uint64_t bytesInFlight)
{
    if (bbr->mode != BBR_MODE_PROBE_RTT) {
        return;
    }

    EAT_BandwidthSamplerOnApplicationLimited(bbr->sampler);

    if (bbr->exitProbeRttAt == 0) {
        // If the window has reached the appropriate size, schedule exiting
        // PROBE_RTT.  The CWND during PROBE_RTT is
        // kMinimumCongestionWindow, but we allow an extra packet since connection
        // checks CWND before sending a packet.
        if (bytesInFlight < EAT_BbrSenderGetProbeRttCwnd(bbr) + EAT_MAX_OUTGOING_PACKET_SIZE) {
            bbr->exitProbeRttAt = now + EAT_BBR_PROBE_RTT_TIME;
            bbr->probeRttRoundPassed = false;
        }

        return;
    }

    if (isRoundStart) {
        bbr->probeRttRoundPassed = true;
    }

    if (now >= bbr->exitProbeRttAt && bbr->probeRttRoundPassed) {
        bbr->minRttTimestamp = now;
        if (!bbr->isAtFullBandwidth) {
            EAT_BbrSenderEnterStartupMode(bbr, now);
        } else {
            EAT_BbrSenderEnterProbeBwMode(bbr, now);
        }
    }
}

static inline void EAT_BbrSenderMaybeEnterOrExitProbeRtt(
    EAT_BbrSender *bbr, uint64_t now, bool isRoundStart, bool minRttExpired, uint64_t bytesInFlight)
{
    if (minRttExpired && !bbr->exitingQuiescence && bbr->mode != BBR_MODE_PROBE_RTT) {
        bbr->mode = BBR_MODE_PROBE_RTT;
        EAT_LOG_DTL("BBR enters into mode %s", EAT_BbrModeString(bbr->mode));
        bbr->pacingGain = 1;
        // Do not decide on the time to exit PROBE_RTT until the
        // |inFlightBytes| is at the target small value.
        bbr->exitProbeRttAt = 0;
    }

    EAT_BbrSenderHandleProbeRttMode(bbr, now, isRoundStart, bytesInFlight);

    bbr->exitingQuiescence = false;
}

static void EAT_BbrSenderCalculatePacingRate(EAT_BbrSender *bbr, uint64_t bytesLost)
{
    uint64_t maxWindow = EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter);
    if (maxWindow == 0) {
        return;
    }

    uint64_t targetRate = (uint64_t)(maxWindow * bbr->pacingGain);
    if (bbr->isAtFullBandwidth) {
        bbr->pacingRate = targetRate;
        return;
    }

    // Pace at the rate of initial_window / RTT as soon as RTT measurements are
    // available.
    if (bbr->pacingRate == 0) {
        bbr->pacingRate = EAT_BandwidthFromBytesAndTimeDelta(bbr->initCwnd, EAT_BBR_DEFAULT_RTT_STATS_INIT_RTT);
        return;
    }

    if (bbr->detectOvershooting) {
        bbr->bytesLostWhileDetectingOvershooting += bytesLost;
        // Check for overshooting with network parameters adjusted when pacing rate
        // > targetRate and loss has been detected.
        if (bbr->pacingRate > targetRate && bbr->bytesLostWhileDetectingOvershooting > 0) {
            uint64_t lost =
                bbr->bytesLostWhileDetectingOvershooting * bbr->bytesLostMultiplierWhileDetectingOvershooting;
            if (bbr->hasNonAppLimitedSample || lost > bbr->initCwnd) {
                // We are fairly sure overshoot happens if 1) there is at least one
                // non app-limited bw sample or 2) half of IW gets lost. Slow pacing
                // rate.
                uint64_t initRate =
                    EAT_BandwidthFromBytesAndTimeDelta(bbr->initCwnd, EAT_BBR_DEFAULT_RTT_STATS_INIT_RTT);
                bbr->pacingRate = targetRate > initRate ? targetRate : initRate;

                bbr->bytesLostWhileDetectingOvershooting = 0;
                bbr->detectOvershooting = false;
            }
        }
    }

    // Do not decrease the pacing rate during startup.
    bbr->pacingRate = bbr->pacingRate > targetRate ? bbr->pacingRate : targetRate;
}

static void EAT_BbrSenderCalculateCwnd(
    EAT_BbrSender *bbr, uint64_t totalBytesAcked, uint64_t bytesAcked, uint64_t excessAcked)
{
    if (bbr->mode == BBR_MODE_PROBE_RTT) {
        return;
    }

    uint64_t targetWindow = EAT_BbrSenderGetTargetCwnd(bbr, bbr->cwndGain);
    if (bbr->isAtFullBandwidth) {
        // Add the max recently measured ack aggregation to CWND.
        targetWindow += EAT_WindowedFilterGetMax(&bbr->bbrMaxAckHeight);
    } else if (bbr->enableAckAggregationDuringStartup) {
        // Add the most recent excess acked.  Because CWND never decreases in
        // STARTUP, this will automatically create a very localized max filter.
        targetWindow += excessAcked;
    }

    // Instead of immediately setting the target CWND as the new one, BBR grows
    // the CWND towards |targetWindow| by only increasing it |bytesAcked| at a
    // time.
    if (bbr->isAtFullBandwidth) {
        bbr->cwnd = EAT_MIN(targetWindow, bbr->cwnd + bytesAcked);
    } else if ((bbr->cwnd < targetWindow || totalBytesAcked < bbr->initCwnd)) {
        // If the connection is not yet out of startup phase, do not decrease
        // the window.
        bbr->cwnd += bytesAcked;
    }

    // Enforce the limits on the congestion window.
    if (bbr->cwnd < bbr->minCwnd) {
        bbr->cwnd = bbr->minCwnd;
    } else if (bbr->cwnd > bbr->maxCwnd) {
        bbr->cwnd = bbr->maxCwnd;
    }
}

static void EAT_BbrSenderCalculateRecoveryWindow(
    EAT_BbrSender *bbr, uint64_t bytesAcked, uint64_t bytesLost, uint64_t bytesInFlight)
{
    if (bbr->recoveryState == BBR_RS_NOT_IN_RECOVERY) {
        return;
    }

    // Set up the initial recovery window.
    if (bbr->recoveryWindow == 0) {
        bbr->recoveryWindow = bytesInFlight + bytesAcked;
        bbr->recoveryWindow = EAT_MAX(bbr->minCwnd, bbr->recoveryWindow);
        return;
    }

    // Remove losses from the recovery window, while accounting for a potential
    // integer underflow.
    if (bbr->recoveryWindow >= bytesLost) {
        bbr->recoveryWindow -= bytesLost;
    } else {
        bbr->recoveryWindow = EAT_MAX_SEGMENT_SIZE;
    }

    // In CONSERVATION mode, just subtracting losses is sufficient.  In GROWTH,
    // release additional |bytesAcked| to achieve a slow-start-like behavior.
    if (bbr->recoveryState == BBR_RS_GROWTH) {
        bbr->recoveryWindow += bytesAcked;
    }

    // Sanity checks.  Ensure that we always allow to send at least an MSS or
    // |bytesAcked| in response, whichever is larger.
    bbr->recoveryWindow = EAT_MAX(bbr->recoveryWindow, (bytesInFlight + bytesAcked));
    bbr->recoveryWindow = EAT_MAX(bbr->recoveryWindow, bbr->minCwnd);
}

static void EAT_BbrSenderOnAckedEnd(void *congestionSender, const EAT_OnAckedEndInfo *info)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    bool hasLoss = !HLIST_EMPTY(&info->sentManager->lostPackets);
    bool isRoundStart = false;
    bool minRttExpired = false;

    if (!HLIST_EMPTY(&info->sentManager->ackedPackets)) {
        isRoundStart = EAT_BbrIsRoundStart(bbr, info);
        if (isRoundStart) {
            ++bbr->bbrRoundCount;
            bbr->currentRoundTripEnd = bbr->lastSentPacket;
        }

        EAT_BbrSenderUpdateRecoveryState(
            bbr, info->sentManager->largestAckedPackets[info->space], hasLoss, isRoundStart);
    }

    // Update sample info by acked packets.
    EAT_BandwidthSample sample;
    EAT_BbrSenderOnLostEvent(bbr, info->sentManager);
    EAT_BandwidthSamplerUpdateBandwidthSample(
        bbr->sampler, &sample, info->sentManager->largestAckedPackets[info->space]);

    // app limited
    bbr->lastSampleIsAppLimited = sample.isAppLimited;
    bbr->hasNonAppLimitedSample |= !bbr->lastSampleIsAppLimited;
    // Update estimate bandwidth from sample info.
    if (!sample.isAppLimited || sample.bandwidth > EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter)) {
        EAT_WindowedFilterUpdateMax(&bbr->maxBandwidthFilter, sample.bandwidth, bbr->bbrRoundCount);
    }
    // Update min_rtt
    if (sample.rtt != 0U && sample.rtt != UINT64_MAX) {
        minRttExpired = EAT_BbrSenderMaybeUpdateMinRtt(bbr, info->ackTime, sample.rtt);
    }
    // calculate excess_acked
    uint64_t excessAcked = EAT_BbrSenderUpdateAckAggregationBytes(bbr, sample.extraAcked, info->ackTime);

    uint64_t bytesLost = bbr->totalBytesLostCurrent - bbr->totalBytesLostBefore;
    bbr->currentBytesLost = bytesLost;
    bbr->totalBytesLostBefore = bbr->totalBytesLostCurrent;
    bbr->sampler->totalBytesLost = bbr->totalBytesLostCurrent;
    uint64_t bytesAcked = bbr->totalBytesAckedCurrent - bbr->totalBytesAckedBefore;
    bbr->bytesAckedInRound += bytesAcked;
    bbr->currentBytesAcked = bytesAcked;
    bbr->totalBytesAckedBefore = bbr->totalBytesAckedCurrent;
    if (hasLoss) {
        ++bbr->numLossEventsInRound;
        bbr->bytesLostInRound += bytesLost;
    }
    // gain cycle phase update in PROBE_BW.
    if (bbr->mode == BBR_MODE_PROBE_BW) {
        EAT_BbrSenderUpdateGainCyclePhase(bbr, info->bytesInFlight, info->priorInFlight, info->ackTime, hasLoss);
    }

    // Check if full bandwidth is reached.
    if (isRoundStart && !(bbr->isAtFullBandwidth)) {
        EAT_BbrSenderCheckIfFullBwReached(bbr, sample.lastSendStatebytesInFlight);
    }

    // Update BBR STARTUP and Drain phase.
    EAT_BbrSenderMaybeExitStartupOrDrain(bbr, info->ackTime, info->bytesInFlight);

    // Update BBR PROBE_RTT phase.
    EAT_BbrSenderMaybeEnterOrExitProbeRtt(bbr, info->ackTime, isRoundStart, minRttExpired, info->bytesInFlight);

    // After the model is updated, recalculate the pacing rate and congestion window.
    EAT_BbrSenderCalculatePacingRate(bbr, bytesLost);
    EAT_BbrSenderCalculateCwnd(bbr, bbr->totalBytesAckedCurrent, bytesAcked, excessAcked);
    // Update recovery window by recovery state.
    EAT_BbrSenderCalculateRecoveryWindow(bbr, bytesAcked, bytesLost, info->bytesInFlight);

    if (isRoundStart) {
        EAT_BbrDebugOnRoundStart(bbr, info);
        bbr->bytesLostInRound = 0;
        bbr->bytesAckedInRound = 0;
    }
}

static inline bool EAT_BbrSenderInSlowStart(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    return bbr->mode == BBR_MODE_STARTUP;
}

static inline bool EAT_BbrSenderIsInRecovery(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    return bbr->recoveryState != BBR_RS_NOT_IN_RECOVERY;
}

static inline uint64_t EAT_BbrSenderGetPacingRate(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;

    if (bbr->pacingRate != 0) {
        return bbr->pacingRate;
    }

    return (uint64_t)(bbr->highGain * EAT_BandwidthFromBytesAndTimeDelta(bbr->initCwnd, EAT_BbrSenderGetMinRtt(bbr)));
}

static inline uint64_t EAT_BbrSenderGetBandwidthEstimate(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    return EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter);
}

static inline uint64_t EAT_BbrSenderGetCurrentBandwidthEstimate(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    uint64_t maxBandwidth = EAT_WindowedFilterGetMax(&bbr->maxBandwidthFilter);
    if (bbr->mode == BBR_MODE_PROBE_BW && !bbr->lastSampleIsAppLimited) {
        uint32_t srtt = bbr->rttStats->smoothedRtt;
        if (srtt == 0) {
            return 0;
        }
        return EAT_MIN(bbr->cwnd * BYTES_PER_MICROSEC_TO_BITS_PER_SEC / srtt, maxBandwidth);  // Unit: bps
    }
    return maxBandwidth;
}

static inline uint64_t EAT_BbrSenderGetCongestionWindow(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;

    uint64_t cwnd = 0;
    if (bbr->mode == BBR_MODE_PROBE_RTT) {
        cwnd = EAT_BbrSenderGetProbeRttCwnd(bbr);
    } else if (EAT_BbrSenderIsInRecovery(bbr)) {
        cwnd = EAT_MIN(bbr->cwnd, bbr->recoveryWindow);
    } else {
        cwnd = bbr->cwnd;
    }

    return cwnd;
}

static inline bool EAT_BbrSenderCanSend(void *congestionSender, uint64_t bytesInFlight)
{
    return bytesInFlight < EAT_BbrSenderGetCongestionWindow(congestionSender);
}

static inline void EAT_BbrSenderOnApplicationLimited(void *congestionSender, uint64_t bytesInFlight)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;
    if (bytesInFlight >= EAT_BbrSenderGetCongestionWindow(congestionSender)) {
        return;
    }
    EAT_BandwidthSamplerOnApplicationLimited(bbr->sampler);
}

static void EAT_BbrSenderDestroy(void *congestionSender)
{
    EAT_BbrSender *bbr = (EAT_BbrSender *)congestionSender;

    EAT_BandwidthSamplerDestroy(bbr->sampler);
    free(congestionSender);
}

static const EAT_CongestionSenderAction EAT_BBR_SENDER_ACTIONS = {
    // Memory consumption of not used bbr
    .onPacketSent = EAT_BbrSenderOnPacketSent,
    .onAcked = EAT_BbrSenderOnAcked,
    .onAckedEnd = EAT_BbrSenderOnAckedEnd,
    .onEcn = NULL,
    .getPacingRate = EAT_BbrSenderGetPacingRate,
    .getBandwidthEstimate = EAT_BbrSenderGetBandwidthEstimate,
    .getCurrentBandwidthEstimate = EAT_BbrSenderGetCurrentBandwidthEstimate,
    .inSlowStart = EAT_BbrSenderInSlowStart,
    .isInRecovery = EAT_BbrSenderIsInRecovery,
    .getCongestionWindow = EAT_BbrSenderGetCongestionWindow,
    .canSend = EAT_BbrSenderCanSend,
    .onApplicationLimited = EAT_BbrSenderOnApplicationLimited,
    .destroyCongestionSender = EAT_BbrSenderDestroy};

void EAT_BbrSenderInitialize(EAT_BbrSender *bbr)
{
    bbr->mode = BBR_MODE_STARTUP;
    bbr->recoveryState = BBR_RS_NOT_IN_RECOVERY;
    bbr->roundTripCount = 0;
    bbr->lastSentPacket = 0;
    bbr->currentRoundTripEnd = UINT64_MAX;
    bbr->numLossEventsInRound = 0;
    bbr->bytesLostInRound = 0;
    bbr->bytesAckedInRound = 0;
    bbr->endRecoveryAt = 0;
    bbr->recoveryWindow = 0;
    bbr->bbrRoundCount = 0;
    bbr->minRtt = 0;
    bbr->minRttTimestamp = 0;
    bbr->lastCycleStartTime = 0;
    bbr->cycleCurrentOffset = 0;
    bbr->pacingGain = 1;
    bbr->cwndGain = 1;

    bbr->drainToTarget = false;
    bbr->expireAckAggregationInStartup = false;
    bbr->exitingQuiescence = false;
    bbr->detectOvershooting = false;
    bbr->enableAckAggregationDuringStartup = false;
    bbr->probeRttRoundPassed = false;

    bbr->isAtFullBandwidth = false;
    bbr->lastSampleIsAppLimited = false;
    bbr->hasNonAppLimitedSample = false;
    bbr->bandwidthAtLastRound = 0;
    bbr->roundWoBwGain = 0;
    bbr->totalBytesLostBefore = 0;
    bbr->currentBytesLost = 0;
    bbr->currentBytesAcked = 0;
    bbr->totalBytesAckedBefore = 0;
    bbr->totalBytesLostCurrent = 0;
    bbr->totalBytesAckedCurrent = 0;
    bbr->exitStartupDueToLoss = false;
    bbr->exitProbeRttAt = 0;
    bbr->bytesLostWhileDetectingOvershooting = 0;
    bbr->bytesLostMultiplierWhileDetectingOvershooting = EAT_BBR_INITIAL_BYTES_LOST_MULTIPLIER;

    bbr->initCwnd = EAT_INITIAL_CONGESTION_WINDOW;
    bbr->minCwnd = EAT_DEFAULT_MIN_CONGESTION_WINDOW;
    bbr->maxCwnd = UINT64_MAX;
    bbr->drainGain = 1.0f / EAT_BBR_DEFAULT_HIGH_GAIN;

    bbr->highCwndGain = EAT_BBR_DEFAULT_HIGH_GAIN;
    bbr->highGain = EAT_BBR_DEFAULT_HIGH_GAIN;

    bbr->pacingRate = 0;
    bbr->cwnd = bbr->initCwnd;
    bbr->bbrAggregationEpochStartTime = 0;
    bbr->bbrAggregationEpochBytes = 0;

    EAT_BbrSenderEnterStartupMode(bbr, EAT_CurrentTimeUs64());
    EAT_WindowedFilterInit(&bbr->maxBandwidthFilter, EAT_WINDOWED_FILTER_DEFAULT_LENGTH);
    EAT_WindowedFilterInit(&bbr->bbrMaxAckHeight, EAT_WINDOWED_FILTER_DEFAULT_LENGTH);
}

EAT_ErrorCode EAT_BbrSenderCreate(EAT_CongestionSender *sender, const EAT_CongestionControlConfig *config)
{
    if (sender == NULL || config == NULL || config->rttStats == NULL || config->cache == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    EAT_BbrSender *bbrSender = calloc(1, sizeof(EAT_BbrSender));
    if (bbrSender == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    bbrSender->sampler = EAT_BandwidthSamplerCreate(config->cache);
    if (bbrSender->sampler == NULL) {
        free(bbrSender);
        return EAT_ERROR_CODE_FAILED;
    }

    EAT_BbrSenderInitialize(bbrSender);
    bbrSender->rttStats = config->rttStats;

    sender->ccCtx = (void *)bbrSender;
    sender->actions = EAT_BBR_SENDER_ACTIONS;
    return EAT_ERROR_CODE_SUCCESS;
}
