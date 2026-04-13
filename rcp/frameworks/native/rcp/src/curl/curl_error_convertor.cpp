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

#include "rcp/curl/curl_error_convertor.h"
#include "rcp_error_utils.h"

namespace OHOS::NetStackExt::Rcp {
uint32_t CurlErrorConvertor::ConvertErrorCode(uint32_t code)
{
    if (code == CURLE_OK) {
        return CURLE_OK;
    }
    if (code > ERROR_CODE_BASE) {
        return code;
    }
    return ERROR_CODE_BASE + code;
}
std::string CurlErrorConvertor::GetErrorString(uint32_t code)
{
    if (CommonUtils::IsRcpCode(code)) {
        return CommonUtils::GetStringifiedRcpError(static_cast<Error>(code));
    }

    auto curlCode = code - ERROR_CODE_BASE;
    if (curlCode < CURL_LAST) {
        return curl_easy_strerror(static_cast<CURLcode>(curlCode));
    }
    return "Unknown Error";
}
} // namespace OHOS::NetStackExt::Rcp