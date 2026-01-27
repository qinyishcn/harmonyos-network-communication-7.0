/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/curl/curl_easy_helper.h"

namespace OHOS::NetStackExt::Rcp {

const char *GetRequestUrl(CURL *easyHandle)
{
    const char *url = nullptr;
    curl_easy_getinfo(easyHandle, CURLINFO_EFFECTIVE_URL, &url);
    return url;
}

} // namespace OHOS::NetStackExt::Rcp