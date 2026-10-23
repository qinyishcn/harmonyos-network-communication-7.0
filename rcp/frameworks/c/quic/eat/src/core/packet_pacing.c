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

#include "packet_pacing.h"
#include "log.h"
#include "connection.h"

#define EAT_PACING_INITIAL_BURST_TOKENS 10
#define EAT_PACING_INITIAL_BURST_SIZE 10
#define EAT_PACING_TIME_LEFT_SHIFT 1
#define EAT_PACING_US_TO_NS 1000

void EAT_PacketPacingInitialize(EAT_PacketPacing *pacing)
{
    pacing->initialBurstSize = EAT_PACING_INITIAL_BURST_SIZE;
    pacing->burstTokens = EAT_PACING_INITIAL_BURST_TOKENS;
    pacing->lumpyTokens = 0;
    pacing->idealNextPacketSendTime = 0;
    pacing->pacingLimited = false;
    pacing->delayRemain = 0;
}

void EAT_PacketPacingOnPacketSent(EAT_PacketPacing *pacing, EAT_SerializedPacket *packet, uint64_t bytesInFlight)
{
    EAT_PacketSentManager *sentManager = EAT_CONTAINER_OF(pacing, EAT_PacketSentManager, pacing);

    EAT_OnPacketSentInfo info = {.packetNumber = packet->packetNumber,
        .sentTime = packet->sentTime,
        .hasReTransmittableFrames = (bool)packet->hasReTransmittableFrames,
        .packetLen = packet->encryptedLen,
        .isRetransmit = 0U,
        .packetOutState = &packet->packetOutState};
    EAT_CongestionSenderOnPacketSent(&sentManager->ccSender, &info, bytesInFlight);

    if (packet->hasReTransmittableFrames == 0) {
        return;
    }

    uint64_t congestionWindow = EAT_CongestionSenderGetCongestionWindow(&sentManager->ccSender);

    // is_in_recovery
    if (bytesInFlight == 0 && !EAT_CongestionSenderIsInRecovery(&sentManager->ccSender)) {
        pacing->burstTokens = (uint32_t)EAT_MIN(pacing->initialBurstSize, (congestionWindow / EAT_DEFAULT_TCP_MSS));
    }

    if (pacing->burstTokens > 0) {
        --pacing->burstTokens;
        pacing->idealNextPacketSendTime = 0;
        pacing->delayRemain = 0;
        pacing->pacingLimited = false;
        return;
    }

    uint64_t ccRate = EAT_CongestionSenderGetPacingRate(&sentManager->ccSender);
    uint64_t delayRate = EAT_MAX(sentManager->powerStartRate, ccRate);
    if (delayRate == 0) {
        return;
    }

    uint64_t delay = (((uint64_t)packet->encryptedLen) << EAT_BITS_PER_BYTE_SHIFT) * EAT_US_PER_SECOND / delayRate;

    if (!pacing->pacingLimited || pacing->lumpyTokens == 0) {
        uint64_t pacingSize = EAT_MIN(
            EAT_LUMPY_PACING_SIZE, (uint64_t)(congestionWindow * EAT_LUMPY_CWND_FRACTION / EAT_DEFAULT_TCP_MSS));
        pacing->lumpyTokens = (uint32_t)EAT_MAX(1, (uint32_t)pacingSize);

        if (EAT_CongestionSenderGetBandwidthEstimate(&sentManager->ccSender) < EAT_LUMPY_PACING_MIN_BANDWIDTH) {
            pacing->lumpyTokens = 1;
        }
    }
    --pacing->lumpyTokens;
    if (pacing->pacingLimited) {
        pacing->idealNextPacketSendTime += delay;
        pacing->delayRemain = pacing->delayRemain % EAT_PACING_US_TO_NS;
        pacing->pacingLimited =
            EAT_CongestionSenderCanSend(&sentManager->ccSender, bytesInFlight + packet->encryptedLen);
        return;
    }

    pacing->idealNextPacketSendTime = packet->sentTime + delay;
    pacing->pacingLimited = EAT_CongestionSenderCanSend(&sentManager->ccSender, bytesInFlight + packet->encryptedLen);
}

uint64_t EAT_PacketPacingNextSendingTime(EAT_PacketPacing *pacing, uint64_t now, uint64_t bytesInFlight)
{
    EAT_PacketSentManager *sentManager = EAT_CONTAINER_OF(pacing, EAT_PacketSentManager, pacing);
    uint32_t granularityTimeUs = sentManager->conn->base.config.granularityTimeUs;
    if (!EAT_CongestionSenderCanSend(&sentManager->ccSender, bytesInFlight)) {
        uint64_t nextTime = now + ((uint64_t)sentManager->rtt.minRtt >> EAT_PACING_TIME_LEFT_SHIFT);
        return EAT_MAX(nextTime, now + granularityTimeUs);
    }

    if (pacing->burstTokens > 0 || pacing->lumpyTokens > 0 || bytesInFlight == 0 ||
        pacing->idealNextPacketSendTime <= now) {
        return now;
    }

    if (pacing->idealNextPacketSendTime > now + granularityTimeUs) {
        return pacing->idealNextPacketSendTime;
    }

    return now;
}
