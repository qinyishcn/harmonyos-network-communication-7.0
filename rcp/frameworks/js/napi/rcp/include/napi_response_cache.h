/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_NAPI_RESPONSE_CACHE_H
#define REMOTE_COMMUNICATION_NAPI_RESPONSE_CACHE_H

#include "napi/native_api.h"

namespace OHOS::NetStackExt::Rcp {
napi_value CreateResponseCache(napi_env, napi_callback_info);
napi_value GetResponseCacheCount(napi_env, napi_callback_info);
napi_value ExtractCookies(napi_env, napi_callback_info);
napi_value GetMaxAutoRedirects(napi_env, napi_callback_info);
} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_NAPI_RESPONSE_CACHE_H
