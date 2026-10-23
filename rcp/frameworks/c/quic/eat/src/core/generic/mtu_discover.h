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

#ifndef EAT_MTU_DISCOVER_H
#define EAT_MTU_DISCOVER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct EAT_Connection EAT_Connection;
#define EAT_DISCOVER_RETRIES 3
#define EAT_DISCOVER_MTU_PRECISION 16
#define EAT_DISCOVER_MTU_DELAY 100
#define EAT_PNUM_UNSET_PN UINT64_MAX
#define EXPANSION_FACTOR 2

typedef enum EAT_MtuDiscoverState {
    EAT_IDLE = 0,
    EAT_WAITING,
    EAT_MTUD
} EAT_MtuDiscoverState;

typedef struct EAT_MtuDiscovery {
    EAT_MtuDiscoverState              state;
    uint64_t                          expires;
    uint16_t                          tries;
    uint16_t                          mtu;
    uint16_t                          mtud;
    uint16_t                          maxMtu;
    uint64_t                          mtuPnum[EAT_DISCOVER_RETRIES];
    uint16_t                          maxUdpPayloadSize;
} EAT_MtuDiscovery;

void EAT_ConnOnMtuDAlarmExpire(EAT_Connection *connection, uint64_t now);
void EAT_DiscoverMtu(EAT_Connection *connection);
void EAT_HandleDiscoverMtu(EAT_Connection *connection, uint64_t start, uint64_t end);

#ifdef __cplusplus
}
#endif

#endif