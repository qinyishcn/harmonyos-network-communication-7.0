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