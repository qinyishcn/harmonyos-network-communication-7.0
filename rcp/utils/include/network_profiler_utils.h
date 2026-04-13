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

#ifndef CONNECTIVITY_EXT_NETWORK_PROFILER_UTILS_H
#define CONNECTIVITY_EXT_NETWORK_PROFILER_UTILS_H

#include <memory>

#include "tlv_utils.h"
#include "rcp/request.h"
#include "rcp/response.h"
#include "rcp/http_options.h"

namespace OHOS::NetStackExt::Rcp {
struct TimeInfo;
class NetworkProfilerUtils {
public:
    NetworkProfilerUtils();
    ~NetworkProfilerUtils();
    void Parse(std::string requestId, const std::shared_ptr<Rcp::Request> &request,
               const std::shared_ptr<Rcp::Response> &response, const TimeInfo &timeInfo);
    void NetworkProfiling();

private:
    static bool IsProfilerEnable();
    void SendNetworkProfiling();
    static uint64_t GetBootTime();
    static std::string GetRawHeader(std::shared_ptr<Rcp::Headers> headers);

private:
    bool enable_ = false;
    uint64_t requestBeginTime_ = 0;
    DfxMessage msg_;
    void *data_ = nullptr;
    uint32_t dataSize_ = 0;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // CONNECTIVITY_EXT_NETWORK_PROFILER_UTILS_H
