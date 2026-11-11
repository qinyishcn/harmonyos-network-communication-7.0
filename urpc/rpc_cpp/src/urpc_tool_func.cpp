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

#include "urpc_tool_func.h"
#include <chrono>
#include <atomic>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdint>
#include "nstackx_error.h"
#include "nstackx_log.h"

namespace Urpc {
using namespace std::chrono;

constexpr char TAG[] = "NSTACKX_URPC_TOOL_FUNC";
constexpr int32_t CMD_ID_INIT = 1000 * 10000;
constexpr uint32_t URPC_MAX_PRIORITY = 3;
std::atomic<int32_t> g_stubId = {0};
std::atomic<int32_t> g_cmdId = {CMD_ID_INIT};
std::atomic<int32_t> g_requestId = {1};

int32_t GetDurationInMs(const steady_clock::time_point start)
{
    steady_clock::time_point now = steady_clock::now();
    duration<int32_t, std::milli> time = duration_cast<milliseconds> (now - start);
    return time.count();
}

uint32_t GetRemainingTimeOut(uint32_t timeOut, uint32_t elapsedTime)
{
    if (timeOut > elapsedTime) {
        return timeOut - elapsedTime;
    } else {
        return 0;
    }
}

void InitUrpcCallBufferByStubRequest(const StubRequest &request, UrpcCallBuffer &buf, int32_t serviceId,
    int32_t requestId, uint32_t timeOut, uint32_t type, uint32_t totalSize, uint32_t offset)
{
    buf.serviceId = serviceId;
    buf.requestId = requestId;
    buf.timeOut = timeOut;
    buf.dataType = type;
    buf.streamIndex = 0;
    buf.funcName = request.funcName.c_str();
    buf.len = request.len;
    buf.buffer = request.buf;
    buf.totalSize = totalSize;
    buf.offset = offset;
    buf.priority = request.priority > URPC_MAX_PRIORITY ? URPC_MAX_PRIORITY : request.priority;
}

int32_t GetStubId()
{
    return g_stubId++;
}

int32_t GetCmdId()
{
    return g_cmdId++;
}

int32_t GetRequestId()
{
    return g_requestId++;
}

int32_t GetSizeByFd(int32_t fd, uint32_t &size)
{
    struct stat file;
    if (fstat(fd, &file) == -1 || file.st_size > UINT32_MAX) {
        LOGE(TAG, "Fstat error or file size is too big.");
        return NSTACKX_EFAILED;
    }
    size = static_cast<uint32_t>(file.st_size);
    return NSTACKX_EOK;
}

bool IsEqual(SysNetInfo first, SysNetInfo second)
{
    if (first.networkState == second.networkState &&
        first.mobileConnected == second.mobileConnected &&
        first.wifiConnected == second.wifiConnected &&
        first.simOperator == second.simOperator) {
        return true;
    }
    return false;
}
}