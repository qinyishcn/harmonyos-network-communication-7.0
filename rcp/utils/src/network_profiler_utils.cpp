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

#include "network_profiler_utils.h"

#include "network_profiler.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr const size_t BUFFER_MAX_SIZE = 256 * 1024;
static constexpr const size_t RESPONSE_BODY_MAX_SIZE = 64 * 1024;

NetworkProfilerUtils::NetworkProfilerUtils()
{
    if (!IsProfilerEnable()) {
        RCP_LOGD("rcp network profiler disable");
        return;
    }
    enable_ = true;
    requestBeginTime_ = GetBootTime();
    msg_ = {};
}

NetworkProfilerUtils::~NetworkProfilerUtils()
{
    if (data_ != nullptr) {
        free(data_);
        data_ = nullptr;
    }
}

void NetworkProfilerUtils::Parse(std::string requestId, const std::shared_ptr<Rcp::Request> &request,
                                 const std::shared_ptr<Rcp::Response> &response, const TimeInfo &timeInfo)
{
    if (!enable_) {
        RCP_LOGD("rcp network profiler parse disable");
        return;
    }
    msg_ = {};
    msg_.requestBeginTime_ = requestBeginTime_;
    msg_.requestId_ = std::move(requestId);
    msg_.dnsEndTime_ = msg_.requestBeginTime_ + static_cast<uint64_t>(timeInfo.nameLookUpTime);
    msg_.tcpConnectEndTime_ =
        msg_.dnsEndTime_ + static_cast<uint64_t>(std::max(0.0, timeInfo.connectTime - timeInfo.nameLookUpTime));
    msg_.tlsHandshakeEndTime_ = msg_.tcpConnectEndTime_ +
                                static_cast<uint64_t>(std::max(0.0, timeInfo.tlsHandshakeTime - timeInfo.connectTime));
    msg_.firstSendTime_ =
        msg_.tlsHandshakeEndTime_ +
        static_cast<uint64_t>(
            std::max(0.0, timeInfo.preTransferTime -
                              std::max({timeInfo.nameLookUpTime, timeInfo.connectTime, timeInfo.tlsHandshakeTime})));
    msg_.firstRecvTime_ = msg_.firstSendTime_ +
                          static_cast<uint64_t>(std::max(0.0, timeInfo.startTransferTime - timeInfo.preTransferTime));
    msg_.requestEndTime_ = msg_.firstRecvTime_ + static_cast<uint64_t>(timeInfo.totalTime - timeInfo.startTransferTime);
    msg_.requestUrl_ = request->GetUrl();
    msg_.requestMethod_ = request->GetMethod();
    msg_.requestHeader_ = GetRawHeader(request->GetHeaders());
    msg_.responseStatusCode_ = static_cast<uint32_t>(response->GetStatusCode());
    msg_.responseHeader_ = GetRawHeader(response->GetHeaders());
    msg_.responseEffectiveUrl_ = response->GetEffectiveUrl();
    msg_.responseIpAddress_ = response->GetIpAddress();
    msg_.responseHttpVersion_ = response->GetHttpVersion();
    msg_.responseReasonPhrase_ = response->GetReasonPhrase();
    if (response->GetBody().data.size() > RESPONSE_BODY_MAX_SIZE) {
        msg_.responseBody_ = response->GetBody().data.substr(0, RESPONSE_BODY_MAX_SIZE);
    } else {
        msg_.responseBody_ = response->GetBody().data;
    }
}

void NetworkProfilerUtils::NetworkProfiling()
{
    if (!enable_) {
        RCP_LOGD("rcp network profiling disable");
        return;
    }
    if (msg_.requestBeginTime_ <= 0 && msg_.requestUrl_.empty()) {
        RCP_LOGE("rcp network profiling message invalid");
        return;
    }
    if (data_ == nullptr) {
        data_ = malloc(BUFFER_MAX_SIZE);
        if (data_ == nullptr) {
            RCP_LOGE("rcp network profiling malloc data failed");
            return;
        }
    }
    auto ret = TlvUtils::Encode(msg_, data_, dataSize_);
    if (ret != TLV_OK) {
        RCP_LOGE("rcp network profiling tlvEncode failed. code=%{public}u", ret);
        return;
    }
    SendNetworkProfiling();
}

bool NetworkProfilerUtils::IsProfilerEnable()
{
    auto profiler = OHOS::Developtools::Profiler::NetworkProfiler::GetInstance();
    if (profiler->IsProfilerEnable()) {
        return true;
    }
    return false;
}

void NetworkProfilerUtils::SendNetworkProfiling()
{
    if (data_ == nullptr || dataSize_ <= 0) {
        RCP_LOGE("rcp network profiling data invalid");
        return;
    }
    auto profiler = OHOS::Developtools::Profiler::NetworkProfiler::GetInstance();
    profiler->NetworkProfiling(0, static_cast<char *>(data_), dataSize_);
}

uint64_t NetworkProfilerUtils::GetBootTime()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string NetworkProfilerUtils::GetRawHeader(std::shared_ptr<Rcp::Headers> headers)
{
    if (headers == nullptr) {
        return {};
    }
    std::string rawHeader;
    std::for_each(headers->begin(), headers->end(),
                  [&rawHeader](const std::pair<std::string, std::vector<std::string>> &item) {
                        if (!item.second.empty()) {
                            rawHeader += item.first + ":" + *item.second.begin() + "\r\n";
                        }
                  });
    return rawHeader;
}
} // namespace OHOS::NetStackExt::Rcp