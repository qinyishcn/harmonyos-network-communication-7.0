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

#ifndef EAT_CONGESTION_SENDER_H
#define EAT_CONGESTION_SENDER_H

#include "congestion_common.h"
#include "eat.h"
#include "hlist.h"
#include "rtt.h"
#include "cache.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_MAX_V6_PACKET_SIZE 1452UL
#define EAT_MAX_OUTGOING_PACKET_SIZE EAT_MAX_V6_PACKET_SIZE  // The maximum outgoing packet size allowed.
#define EAT_MAX_SEGMENT_SIZE EAT_DEFAULT_TCP_MSS
#define EAT_SAMPLER_TIME_INTERNAL_THRESHOLD 2000000          // The threshold of the sampling period is 2 seconds.

typedef struct EAT_CongestionControlConfig {
    EAT_CongestionControlAlgorithm cc;
    EAT_Rtt *rttStats;
    EAT_Cache *cache;
    uint16_t mtu;
    bool enableUpdateStats;
} EAT_CongestionControlConfig;

typedef struct EAT_CongestionSenderAction {
    // Memory consumption of not used bbr
    // Update the state of connection when you send a packet to peer.
    void (*onPacketSent)(void *congestionSender, EAT_OnPacketSentInfo *info, const uint64_t bytesInFlight);

    // Handle the congestion events each acked paket number.
    void (*onAcked)(
        void *congestionSender, EAT_OnPacketSentInfo *info, const uint64_t ackTime, uint32_t lostPacketSize);
    // Handle the congestion events(lost or ack).
    void (*onAckedEnd)(void *congestionSender, const EAT_OnAckedEndInfo *info);

    // Handle the congestion events signaled by ECN
    void (*onEcn)(void *congestionSender, void *ecnEvent);

    // Return the current pacing rate.
    uint64_t (*getPacingRate)(void *congestionSender);

    // Return the current estimate bandwidth.
    uint64_t (*getBandwidthEstimate)(void *congestionSender);

    // currentBandwidthEstimate is more sensitive than getBandwidthEstimate, Not affected by convergence time
    uint64_t (*getCurrentBandwidthEstimate)(void *congestionSender);

    // Check whether the current state is in slow start.
    bool (*inSlowStart)(void *congestionSender);
    // Check whether the current state is in recovery.
    bool (*isInRecovery)(void *congestionSender);
    // Get the current congestion window
    uint64_t (*getCongestionWindow)(void *congestionSender);

    // Check whether packets can be sent.
    bool (*canSend)(void *congestionSender, uint64_t bytesInFlight);
    // Handle application limit.
    void (*onApplicationLimited)(void *congestionSender, uint64_t bytesInFlight);

    // Destroy a congestion sender object.
    void (*destroyCongestionSender)(void *congestionSender);
} EAT_CongestionSenderAction;

typedef struct EAT_CongestionSender {
    EAT_CongestionControlAlgorithm ccAlgorithm;
    void *ccCtx;
    EAT_CongestionSenderAction actions;
} EAT_CongestionSender;

EAT_ErrorCode EAT_CongestionSenderInitialize(
    EAT_CongestionSender *congestionSender, const EAT_CongestionControlConfig *config);
void EAT_CongestionSenderFinalize(EAT_CongestionSender *congestionSender);

static inline void EAT_CongestionSenderOnPacketSent(
    EAT_CongestionSender *congestionSender, EAT_OnPacketSentInfo *info, uint64_t bytesInFlight)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || congestionSender->actions.onPacketSent == NULL) {
        return;
    }

    congestionSender->actions.onPacketSent(congestionSender->ccCtx, info, bytesInFlight);
}

static inline void EAT_CongestionSenderOnAcked(
    EAT_CongestionSender *congestionSender, EAT_OnPacketSentInfo *info, const uint64_t ackTime, uint32_t lostPacketSize)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || info == NULL ||
        congestionSender->actions.onAcked == NULL) {
        return;
    }

    congestionSender->actions.onAcked(congestionSender->ccCtx, info, ackTime, lostPacketSize);
}

static inline void EAT_CongestionSenderOnAckedEnd(
    EAT_CongestionSender *congestionSender, const EAT_OnAckedEndInfo *info)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || info == NULL ||
        congestionSender->actions.onAckedEnd == NULL) {
        return;
    }

    congestionSender->actions.onAckedEnd(congestionSender->ccCtx, info);
}

static inline void EAT_CongestionSenderOnEcn(EAT_CongestionSender *congestionSender, void *ecnEvent)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || congestionSender->actions.onEcn == NULL ||
        ecnEvent == NULL) {
        return;
    }

    congestionSender->actions.onEcn(congestionSender->ccCtx, ecnEvent);
}

static inline uint64_t EAT_CongestionSenderGetPacingRate(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.getPacingRate == NULL) {
        return 0;
    }

    return congestionSender->actions.getPacingRate(congestionSender->ccCtx);
}

static inline uint64_t EAT_CongestionSenderGetBandwidthEstimate(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.getBandwidthEstimate == NULL) {
        return 0;
    }

    return congestionSender->actions.getBandwidthEstimate(congestionSender->ccCtx);
}

static inline uint64_t EAT_CongestionSenderGetCurrentBandwidthEstimate(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.getCurrentBandwidthEstimate == NULL) {
        return 0;
    }

    return congestionSender->actions.getCurrentBandwidthEstimate(congestionSender->ccCtx);
}

static inline bool EAT_CongestionSenderInSlowStart(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || congestionSender->actions.inSlowStart == NULL) {
        return true;
    }

    return congestionSender->actions.inSlowStart(congestionSender->ccCtx);
}

static inline bool EAT_CongestionSenderIsInRecovery(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || congestionSender->actions.isInRecovery == NULL) {
        return true;
    }

    return congestionSender->actions.isInRecovery(congestionSender->ccCtx);
}

static inline uint64_t EAT_CongestionSenderGetCongestionWindow(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.getCongestionWindow == NULL) {
        return 0;
    }

    return congestionSender->actions.getCongestionWindow(congestionSender->ccCtx);
}

static inline bool EAT_CongestionSenderCanSend(EAT_CongestionSender *congestionSender, uint64_t bytesInFlight)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL || congestionSender->actions.canSend == NULL) {
        return true;
    }

    return congestionSender->actions.canSend(congestionSender->ccCtx, bytesInFlight);
}

static inline void EAT_CongestionSenderOnApplicationLimited(
    EAT_CongestionSender *congestionSender, uint64_t bytesInFlight)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.onApplicationLimited == NULL) {
        return;
    }

    congestionSender->actions.onApplicationLimited(congestionSender->ccCtx, bytesInFlight);
}

#ifdef __cplusplus
}
#endif
#endif
