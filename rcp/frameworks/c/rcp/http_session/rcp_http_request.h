/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_HTTP_REQUEST_C_H
#define RCP_HTTP_REQUEST_C_H

#include <memory>

#include "rcp.h"
#include "rcp_inner_types.h"
#include "rcp/request.h"

namespace OHOS::NetStackExt::RcpC {
std::shared_ptr<OHOS::NetStackExt::Rcp::Request> RcpToCppRequest(const Rcp_SessionConfiguration *cSessionConfiguration,
                                                                 const Rcp_Request *cRequest);
} // namespace OHOS::NetStackExt::Rcp

#endif