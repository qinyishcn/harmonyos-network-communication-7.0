/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_HEADERS_H
#define REMOTE_COMMUNICATION_CURL_HEADERS_H

#include "rcp/http_options.h"
#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {
[[nodiscard]] std::shared_ptr<curl_slist> CurlParseHeader(const std::shared_ptr<Headers> &headers);
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_CURL_HEADERS_H */
