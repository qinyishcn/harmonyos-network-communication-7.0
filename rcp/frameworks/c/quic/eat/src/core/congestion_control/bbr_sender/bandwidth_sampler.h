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

#ifndef EAT_BANDWIDTH_SAMPLER_H
#define EAT_BANDWIDTH_SAMPLER_H

#include "defines.h"
#include "hlist.h"
#include "congestion_common.h"
#include "cache.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_BandwidthSampleSendState {
    uint64_t totalBytesSent;
    uint64_t totalBytesAcked;
    uint64_t totalBytesLost;
    uint64_t bytesInFlight;
    bool isAppLimited;
} EAT_BandwidthSampleSendState;

typedef struct EAT_BandwidthSample {
    HlistNode node;
    bool isAppLimited;
    uint64_t bandwidth;
    uint64_t rtt;
    uint64_t extraAcked;
    uint64_t totalBytesLost;
    uint64_t totalBytesAcked;
    uint64_t lastSendStatebytesInFlight;
} EAT_BandwidthSample;

/* BandwidthSample State stands for Bandwidth Packet State */
typedef struct EAT_BandwidthSampleState {
    EAT_BandwidthSample sample;
    EAT_BandwidthSampleSendState sendState;
    uint64_t sentTime;
    uint16_t packetSize;
    uint64_t lastAckBytesSent;
    uint64_t lastAckSentTime;
    uint64_t lastAckAckTime;
} EAT_BandwidthSampleState;

typedef struct EAT_BandwidthSampler {
    // The total number of congestion controlled bytes sent during the connection.
    uint64_t totalBytesSent;
    // The total number of congestion controlled bytes which were acknowledged.
    uint64_t totalBytesAcked;
    // The total number of congestion controlled bytes which were lost.
    uint64_t totalBytesLost;
    // The value of |total_bytes_sent_| at the time the last acknowledged packet
    // was sent. Valid only when |last_acked_packet_sent_time_| is valid.
    uint64_t totalBytesSentAtLastAckedPacket;
    // The time at which the last acknowledged packet was sent. Set to
    // 0 if no valid timestamp is available.
    uint64_t lastAckedPacketSentTime;
    // The time at which the most recent packet was acknowledged.
    uint64_t lastAckedPacketAckTime;

    // The most recently sent packet.
    uint64_t lastSentPacket;
    // The most recently acked packet.
    uint64_t lastAckedPacket;

    // The packet that will be acknowledged after this one will cause the sampler
    // to exit the app-limited phase.
    uint64_t endOfAppLimitedPhase;

    uint64_t bytesInFlight;
    bool isAppLimited;

    uint64_t totalBytesAckedAfterLastAckEvent;

    // The list to save all packet samples at each ACK Frame.
    Hlist sample;

    uint64_t bandwidth;
    EAT_Cache *cache;
} EAT_BandwidthSampler;

EAT_BandwidthSampler *EAT_BandwidthSamplerCreate(EAT_Cache *cache);
void EAT_BandwidthSamplerDestroy(EAT_BandwidthSampler *sampler);

void EAT_BandwidthSamplerOnPacketSent(
    EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t bytesInFlight);
void EAT_BandwidthSamplerOnAcked(
    EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t ackTime, uint32_t lostPacketSize);
EAT_BandwidthSample *EAT_BandwidthSamplerOnAckedInner(
    EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t ackTime);
uint64_t EAT_BandwidthSamplerOnAckedEventEnd(EAT_BandwidthSampler *sampler, uint64_t bandwidth);
void EAT_BandwidthSamplerOnApplicationLimited(EAT_BandwidthSampler *sampler);
void EAT_BandwidthSamplerOnNeutered(EAT_BandwidthSampler *sampler, uint64_t packetNumber);
void EAT_BandwidthSamplerUpdateBandwidthSample(
    EAT_BandwidthSampler *sampler, EAT_BandwidthSample *sample, uint64_t ackedPacket);

#ifdef __cplusplus
}
#endif
#endif
