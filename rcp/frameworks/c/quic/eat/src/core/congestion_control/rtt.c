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

#include "rtt.h"
#include "utils.h"
#include "log.h"
#include "defines.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_RTT

void EAT_RttInitialize(EAT_Rtt *rtt)
{
    rtt->latestRtt = 0U;
    rtt->minRtt = 0U;
    rtt->maxRtt = 0U;
    rtt->previousSRtt = 0U;
    rtt->smoothedRtt = EAT_INITIAL_RTT_US;
    rtt->rttVariation = rtt->smoothedRtt >> 1;
    rtt->maxAckDelay = EAT_DEFAULT_MAX_ACK_DELAY_MS;
    rtt->firstRttSampleTime = 0U;
    rtt->latestRttUpdateTime = 0U;
}

void EAT_UpdateRtt(EAT_Rtt *rtt, uint32_t rttSample, uint32_t ackDelay, uint64_t now)
{
    if (rtt == NULL || rttSample == 0U) {
        return;
    }
    if (rtt->firstRttSampleTime == 0U) {
        rtt->latestRtt = rttSample;
        rtt->minRtt = rttSample;
        rtt->smoothedRtt = rttSample;
        rtt->rttVariation = rtt->smoothedRtt >> 1;
        rtt->firstRttSampleTime = now;
    } else {
        rtt->minRtt = EAT_MIN(rtt->minRtt, rttSample);
        rtt->latestRtt = rttSample;
        rtt->previousSRtt = rtt->smoothedRtt;

        uint32_t adjustRtt = rttSample;
        uint32_t adjustAckDelay = EAT_MIN(rtt->maxAckDelay * EAT_US_PER_MS, ackDelay);
        if (adjustRtt >= adjustAckDelay + rtt->minRtt) {
            adjustRtt -= adjustAckDelay;
        }

        // rttVariation = 3/4 * rttVariation + 1/4 * abs(smoothedRtt - adjustRtt)
        rtt->rttVariation -= rtt->rttVariation >> EAT_RTT_VARIATION_LEFT_SHIFT;
        rtt->rttVariation +=
            (rtt->smoothedRtt > adjustRtt ? rtt->smoothedRtt - adjustRtt : adjustRtt - rtt->smoothedRtt) >>
            EAT_RTT_VARIATION_LEFT_SHIFT;

        // smoothedRtt = 7/8 * smoothedRtt + 1/8 * adjustRtt
        rtt->smoothedRtt -= rtt->smoothedRtt >> EAT_RTT_SMOOTH_LEFT_SHIFT;
        rtt->smoothedRtt += adjustRtt >> EAT_RTT_SMOOTH_LEFT_SHIFT;
    }
    rtt->maxRtt = EAT_MAX(rtt->maxRtt, rtt->latestRtt);
    rtt->latestRttUpdateTime = now;
    EAT_LOG_DTL(
        "UpdateRtt : UpdateTime %lu, rttSample %u, ackDelay %u, latestRtt %u, minRtt %u, smoothedRtt %u, rttVar %u ",
        rtt->latestRttUpdateTime, rttSample, ackDelay, rtt->latestRtt, rtt->minRtt, rtt->smoothedRtt,
        rtt->rttVariation);
}