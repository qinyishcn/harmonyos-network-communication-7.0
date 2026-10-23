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

#ifndef EAT_CUBIC_SENDER_H
#define EAT_CUBIC_SENDER_H

#include "congestion_sender.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_CUBIC_INITIAL_WINDOW_PACKETS 10UL
#define EAT_CUBIC_MAX_WINDOW_PACKETS 200UL
#define EAT_CUBIC_FAST_CONVERGENCE 1
#define EAT_CUBIC_MIN_WINDOW (EAT_DEFAULT_TCP_MSS << 2)

#define EAT_CUBIC_TEN_TIMES_C 4U
#define EAT_CUBIC_TEN_TIMES_ECN_BETA 9U
#define EAT_CUBIC_TEN_TIMES_BETA 7U
#define EAT_CUBIC_TEN_TIMES_BETA_SCALE 10U
#define EAT_CUBIC_LEFT_SHIFTING 3
#define EAT_CUBIC_CUBE_LEFT_SHIFTING 9
#define EAT_CUBIC_MAX_GAP_TIME_MS 2500000

#define EAT_CUBIC_LOOP_BITS 30
#define EAT_CUBIC_SKIP_BIT 3
#define EAT_CUBIC_AND_NUMBER 7  // 2^3 -1

typedef struct EAT_CubicSender {
    const EAT_Rtt *rttStats;
    uint16_t segment;

    uint64_t slowStartThreshold;       // bytes
    uint64_t initialCongestionWindow;  // bytes
    uint64_t ccWindow;                 // bytes
    uint64_t windowMax;                // bytes
    uint64_t windowLastMax;            // bytes
    uint64_t originWindow;             // bytes
    uint64_t maxInFlightBytes;         // bytes

    uint64_t kCubic;                   // us
    uint64_t timeOfEpochStart;         // us
    uint64_t timeOfRecoveryStart;      // us

    uint64_t lastAckedPacketSentTime;
    uint64_t congestionEventNum;
    uint64_t ecnCongestionEventNum;
} EAT_CubicSender;

EAT_ErrorCode EAT_CubicSenderCreate(EAT_CongestionSender *sender, const EAT_CongestionControlConfig *config);
uint32_t EAT_CubeRoot(uint32_t radicand);

#ifdef __cplusplus
}
#endif
#endif
