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
