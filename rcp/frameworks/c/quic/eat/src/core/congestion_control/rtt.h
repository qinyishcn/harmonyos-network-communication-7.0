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

#ifndef EAT_RTT_H
#define EAT_RTT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_RTT_SMOOTH_LEFT_SHIFT 3
#define EAT_RTT_VARIATION_LEFT_SHIFT 2
#define EAT_INITIAL_RTT_US 333000UL

typedef struct EAT_Rtt {
    uint32_t latestRtt;
    uint32_t smoothedRtt;
    uint32_t previousSRtt;
    uint32_t minRtt;
    uint32_t maxRtt;
    uint32_t rttVariation;
    uint32_t maxAckDelay;  // the peer's max_ack_delay, default 25ms.
    uint64_t firstRttSampleTime;
    uint64_t latestRttUpdateTime;
} EAT_Rtt;

void EAT_RttInitialize(EAT_Rtt *rtt);
void EAT_UpdateRtt(EAT_Rtt *rtt, uint32_t rttSample, uint32_t ackDelay, uint64_t now);

#ifdef __cplusplus
}
#endif
#endif
