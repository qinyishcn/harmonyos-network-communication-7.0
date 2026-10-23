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

#include <mutex>

#include "rcp_trace.h"
#include "rcp_log.h"
#include "nlohmann/json.hpp"

#define TRIGGER_INTERVAL_S 90
#define TRIGGER_BATCH_SIZE 30

using namespace OHOS::HiviewDFX::HiAppEvent;
using namespace OHOS::NetStackExt::Rcp;

namespace OHOS::NetStackExt::Rcp {
static int64_t g_processorId = -1;
static std::mutex g_processorMutex;

struct KeyInfo {
    std::string transId;
    int result;
    int errCode;
    int64_t startTime;
    std::optional<std::string> apiName;
};

static void WriteEndEvent(const KeyInfo &keyInfo, const std::optional<ExtendResponseInfo> &info)
{
    const std::string &transId = keyInfo.transId;
    const int result = keyInfo.result;
    const int errCode = keyInfo.errCode;
    const int64_t startTime = keyInfo.startTime;

    std::string finalApiName;
    if (keyInfo.apiName.has_value()) {
        finalApiName = keyInfo.apiName.value();
    } else {
        finalApiName = RCP_APINAME_FETCH;
    }

    Event event("api_diagnostic", "api_exec_end", OHOS::HiviewDFX::HiAppEvent::BEHAVIOR);
    event.AddParam("trans_id", transId);
    event.AddParam("api_name", finalApiName);
    event.AddParam("sdk_name", std::string(RCP_SDK_NAME));
    event.AddParam("begin_time", startTime);
    event.AddParam("end_time", static_cast<int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch())
        .count()));
    event.AddParam("result", result);
    event.AddParam("error_code", errCode);
    if (info.has_value()) {
        nlohmann::json jsonContents;
        auto extInfo = info.value();
        ExtResInfoJsonParser parser{jsonContents};
        parser.TraverseErrInfo(extInfo, errCode);
        event.AddParam("contents", jsonContents.dump());
    }
    Write(event);
}

static int64_t AddProcessor()
{
    ReportConfig config;
    config.name = "ha_app_event";
    config.appId = ""; // TODO: change to opensource interface
    config.routeInfo = "AUTO";
    config.triggerCond.timeout = TRIGGER_INTERVAL_S;
    config.triggerCond.row = TRIGGER_BATCH_SIZE;
    config.eventConfigs.clear();
    {
        OHOS::HiviewDFX::HiAppEvent::EventConfig event1;
        event1.domain = "api_diagnostic";
        event1.name = "api_exec_end";
        event1.isRealTime = false;
        config.eventConfigs.push_back(event1);
    }
    {
        OHOS::HiviewDFX::HiAppEvent::EventConfig event2;
        event2.domain = "api_diagnostic";
        event2.name = "api_called_stat";
        event2.isRealTime = true;
        config.eventConfigs.push_back(event2);
    }
    {
        OHOS::HiviewDFX::HiAppEvent::EventConfig event3;
        event3.domain = "api_diagnostic";
        event3.name = "api_called_stat_cnt";
        event3.isRealTime = true;
        config.eventConfigs.push_back(event3);
    }
    return AppEventProcessorMgr::AddProcessor(config);
}

void RcpTraceApiEvent(int result, int errCode, int64_t startTime, const std::optional<ExtendResponseInfo> &info,
                      const std::optional<std::string> &apiName)
{
    {
        std::lock_guard<std::mutex> lock(g_processorMutex);
        if (g_processorId == -1) {
            g_processorId = AddProcessor();
        }
        if (g_processorId < 0) {
            return;
        }
    }
    std::string transId = std::string("transId_") + std::to_string(std::rand());
    KeyInfo keyInfo;
    keyInfo.transId = transId;
    keyInfo.result = result;
    keyInfo.errCode = errCode;
    keyInfo.startTime = startTime;
    keyInfo.apiName = apiName;
    WriteEndEvent(keyInfo, info);
}
}