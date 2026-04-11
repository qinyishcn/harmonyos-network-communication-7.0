/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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