/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "curl/curl.h"

#include "rcp/curl/curl_headers.h"
#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {
std::shared_ptr<curl_slist> CurlParseHeader(const std::shared_ptr<Headers> &headers)
{
    if (headers == nullptr) {
        RCP_LOGE("headers is nullptr");
        return {};
    }
    curl_slist *curlHeader = nullptr;
    for (const auto &[key, valueVec] : *headers) {
        for (const auto &value : valueVec) {
            std::string s;
            s.append(key).append(": ").append(value);
            curlHeader = curl_slist_append(curlHeader, s.c_str());
        }
    }
    return {curlHeader, curl_slist_free_all};
}
} // namespace OHOS::NetStackExt::Rcp
