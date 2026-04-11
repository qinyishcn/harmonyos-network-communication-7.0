/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_HTTP_RESPONSE_C_H
#define RCP_HTTP_RESPONSE_C_H

#include <memory>

#include "rcp.h"

namespace OHOS::NetStackExt::RcpC {
struct Rcp_HttpResponse {
    std::shared_ptr<OHOS::NetStackExt::Rcp::Response> cppResponse;
};

Rcp_Response *RcpToCResponse(const std::shared_ptr<OHOS::NetStackExt::Rcp::Response> &response,
                             const Rcp_Request *cRequest, Rcp_ResponseCallback callback, void *usrCtx);
} // namespace OHOS::NetStackExt::RcpC
#endif