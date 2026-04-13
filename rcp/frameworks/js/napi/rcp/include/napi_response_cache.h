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
