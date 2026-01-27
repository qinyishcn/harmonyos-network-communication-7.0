/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_EASY_HELPER_H
#define REMOTE_COMMUNICATION_CURL_EASY_HELPER_H

#include "curl/curl.h"

#define CURL_EASY_SET_OPTION_AND_LOG_ERROR(handle, opt, data)                                   \
    CURLcode result = curl_easy_setopt((handle), (opt), (data));                                \
    if (result != CURLE_OK) {                                                                   \
        const char *err = curl_easy_strerror(result);                                           \
        RCP_LOGE("Failed to set option: %{public}s, %{public}s %{public}d", #opt, err, result); \
    }

#define CURL_EASY_SET_OPTION(handle, opt, data)                     \
    do {                                                            \
        CURL_EASY_SET_OPTION_AND_LOG_ERROR((handle), (opt), (data)) \
        if (result != CURLE_OK) {                                   \
            return result;                                          \
        }                                                           \
    } while (0)

#define CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(handle, opt, data) \
    do {                                                             \
        CURL_EASY_SET_OPTION_AND_LOG_ERROR((handle), (opt), (data)); \
        if (result != CURLE_OK) {                                    \
            return CurlErrorConvertor::ConvertErrorCode(result);     \
        }                                                            \
    } while (0)

namespace OHOS::NetStackExt::Rcp {
const char *GetRequestUrl(CURL *easyHandle);
}
#endif // REMOTE_COMMUNICATION_CURL_EASY_HELPER_H
