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

#include "cubic_sender.h"
#include "log.h"
#include "packet_sent_manager.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CC

static void EAT_CubicSenderInitialize(EAT_CubicSender *cubic, const EAT_Rtt *rttStats, uint16_t mtu);
static void EAT_CubicSenderUpdate(EAT_CubicSender *cubic, uint64_t bytesAcked, uint64_t now);
static void EAT_CubicSenderOnPacketsAcked(EAT_CubicSender *cubic, uint64_t bytesAcked, uint64_t now);
static void EAT_CubicOnCongestionEvent(EAT_CubicSender *cubic, uint64_t now, bool ecn);

static const double EAT_CUBE_FACTOR =
    ((double)(EAT_CUBIC_TEN_TIMES_BETA_SCALE - EAT_CUBIC_TEN_TIMES_BETA) / EAT_CUBIC_TEN_TIMES_C);

static inline bool EAT_CubicSenderIsInRecovery(const EAT_CubicSender *cubic, uint64_t sentTime)
{
    return sentTime <= cubic->timeOfRecoveryStart;
}

static inline void EAT_CubicSenderDebugLog(const EAT_CubicSender *cubic)
{
    if (cubic == NULL) {
        return;
    }
    EAT_LOG_DTL("CUBIC: slowStartThreshold:%lu K:%lu, windowLastMax:%lu windowMax:%lu originWindow:%lu, ccWindow:%lu "
                "congestionNum:%lu",
        cubic->slowStartThreshold, cubic->kCubic, cubic->windowLastMax, cubic->windowMax, cubic->originWindow,
        cubic->ccWindow, cubic->congestionEventNum);
}

void EAT_CubicSenderInitialize(EAT_CubicSender *cubic, const EAT_Rtt *rttStats, uint16_t mtu)
{
    cubic->rttStats = rttStats;
    cubic->segment = EAT_MAX(EAT_MAX_SEGMENT_SIZE, mtu);
    cubic->initialCongestionWindow = EAT_CUBIC_INITIAL_WINDOW_PACKETS * cubic->segment;
    cubic->timeOfEpochStart = 0U;
    cubic->timeOfRecoveryStart = 0U;

    cubic->slowStartThreshold = EAT_CUBIC_MAX_WINDOW_PACKETS * cubic->segment;
    cubic->ccWindow = cubic->initialCongestionWindow;
    cubic->windowMax = cubic->initialCongestionWindow;
    cubic->windowLastMax = cubic->initialCongestionWindow;
    cubic->originWindow = 0U;
    cubic->maxInFlightBytes = cubic->initialCongestionWindow;

    cubic->kCubic = 0U;

    cubic->lastAckedPacketSentTime = 0U;
    cubic->congestionEventNum = 0U;
    cubic->ecnCongestionEventNum = 0U;
    EAT_CubicSenderDebugLog(cubic);
}

void EAT_CubicSenderUpdate(EAT_CubicSender *cubic, uint64_t bytesAcked, uint64_t now)
{
    if (cubic == NULL || bytesAcked == 0U) {
        return;
    }

    if (cubic->timeOfEpochStart == 0U) {
        cubic->timeOfEpochStart = now;

        if (cubic->ccWindow >= cubic->windowMax) {
            cubic->kCubic = 0;
            cubic->originWindow = cubic->ccWindow;
        } else {
            double w = (double)(cubic->windowMax / cubic->segment);
            cubic->kCubic = EAT_CubeRoot(((uint32_t)(EAT_CUBE_FACTOR * w)) << EAT_CUBIC_CUBE_LEFT_SHIFTING);
            cubic->kCubic = EAT_STOUS(cubic->kCubic);
            cubic->kCubic >>= EAT_CUBIC_LEFT_SHIFTING;
            cubic->originWindow = cubic->windowMax;
        }
    }

    // calculate |t - K| us
    uint64_t t = now + cubic->rttStats->minRtt - cubic->timeOfEpochStart;
    uint64_t offset = t < cubic->kCubic ? cubic->kCubic - t : t - cubic->kCubic;
    // convert us -> ms
    offset = EAT_USTOMS(offset);
    if (offset > EAT_CUBIC_MAX_GAP_TIME_MS) {
        offset = EAT_CUBIC_MAX_GAP_TIME_MS;
    }

    // (offset >> 10 ) * (offset >> 10 ) * (offset >> 10 ) * (4/10) * MSS
    uint64_t delta = (((offset * offset) >> EAT_CUBIC_TEN_TIMES_BETA_SCALE) * offset *
                         (uint64_t)(cubic->segment * EAT_CUBIC_TEN_TIMES_C / EAT_CUBIC_TEN_TIMES_BETA_SCALE)) >>
                     (EAT_CUBIC_TEN_TIMES_BETA_SCALE + EAT_CUBIC_TEN_TIMES_BETA_SCALE);
    uint64_t cubicWindow = t < cubic->kCubic ? cubic->originWindow - delta : cubic->originWindow + delta;

    // the maximum growth rate of CUBIC is 1.5x per RTT
    uint64_t targetWindow = EAT_MIN(cubicWindow, cubic->ccWindow + (bytesAcked >> 1));
    targetWindow = EAT_MAX(targetWindow, cubic->ccWindow);
    cubic->ccWindow += ((targetWindow - cubic->ccWindow) * cubic->segment) / cubic->ccWindow;

    if (cubic->ccWindow > (cubic->maxInFlightBytes << 1)) {
        cubic->ccWindow = cubic->maxInFlightBytes << 1;
    }
}

void EAT_CubicSenderOnPacketsAcked(EAT_CubicSender *cubic, uint64_t bytesAcked, uint64_t now)
{
    if (cubic == NULL || bytesAcked == 0U) {
        return;
    }

    // slow start
    uint64_t bytes = bytesAcked;
    if (cubic->ccWindow < cubic->slowStartThreshold) {
        cubic->ccWindow += bytesAcked;
        bytes = 0U;
        if (cubic->ccWindow > cubic->slowStartThreshold) {
            bytes = cubic->ccWindow - cubic->slowStartThreshold;
            cubic->ccWindow = cubic->slowStartThreshold;
        }
    }

    // congestion avoidance
    if (bytes > 0U) {
        EAT_CubicSenderUpdate(cubic, bytes, now);
    }
}

void EAT_CubicOnCongestionEvent(EAT_CubicSender *cubic, uint64_t now, bool ecn)
{
    if (cubic == NULL) {
        return;
    }

    cubic->timeOfEpochStart = 0U;
    cubic->timeOfRecoveryStart = now;
    cubic->windowMax = cubic->ccWindow;

    // fast convergence
    if (EAT_CUBIC_FAST_CONVERGENCE && cubic->windowMax > cubic->ccWindow) {
        cubic->windowLastMax = cubic->windowMax;
        cubic->windowMax = cubic->windowMax * (EAT_CUBIC_TEN_TIMES_BETA_SCALE + EAT_CUBIC_TEN_TIMES_BETA) /
                           (EAT_CUBIC_TEN_TIMES_BETA_SCALE + EAT_CUBIC_TEN_TIMES_BETA_SCALE);
    } else {
        cubic->windowLastMax = cubic->windowMax;
    }

    if (ecn) {
        cubic->ecnCongestionEventNum++;
        cubic->ccWindow = cubic->ccWindow * EAT_CUBIC_TEN_TIMES_ECN_BETA / EAT_CUBIC_TEN_TIMES_BETA_SCALE;
    } else {
        cubic->congestionEventNum++;
        cubic->ccWindow = cubic->ccWindow * EAT_CUBIC_TEN_TIMES_BETA / EAT_CUBIC_TEN_TIMES_BETA_SCALE;
    }

    cubic->ccWindow = EAT_MAX(cubic->ccWindow, EAT_CUBIC_MIN_WINDOW);
    cubic->slowStartThreshold = cubic->ccWindow;
    EAT_CubicSenderDebugLog(cubic);
}

static void EAT_CubicSenderOnAckEnd(void *congestionSender, const EAT_OnAckedEndInfo *info)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    if (info->sentManager == NULL || cubic == NULL) {
        return;
    }

    // packet lost
    if (!HLIST_EMPTY(&info->sentManager->lostPackets)) {
        HlistNode *node = HLIST_TAIL(&info->sentManager->lostPackets);
        EAT_LostPacket *largestLostPacket = EAT_CONTAINER_OF(node, EAT_LostPacket, node);

        // do nothing if already in a recovery period.
        if (!EAT_CubicSenderIsInRecovery(cubic, largestLostPacket->sentTime)) {
            EAT_CubicOnCongestionEvent(cubic, info->ackTime, false);
        }
    }

    // packet acked
    if (!HLIST_EMPTY(&info->sentManager->ackedPackets)) {
        cubic->maxInFlightBytes = EAT_MAX(cubic->maxInFlightBytes, info->priorInFlight);
        cubic->lastAckedPacketSentTime = EAT_MAX(cubic->lastAckedPacketSentTime, info->ackTime);
        uint64_t bytesAcked = EAT_BytesMinus(info->priorInFlight, info->afterAckedInFlight);

        EAT_AckedPacket *acked = NULL;
        HLIST_FOR_EACH(acked, EAT_AckedPacket, node, &info->sentManager->ackedPackets)
        {
            if (EAT_CubicSenderIsInRecovery(cubic, acked->sentTime)) {
                bytesAcked = EAT_BytesMinus(bytesAcked, acked->bytesAcked);
                continue;
            }
            break;
        }

        EAT_CubicSenderOnPacketsAcked(cubic, bytesAcked, info->ackTime);
    }
}

static inline bool EAT_CubicSenderInSlowStart(void *congestionSender)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    return cubic->ccWindow < cubic->slowStartThreshold;
}

static inline uint64_t EAT_CubicSenderGetPacingRate(void *congestionSender)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;

    // We pace at twice the rate of the underlying sender's bandwidth estimate
    // during slow start and 1.25x during congestion avoidance to ensure pacing
    // doesn't prevent us from filling the window.
    uint64_t bandwidth = EAT_BandwidthFromBytesAndTimeDelta(
        cubic->ccWindow, cubic->rttStats->smoothedRtt == 0U ? EAT_INITIAL_RTT_US : cubic->rttStats->smoothedRtt);
    if (EAT_CubicSenderInSlowStart(congestionSender)) {
        // bandwidth = bandwidth * 2
        bandwidth <<= 1;
    } else if (cubic->timeOfEpochStart != 0U) {
        // bandwidth = bandwidth * 1.25
        bandwidth = bandwidth + (bandwidth >> 2);
    }
    return bandwidth;
}

static inline uint64_t EAT_CubicSenderGetBandwidthEstimate(void *congestionSender)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    return EAT_BandwidthFromBytesAndTimeDelta(
        cubic->ccWindow, cubic->rttStats->smoothedRtt == 0U ? EAT_INITIAL_RTT_US : cubic->rttStats->smoothedRtt);
}

static inline uint64_t EAT_CubicSenderGetCongestionWindow(void *congestionSender)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    return cubic->ccWindow;
}

static inline bool EAT_CubicSenderCanSend(void *congestionSender, uint64_t bytesInFlight)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    return bytesInFlight < cubic->ccWindow;
}

static void EAT_CubicSenderOnEcn(void *congestionSender, void *ecnEvent)
{
    EAT_CubicSender *cubic = (EAT_CubicSender *)congestionSender;
    EAT_EcnEvent *event = (EAT_EcnEvent *)ecnEvent;
    if (cubic == NULL || event == NULL || event->ceBytes == 0U) {
        return;
    }

    if (!EAT_CubicSenderIsInRecovery(cubic, event->largestAckedPacketSentTime)) {
        EAT_CubicOnCongestionEvent(cubic, event->now, true);
    }
}

static void EAT_CubicSenderDestroy(void *congestionSender)
{
    free(congestionSender);
}

static const EAT_CongestionSenderAction EAT_CUBIC_SENDER_ACTIONS = {.onPacketSent = NULL,
    .onAcked = NULL,
    .onAckedEnd = EAT_CubicSenderOnAckEnd,
    .onEcn = EAT_CubicSenderOnEcn,
    .getPacingRate = EAT_CubicSenderGetPacingRate,
    .getBandwidthEstimate = EAT_CubicSenderGetBandwidthEstimate,
    .getCurrentBandwidthEstimate = EAT_CubicSenderGetBandwidthEstimate,
    .inSlowStart = EAT_CubicSenderInSlowStart,
    .isInRecovery = NULL,
    .getCongestionWindow = EAT_CubicSenderGetCongestionWindow,
    .canSend = EAT_CubicSenderCanSend,
    .onApplicationLimited = NULL,
    .destroyCongestionSender = EAT_CubicSenderDestroy};

EAT_ErrorCode EAT_CubicSenderCreate(EAT_CongestionSender *sender, const EAT_CongestionControlConfig *config)
{
    if (sender == NULL || config == NULL || config->rttStats == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    EAT_CubicSender *cubic = calloc(1, sizeof(EAT_CubicSender));
    if (cubic == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    EAT_CubicSenderInitialize(cubic, config->rttStats, config->mtu);
    sender->ccCtx = (void *)cubic;
    sender->actions = EAT_CUBIC_SENDER_ACTIONS;
    return EAT_ERROR_CODE_SUCCESS;
}

uint32_t EAT_CubeRoot(uint32_t radicand)
{
    uint32_t x = 0;
    uint32_t y = 0;
    for (int i = EAT_CUBIC_LOOP_BITS; i >= 0; i -= EAT_CUBIC_SKIP_BIT) {
        x = (x << EAT_CUBIC_SKIP_BIT) + ((radicand >> i) & EAT_CUBIC_AND_NUMBER);
        if (((y << 1) + 1) * ((y << 1) + 1) * ((y << 1) + 1) <= x) {
            y = (y << 1) + 1;
        } else {
            y <<= 1;
        }
    }
    return y;
}