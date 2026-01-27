/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_HTTP_CONFIGURATION_C_H
#define RCP_HTTP_CONFIGURATION_C_H

#include <memory>

#include "rcp.h"
#include "rcp_inner_types.h"
#include "rcp/configuration.h"
#include "rcp/session.h"
#include "rcp/http_options.h"

namespace OHOS::NetStackExt::RcpC {
std::shared_ptr<OHOS::NetStackExt::Rcp::SessionConfiguration> RcpToCppSessionConfiguration(
    const Rcp_SessionConfiguration *cSessionConfiguration);

void RcpToCppConfiguration(OHOS::NetStackExt::Rcp::Configuration &configuration,
                           const Rcp_Configuration *cConfiguration);

void RcpToCppRequestCookies(Rcp_RequestCookies *cRequestCookies, OHOS::NetStackExt::Rcp::RequestCookies &cookies);

std::shared_ptr<OHOS::NetStackExt::Rcp::Headers> RcpToCppHeaders(const Rcp_Headers *cHeaders);
Rcp_Headers *RcpToCHeaders(const std::shared_ptr<OHOS::NetStackExt::Rcp::Headers> &headers);
} // namespace OHOS::NetStackExt::Rcp

#endif