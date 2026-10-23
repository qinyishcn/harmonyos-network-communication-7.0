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

#include "network_quality_report.h"

#include "log.h"
#include "platform_posix.h"
#include "api.h"
#include "connection.h"
#include "congestion_sender.h"
#include "bbr_sender.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_NETWORK_QUALITY_REPORT
#define EAT_PERCENT_BASE 100UL
#define EAT_NETWORK_QUALITY_REPORT_COUNT 10UL
#define PERCENTAGE_MULTIPLIER 100

static inline bool EAT_CheckExceedThreshold(uint8_t threshold, float value, float newValue)
{
    // If the value is greater than the upper threshold and less than the lower threshold, passively report the update.
    if ((value * (float)(EAT_PERCENT_BASE - threshold) / (float)EAT_PERCENT_BASE) > newValue ||
        (value * (float)(EAT_PERCENT_BASE + threshold) / (float)EAT_PERCENT_BASE) < newValue) {
        return true;
    }
    return false;
}

static inline bool EAT_CheckPassiveReport(uint8_t threshold, EAT_NetWorkStats *stats, bool updateNow)
{
    if (updateNow || EAT_CheckExceedThreshold(
        threshold, (float)stats->lastPassiveReportBandwidth, (float)stats->multiPathBandwidth) ||
        EAT_CheckExceedThreshold(threshold, stats->lastPassiveReportLossRate, stats->lossRate) ||
        EAT_CheckExceedThreshold(threshold, stats->lastPassiveSmoothedRtt, stats->smoothedRtt)) {
        stats->lastPassiveReportBandwidth = stats->multiPathBandwidth;
        stats->lastPassiveReportLossRate = stats->lossRate;
        stats->lastPassiveSmoothedRtt = stats->smoothedRtt;
        return true;
    }
    return false;
}

static uint64_t EAT_GetRealTimeBandwidth(EAT *eat)
{
    EAT_CongestionSender *ccSender = &EAT_ConnectionCast(eat->conn)->packetSender.sentManager.ccSender;
    uint64_t powerStartRate = EAT_ConnectionCast(eat->conn)->packetSender.sentManager.powerStartRate;
    if (ccSender->ccAlgorithm == EAT_CONGESTION_CONTROL_BBR) {
        EAT_BbrSender *bbrSender = (EAT_BbrSender *)ccSender->ccCtx;
        if (bbrSender == NULL) {
            return 0;
        }
        if (bbrSender->isAtFullBandwidth) {
            return EAT_CongestionSenderGetBandwidthEstimate(ccSender);
        }
        if (powerStartRate > 0 && powerStartRate >= EAT_CongestionSenderGetPacingRate(ccSender)) {
            return powerStartRate;
        }
        return EAT_CongestionSenderGetPacingRate(ccSender);
    }
    if (ccSender->ccAlgorithm == EAT_CONGESTION_CONTROL_CUBIC) {
        if (powerStartRate > 0 && powerStartRate >= EAT_CongestionSenderGetBandwidthEstimate(ccSender)) {
            return powerStartRate;
        }
        return EAT_CongestionSenderGetBandwidthEstimate(ccSender);
    }
    return 0;
}

// Memory consumption EAT stats
void EAT_UpdateStats(EAT_Connection *connection)
{
    EAT_UpdateSenderStats(connection);
    EAT_UpdateCCStats(connection);
    EAT *eat = connection->base.eat;
    if (eat->eventHandler.onNetworkQualityReportedByEvent != NULL) {
        eat->stats.multiPathBandwidth = EAT_GetRealTimeBandwidth(eat);
        bool isConnected = connection->state.isConnected;
        bool updateNow = ((!connection->isAtFullBandwidth && eat->stats.isAtFullBandwidth) ? true : false);
        if (isConnected &&
            EAT_CheckPassiveReport(connection->base.config.statsChangeThresholdPercent, &eat->stats, updateNow)) {
            eat->eventHandler.onNetworkQualityReportedByEvent(eat, eat->eventHandler.user, &eat->stats);
        }
        if (updateNow) {
            connection->isAtFullBandwidth = true;
        }
    }

    if (connection->totalCountUpdateStats % EAT_NETWORK_QUALITY_REPORT_COUNT == 0) {
        EAT_RecordStats(connection);
        connection->totalCountUpdateStats = 0;
    }
}

void EAT_OnlyUpdateStats(EAT_Connection *connection)
{
    EAT_UpdateSenderStats(connection);
    EAT_UpdateCCStats(connection);
}

void EAT_RecordStats(EAT_Connection *connection)
{
#ifdef EAT_ENABLE_DETAIL_LOG
    EAT_NetWorkStats *stats = &connection->base.eat->stats;
    EAT_LOG_DTL("Record stats for conn:%lu [minRtt: %u, maxRtt: %u, smoothedRtt: %u, ptoCount: %u, lastSentPacket: "
        "%lu, lastAckedPacket: %lu, bandwidth: %lu, currentBandwidth: %lu, packetLost: %lu, totalPingReceived: "
        "%lu, packetRetransmitted: %lu]",
        EAT_GetConnSrcCid(connection), stats->minRtt, stats->maxRtt, stats->smoothedRtt, stats->ptoCount,
        stats->lastSentPacket, stats->lastAckedPacket, stats->bandwidth, stats->currentBandwidth, stats->packetLost,
        stats->totalPingReceived, stats->packetRetransmitted);
#endif
}

void EAT_UpdateSenderStats(EAT_Connection *connection)
{
    EAT_NetWorkStats *stats = &connection->base.eat->stats;
    stats->upLinkRate = (uint64_t)connection->upLinkRate;
    stats->downLinkRate = (uint64_t)connection->downLinkRate;
    stats->bufStatus = connection->bufStatus;
    stats->totalPingReceived = connection->totalPingReceived;
    stats->packetRetransmitted = connection->packetSender.packetRetransmitted;

    EAT_Sender *packetSender = &connection->packetSender;
    stats->pid = EAT_CurrentThreadID();
    // Update connection sender stats
    stats->maxPacketLength = packetSender->maxPacketLength;
    stats->sendWindow = packetSender->sendWindow;
    stats->sentBytes = packetSender->sentBytes;
    stats->sendFlags = packetSender->sendFlags;

    // Update connection rtt stats and packet pacing sender stats
    EAT_PacketSentManager *sentManager = &connection->packetSender.sentManager;
    stats->minRtt = sentManager->rtt.minRtt;
    stats->maxRtt = sentManager->rtt.maxRtt;
    stats->latestRtt = sentManager->rtt.latestRtt;
    stats->previousSRtt = sentManager->rtt.previousSRtt;
    stats->smoothedRtt = sentManager->rtt.smoothedRtt;
    stats->inFlightBytes = sentManager->inFlightBytes;
    stats->ptoCount = sentManager->ptoCount;
    stats->packetLost = sentManager->packetLost;
    stats->lastAckedPacket = sentManager->lastAckedPacket;
    stats->lastSentPacket = sentManager->lastSentPacket;
}

void EAT_UpdateCCStats(EAT_Connection *connection)
{
    EAT_CongestionSender *ccSender = &connection->packetSender.sentManager.ccSender;
    connection->base.eat->stats.ccAlgorithm = (uint8_t)ccSender->ccAlgorithm;
    switch (ccSender->ccAlgorithm) {
        case EAT_CONGESTION_CONTROL_BBR:
            EAT_UpdateBbrSenderStats(connection, ccSender);
            break;
        case EAT_CONGESTION_CONTROL_CUBIC:
            EAT_UpdateCubicSenderStats(connection, ccSender);
            break;
        case EAT_NUM_CONGESTION_CONTROL_TYPES:
            /* fall through */
        default:
            break;
    }
}

void EAT_UpdateCubicSenderStats(EAT_Connection *connection, EAT_CongestionSender *ccSender)
{
    if (ccSender == NULL || ccSender->ccCtx == NULL) {
        EAT_LOG_DTL("update cubic stats failed, ccSender->ccCtx or ccSender is null");
        return;
    }
    EAT_UpdateCubicSamplerStats(connection, ccSender);
}

void EAT_UpdateBbrSenderStats(EAT_Connection *connection, EAT_CongestionSender *ccSender)
{
    if (ccSender == NULL || ccSender->ccCtx == NULL) {
        EAT_LOG_DTL("update bbr stats failed, ccSender->ccCtx or ccSender is null");
        return;
    }
    EAT_UpdateCCSamplerStats(connection, ccSender);
    EAT_BbrSender *bbrSender = (EAT_BbrSender *)ccSender->ccCtx;
    if (bbrSender == NULL) {
        return;
    }
    EAT_NetWorkStats *stats = &connection->base.eat->stats;
    stats->mode = (uint8_t)bbrSender->mode;
    stats->recoveryWindow = bbrSender->recoveryWindow;
    stats->minRttTimestamp = bbrSender->minRttTimestamp;
    stats->pacingGain = bbrSender->pacingGain;
    stats->cwndGain = bbrSender->cwndGain;
    stats->isAtFullBandwidth = bbrSender->isAtFullBandwidth;
    stats->lastSampleIsAppLimited = bbrSender->lastSampleIsAppLimited;
    stats->hasNonAppLimitedSample = bbrSender->hasNonAppLimitedSample;
    stats->totalBytesLostBefore = bbrSender->totalBytesLostBefore;
    stats->totalBytesAckedBefore = bbrSender->totalBytesAckedBefore;
    stats->exitStartupDueToLoss = bbrSender->exitStartupDueToLoss;
    stats->exitProbeRttAt = bbrSender->exitProbeRttAt;
    stats->initCwnd = bbrSender->initCwnd;
    stats->minCwnd = bbrSender->minCwnd;
    stats->maxCwnd = bbrSender->maxCwnd;
    stats->pacingRate = bbrSender->pacingRate;
    stats->cwnd = bbrSender->cwnd;
    stats->currentBytesLost = bbrSender->currentBytesLost;
    stats->currentBytesAcked = bbrSender->currentBytesAcked;
    stats->lossRate =
        bbrSender->bytesLostInRound > 0
            ? (float)(bbrSender->bytesLostInRound / (float)(bbrSender->bytesLostInRound + bbrSender->bytesAckedInRound))
            : 0;
}

void EAT_UpdateCubicSamplerStats(EAT_Connection *connection, EAT_CongestionSender *ccSender)
{
    if (ccSender == NULL) {
        EAT_LOG_DTL("update cubic stats failed, ccSender is null");
        return;
    }
    EAT_NetWorkStats *stats = &connection->base.eat->stats;
    stats->bandwidth = EAT_CongestionSenderGetBandwidthEstimate(ccSender);
    stats->currentBandwidth = EAT_CongestionSenderGetCurrentBandwidthEstimate(ccSender);
    stats->isAtFullBandwidth = !EAT_CongestionSenderInSlowStart(ccSender);
}

void EAT_UpdateCCSamplerStats(EAT_Connection *connection, EAT_CongestionSender *ccSender)
{
    if (ccSender == NULL) {
        EAT_LOG_DTL("update bbr stats failed, ccSender is null");
        return;
    }
    EAT_NetWorkStats *stats = &connection->base.eat->stats;
    stats->bandwidth = EAT_CongestionSenderGetBandwidthEstimate(ccSender);
    stats->currentBandwidth = EAT_CongestionSenderGetCurrentBandwidthEstimate(ccSender);

    EAT_BbrSender *bbrSender = (EAT_BbrSender *)ccSender->ccCtx;
    if (bbrSender == NULL || bbrSender->sampler == NULL) {
        EAT_LOG_DTL("The CC algorithm is not started or the corresponding content is not obtained");
        return;
    }
    EAT_BandwidthSampler *sampler = bbrSender->sampler;
    stats->totalBytesSent = sampler->totalBytesSent;
    stats->totalBytesAcked = sampler->totalBytesAcked;
    stats->totalBytesLost = sampler->totalBytesLost;
    stats->totalBytesSentAtLastAckedPacket = sampler->totalBytesSentAtLastAckedPacket;
    stats->lastAckedPacketSentTime = sampler->lastAckedPacketSentTime;
    stats->lastAckedPacketAckTime = sampler->lastAckedPacketAckTime;
    stats->isAppLimited = sampler->isAppLimited;
    stats->samplerBandwidth = sampler->bandwidth;
}

EAT_EXPORT EAT_ErrorCode EAT_GetNetWorkStats(EAT *eat, EAT_NetWorkStats *stats)
{
    if (eat == NULL || eat->conn == NULL || stats == NULL ||
        !EAT_ConnectionCast(eat->conn)->base.config.enableUpdateStats) {
        EAT_LOG_DTL(
            "The eat function is empty, or the enableUpdateStats is disabled, and the returned information is empty");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    PlatMutexLock(&eat->statsMutex);
    *stats = eat->stats;
    stats->upLinkRate = (uint64_t)conn->upLinkRate;
    stats->downLinkRate = (uint64_t)conn->downLinkRate;
    stats->bufStatus = conn->bufStatus;
    PlatMutexUnlock(&eat->statsMutex);
    stats->multiPathBandwidth = EAT_GetRealTimeBandwidth(eat);

    stats->earlyDataAttempted = conn->earlyDataAttempted;
    stats->earlyDataAccepted = conn->earlyDataAccepted;
    stats->earlyDataSentBytes = conn->earlyDataSentBytes;

    return EAT_ERROR_CODE_SUCCESS;
}
