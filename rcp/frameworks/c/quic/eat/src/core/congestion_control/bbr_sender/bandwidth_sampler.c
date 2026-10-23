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

#include "bandwidth_sampler.h"
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CC

EAT_BandwidthSampler *EAT_BandwidthSamplerCreate(EAT_Cache *cache)
{
    EAT_BandwidthSampler *sampler = malloc(sizeof(EAT_BandwidthSampler));
    if (sampler == NULL) {
        return NULL;
    }

    sampler->totalBytesSent = 0;
    sampler->totalBytesAcked = 0;
    sampler->totalBytesLost = 0;
    sampler->totalBytesSentAtLastAckedPacket = 0;
    sampler->lastAckedPacketSentTime = 0;
    sampler->lastAckedPacketAckTime = 0;
    sampler->lastSentPacket = 0;
    sampler->lastAckedPacket = 0;
    sampler->endOfAppLimitedPhase = UINT64_MAX;
    sampler->bytesInFlight = 0;
    sampler->totalBytesAckedAfterLastAckEvent = 0;
    sampler->isAppLimited = true;

    HLIST_INIT(&sampler->sample);
    sampler->cache = cache;

    return sampler;
}

void EAT_BandwidthSamplerDestroy(EAT_BandwidthSampler *sampler)
{
    EAT_BandwidthSample *bwSample = NULL;
    HLIST_FOR_EACH_POP(bwSample, EAT_BandwidthSample, node, &sampler->sample)
    {
        EAT_CacheFree(sampler->cache, bwSample);
    }

    free(sampler);
}

void EAT_BandwidthSamplerOnPacketSent(EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t bytesInFlight)
{
    if (*info->packetOutState != NULL) {
        EAT_LOG_WARN("sent packet %lu already has state", info->packetNumber);
        return;
    }

    sampler->lastSentPacket = info->packetNumber;
    if (!info->hasReTransmittableFrames) {
        return;
    }

    EAT_BandwidthSampleState *state = (EAT_BandwidthSampleState *)EAT_CacheAlloc(sampler->cache);
    if (state == NULL) {
        return;
    }

    sampler->totalBytesSent += info->packetLen;

    if (bytesInFlight == 0) {
        sampler->lastAckedPacketAckTime = info->sentTime;
        // In this situation ack compression is not a concern, set send rate to effectively infinite.
        sampler->lastAckedPacketSentTime = info->sentTime;
        sampler->totalBytesSentAtLastAckedPacket = sampler->totalBytesSent;
    }

    state->sendState.totalBytesSent = sampler->totalBytesSent;
    state->sendState.totalBytesAcked = sampler->totalBytesAcked;
    state->sendState.totalBytesLost = sampler->totalBytesLost;
    state->sendState.bytesInFlight = bytesInFlight;
    sampler->bytesInFlight = bytesInFlight;
    state->sendState.isAppLimited = sampler->isAppLimited;

    state->sentTime = info->sentTime;
    state->packetSize = info->packetLen;
    state->lastAckBytesSent = sampler->totalBytesSentAtLastAckedPacket;
    state->lastAckSentTime = sampler->lastAckedPacketSentTime;
    state->lastAckAckTime = sampler->lastAckedPacketAckTime;

    *info->packetOutState = state;
}

EAT_BandwidthSample *EAT_BandwidthSamplerOnAckedInner(
    EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t ackTime)
{
    EAT_BandwidthSample *sample = NULL;
    if (*info->packetOutState == NULL) {
        return NULL;
    }

    EAT_BandwidthSampleState *state = *info->packetOutState;
    sampler->totalBytesAcked += state->packetSize;
    sampler->totalBytesSentAtLastAckedPacket = state->sendState.totalBytesSent;
    sampler->lastAckedPacketSentTime = state->sentTime;
    sampler->lastAckedPacketAckTime = ackTime;

    bool isApplimited = state->sendState.isAppLimited;

    if (sampler->isAppLimited) {
        // Exit app-limited phase in two cases:
        // (1) endOfAppLimitedPhase is not initialized, i.e., so far all
        // packets are sent while there are buffered packets or pending data.
        // (2) The current acked packet is after the sent packet marked as the end
        // of the app limit phase.
        if (sampler->endOfAppLimitedPhase == UINT64_MAX || info->packetNumber > sampler->endOfAppLimitedPhase) {
            sampler->isAppLimited = false;
        }
    }

    if (state->lastAckSentTime == 0) {
        EAT_CacheFree(sampler->cache, state);
        *info->packetOutState = NULL;
        return NULL;
    }

    //  Infinite rate indicates that the sampler is supposed to discard the
    //  current send rate sample and use only the ack rate.
    uint64_t sendRate = UINT64_MAX;
    if (state->sentTime > state->lastAckSentTime) {
        sendRate = EAT_BandwidthFromBytesAndTimeDelta(
            state->sendState.totalBytesSent - state->lastAckBytesSent, state->sentTime - state->lastAckSentTime);
    }

    // During the slope calculation, ensure that ack time of the current packet is
    // always larger than the time of the previous packet, otherwise division by
    // zero or integer underflow can occur.
    if (ackTime <= state->lastAckAckTime) {
        // LOG output
        EAT_CacheFree(sampler->cache, state);
        *info->packetOutState = NULL;
        return NULL;
    }

    uint64_t ackRate = EAT_BandwidthFromBytesAndTimeDelta(
        sampler->totalBytesAcked - state->sendState.totalBytesAcked, ackTime - state->lastAckAckTime);

    uint64_t rtt = ackTime - state->sentTime;

    EAT_LOG_DTL("OnAckedInner: pkn %lu, sendTime %lu, ackTime %lu, lastAckSentTime %lu, lastAckAckTime %lu, "
                "sendRate %lu,  ackRate %lu, rtt %lu, sendTotal %lu, sentDeltaTime %lu, ackTotal %lu, ackDeltaTime %lu",
        info->packetNumber, state->sentTime, ackTime, state->lastAckSentTime, state->lastAckAckTime, sendRate, ackRate,
        rtt, state->sendState.totalBytesSent - state->lastAckBytesSent, state->sentTime - state->lastAckSentTime,
        sampler->totalBytesAcked - state->sendState.totalBytesAcked, ackTime - state->lastAckAckTime);

    uint64_t lastSendStateInFlight = state->sendState.bytesInFlight;
    sample = &state->sample;
    *info->packetOutState = NULL;

    sample->bandwidth = EAT_MIN(sendRate, ackRate);
    sample->isAppLimited = isApplimited;
    sample->rtt = rtt;
    sample->lastSendStatebytesInFlight = lastSendStateInFlight;
    sample->totalBytesLost = sampler->totalBytesLost;
    sample->totalBytesAcked = sampler->totalBytesAcked;
    return sample;
}

void EAT_BandwidthSamplerOnAcked(
    EAT_BandwidthSampler *sampler, EAT_OnPacketSentInfo *info, uint64_t ackTime, uint32_t lostPacketSize)
{
    if (*info->packetOutState == NULL) {
        return;
    }

    EAT_BandwidthSample *sample = EAT_BandwidthSamplerOnAckedInner(sampler, info, ackTime);
    if (sample == NULL) {
        return;
    }

    HlistAddTail(&sampler->sample, &sample->node);
}

void EAT_BandwidthSamplerUpdateBandwidthSample(
    EAT_BandwidthSampler *sampler, EAT_BandwidthSample *sample, uint64_t ackedPacket)
{
    EAT_BandwidthSample *bwSample = NULL;
    uint64_t bandwidth = 0LLU;
    uint64_t minRtt = UINT64_MAX;
    bool isAppLimited = false;
    HLIST_FOR_EACH_POP(bwSample, EAT_BandwidthSample, node, &sampler->sample)
    {
        if (bwSample->isAppLimited) {
            isAppLimited = true;
        }
        bandwidth = EAT_MAX(bandwidth, bwSample->bandwidth);
        minRtt = EAT_MIN(minRtt, bwSample->rtt);
        EAT_CacheFree(sampler->cache, bwSample);
    }

    sampler->bandwidth = bandwidth;
    sampler->lastAckedPacket = ackedPacket;
    sample->bandwidth = bandwidth;
    sample->rtt = minRtt;
    sample->isAppLimited = isAppLimited;
    sample->extraAcked = EAT_BandwidthSamplerOnAckedEventEnd(sampler, sample->bandwidth);
}

void EAT_BandwidthSamplerOnApplicationLimited(EAT_BandwidthSampler *sampler)
{
    sampler->isAppLimited = true;
    sampler->endOfAppLimitedPhase = sampler->lastSentPacket;
}

void EAT_BandwidthSamplerOnNeutered(EAT_BandwidthSampler *sampler, uint64_t packetNumber)
{}

uint64_t EAT_BandwidthSamplerOnAckedEventEnd(EAT_BandwidthSampler *sampler, uint64_t bandwidth)
{
    uint64_t newlyAckedBytes = sampler->totalBytesAcked - sampler->totalBytesAckedAfterLastAckEvent;
    if (newlyAckedBytes == 0) {
        return 0;
    }
    sampler->totalBytesAckedAfterLastAckEvent = sampler->totalBytesAcked;
    return newlyAckedBytes;
}
