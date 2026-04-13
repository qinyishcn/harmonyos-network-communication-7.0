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
