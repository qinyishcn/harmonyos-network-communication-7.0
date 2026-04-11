/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
