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

#ifndef EAT_CONGESTION_CONTROL_COMMON_H
#define EAT_CONGESTION_CONTROL_COMMON_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_LUMPY_PACING_SIZE 2
#define EAT_LUMPY_CWND_FRACTION 0.25
#define EAT_LUMPY_PACING_MIN_BANDWIDTH 1200000
#define EAT_DEFAULT_TCP_MSS 1460UL

#define EAT_NUMBER_MICROS_PER_SECOND 1000000UL
#define EAT_NUMBER_MILLIS_PER_SECOND 1000UL
#define EAT_BITS_PER_BYTE_SHIFT 3

typedef struct EAT_PacketSentManager EAT_PacketSentManager;

static inline uint64_t EAT_BandwidthFromBytesAndTimeDelta(uint64_t bytes, uint64_t timeDeltaUs)
{
    uint64_t total = (bytes << EAT_BITS_PER_BYTE_SHIFT) * EAT_NUMBER_MICROS_PER_SECOND;
    if (total == 0 || timeDeltaUs == 0) {
        return 0;
    }

    if (total < timeDeltaUs) {
        return 1;
    }

    return total / timeDeltaUs;
}

static inline uint64_t EAT_CongestionControlLimit(uint64_t val, uint64_t min, uint64_t max)
{
    if (val < min) {
        return min;
    }
    if (val > max) {
        return max;
    }
    return val;
}

typedef struct EAT_OnPacketSentInfo {
    uint64_t sentTime;
    uint64_t packetNumber;
    uint16_t packetLen;
    bool isRetransmit;                                 // used for ldcp
    bool hasReTransmittableFrames;                     // used for bbr
    struct EAT_BandwidthSampleState **packetOutState;  // used for bbr
} EAT_OnPacketSentInfo;

typedef struct EAT_OnAckedEndInfo {
    uint64_t bytesInFlight;
    uint64_t priorInFlight;
    uint64_t afterAckedInFlight;
    uint64_t ackTime;
    EAT_PacketSentManager *sentManager;  // used for bbr
    uint8_t space;
} EAT_OnAckedEndInfo;

typedef struct EAT_EcnEvent {
    uint64_t ackedBytes;                  // used in eat and ub
    uint64_t ceBytes;                     // used in eat and ub
    uint64_t now;                         // used in eat
    uint64_t ackDelay;                    // uead in eat
    uint64_t largestAckedPacketSentTime;  // used in eat
} EAT_EcnEvent;

#ifdef __cplusplus
}
#endif
#endif
