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

#include "id_map.h"
#include <unordered_map>
#include <mutex>
#include "nstackx_error.h"
#include "nstackx_log.h"

constexpr char TAG[] = "NSTACKX_URPC_IP_MAP";

namespace UrpcInternal {
namespace IdMap {
std::unordered_map<int32_t, int32_t> g_reqIdToCmdIdMap;
std::unordered_map<int32_t, int32_t> g_cmdIdToReqIdMap;
std::unordered_map<int32_t, ResumeData> g_reqIdToResumeDataMap;
std::recursive_mutex g_idMapMutex;

void UpdateIdMap(int32_t requestId, int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    EraseByCmdId(cmdId);
    EraseByRequestId(requestId);
    g_reqIdToCmdIdMap[requestId] = cmdId;
    g_cmdIdToReqIdMap[cmdId] = requestId;
    LOGI(TAG, "update the mapping between requestId and cmdId. requestId %d cmdId %d", requestId, cmdId);
}

void UpdateIdMap(int32_t requestId, const ResumeData &data)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    g_reqIdToResumeDataMap[requestId] = data;
    LOGI(TAG, "update id map. requestId %d tid %llu wid %u", requestId, data.tid, data.wid);
}

int32_t GetRequestIdByCmdId(int32_t cmdId, int32_t &requestId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_cmdIdToReqIdMap.find(cmdId) == g_cmdIdToReqIdMap.end()) {
        LOGE(TAG, "failed to get request id by cmdId %d", cmdId);
        return NSTACKX_EFAILED;
    }
    requestId = g_cmdIdToReqIdMap[cmdId];
    return NSTACKX_EOK;
}

int32_t GetCmdIdByRequestId(int32_t requestId, int32_t &cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_reqIdToCmdIdMap.find(requestId) == g_reqIdToCmdIdMap.end()) {
        LOGE(TAG, "failed to get cmd id by requestId %d", requestId);
        return NSTACKX_EFAILED;
    }
    cmdId = g_reqIdToCmdIdMap[requestId];
    return NSTACKX_EOK;
}

int32_t GetResumeDataByRequestId(int32_t requestId, ResumeData &data)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_reqIdToResumeDataMap.find(requestId) == g_reqIdToResumeDataMap.end()) {
        LOGE(TAG, "failed to get resume data by requestId %d", requestId);
        return NSTACKX_EFAILED;
    }
    data = g_reqIdToResumeDataMap[requestId];
    return NSTACKX_EOK;
}

void EraseByCmdId(int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_cmdIdToReqIdMap.find(cmdId) == g_cmdIdToReqIdMap.end()) {
        return;
    }
    (void)g_reqIdToCmdIdMap.erase(g_cmdIdToReqIdMap[cmdId]);
    (void)g_cmdIdToReqIdMap.erase(cmdId);
}

void EraseByRequestId(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_reqIdToCmdIdMap.find(requestId) == g_reqIdToCmdIdMap.end()) {
        return;
    }
    (void)g_cmdIdToReqIdMap.erase(g_reqIdToCmdIdMap[requestId]);
    (void)g_reqIdToCmdIdMap.erase(requestId);
}

void UpdateResumeDataByRequestId(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    if (g_reqIdToResumeDataMap.find(requestId) == g_reqIdToResumeDataMap.end()) {
        LOGE(TAG, "failed to get resume data by requestId %d", requestId);
    }
    g_reqIdToResumeDataMap[requestId].isResponse = true;
}

void EraseResumeDataByRequestId(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    (void)g_reqIdToResumeDataMap.erase(requestId);
}

void CleanIdMap()
{
    std::lock_guard<std::recursive_mutex> lck(g_idMapMutex);
    g_reqIdToCmdIdMap.clear();
    g_cmdIdToReqIdMap.clear();
    g_reqIdToResumeDataMap.clear();
}
} // namespace IdMap
} // namespace UrpcInternal