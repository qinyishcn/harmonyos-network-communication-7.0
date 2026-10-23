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

#ifndef EAT_NETWORK_QUALITY_REPORT_H
#define EAT_NETWORK_QUALITY_REPORT_H

#include "eat.h"
#include "eat_worker.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_CongestionSender EAT_CongestionSender;
typedef struct EAT_Connection EAT_Connection;

void EAT_UpdateStats(EAT_Connection *connection);

void EAT_OnlyUpdateStats(EAT_Connection *connection);

void EAT_UpdateSenderStats(EAT_Connection *connection);

void EAT_RecordStats(EAT_Connection *connection);

void EAT_UpdateCCStats(EAT_Connection *connection);

void EAT_UpdateCubicSenderStats(EAT_Connection *connection, EAT_CongestionSender *ccSender);

void EAT_UpdateBbrSenderStats(EAT_Connection *connection, EAT_CongestionSender *ccSender);

void EAT_UpdateCubicSamplerStats(EAT_Connection *connection, EAT_CongestionSender *ccSender);

void EAT_UpdateCCSamplerStats(EAT_Connection *connection, EAT_CongestionSender *ccSender);

#ifdef __cplusplus
}
#endif
#endif  // EAT_NETWORK_QUALITY_REPORT_H
