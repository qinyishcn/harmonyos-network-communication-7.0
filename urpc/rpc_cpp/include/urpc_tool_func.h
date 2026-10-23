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

#ifndef URPC_TOOL_FUNC_H
#define URPC_TOOL_FUNC_H
#include <string>
#include <chrono>
#include "urpc.h"

namespace Urpc {
int32_t GetDurationInMs(const std::chrono::steady_clock::time_point start);
uint32_t GetRemainingTimeOut(uint32_t timeOut, uint32_t elapsedTime);
void InitUrpcCallBufferByStubRequest(const StubRequest &request, UrpcCallBuffer &buf, int32_t serviceId,
    int32_t requestId, uint32_t timeOut, uint32_t type, uint32_t totalSize = 0, uint32_t offset = 0);
int32_t GetStubId();
int32_t GetCmdId();
int32_t GetRequestId();
int32_t GetSizeByFd(int32_t fd, uint32_t &size);
bool IsRetransSwitchOn();
bool IsEqual(SysNetInfo first, SysNetInfo second);
}
#endif