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

#ifndef REMOTE_COMMUNICATION_QUIC_GETINFO_H
#define REMOTE_COMMUNICATION_QUIC_GETINFO_H

#include "chrono"
#include "rcp_quic.h"

struct QuicConnectionContext;

#ifdef __cplusplus

typedef struct QuicStats {
    uint64_t dnsTimeMs = 0;
    uint64_t connectTimeMs = 0;
    uint64_t dnsStartTimeTicks = 0;
    uint64_t connectStartTimeTicks = 0;
} QuicStats;
#endif

Rcp_QuicErrorCode GetStatisticsInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal,
                                    uint32_t *infoLen);
Rcp_QuicErrorCode GetAddressInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal, uint32_t *infoLen);
Rcp_QuicErrorCode GetConnectionIdInfo(QuicConnectionContext *ctx, Rcp_QuicConnInfo info, void *infoVal,
                                      uint32_t *infoLen);

#endif  // REMOTE_COMMUNICATION_QUIC_GETINFO_H
