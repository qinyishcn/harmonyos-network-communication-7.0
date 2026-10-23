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

#ifndef URPC_IP_MAP_H
#define URPC_IP_MAP_H
#include <cstdint>

namespace UrpcInternal {
namespace IdMap {
struct ResumeData {
    uint64_t tid;
    uint32_t wid;
    bool isResponse;
    uint32_t priority;
};

void UpdateIdMap(int32_t requestId, int32_t cmdId);
void UpdateIdMap(int32_t requestId, const ResumeData &data);

int32_t GetRequestIdByCmdId(int32_t cmdId, int32_t &requestId);
int32_t GetCmdIdByRequestId(int32_t requestId, int32_t &cmdId);
int32_t GetResumeDataByRequestId(int32_t requestId, ResumeData &data);

void UpdateResumeDataByRequestId(int32_t requestId);
void EraseByCmdId(int32_t cmdId);
void EraseByRequestId(int32_t requestId);
void EraseResumeDataByRequestId(int32_t requestId);

void CleanIdMap();
} // namespace IdMap
} // namespace UrpcInternal
#endif // ifndef URPC_IP_MAP_H