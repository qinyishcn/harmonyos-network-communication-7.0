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

#ifndef REMOTE_COMMUNICATION_NAPI_CACHE_ENTITIES_PARSER_H
#define REMOTE_COMMUNICATION_NAPI_CACHE_ENTITIES_PARSER_H

#include "napi/native_api.h"
#include "rcp/cache/operation_result.h"
#include "rcp/cache/response/response_cache.h"

namespace OHOS::NetStackExt::Rcp::Cache {

napi_value CreateNapiExpirationPolicy(napi_env env, const ExpirationPolicy &expirationPolicy);
napi_value CreateNapiResponse(napi_env env, const CachedResponse &response);
napi_value CreateNapiRecord(napi_env env, napi_value napiKey, const std::shared_ptr<ResponseCacheRecord> &record);
napi_value CreateNapiState(napi_env env, const CacheState &cacheState);
napi_value CreateNapiKey(napi_env env, const ResponseCacheKey &key);
napi_value CreateNapiDump(napi_env env, const std::vector<std::shared_ptr<ResponseCacheRecord>> &records);

OperationResult<ResponseCache::UrlMatchKind> ParseUrlMatchKind(napi_env env, napi_value napiMatchKind);
StringResult ParseUrl(napi_env env, napi_value napiUrl);
OperationResult<ResponseCacheKey> ParseKey(napi_env env, napi_value napiKey);
std::shared_ptr<CachedResponse> ParseResponse(napi_env env, napi_value napiResponse);
ExpirationPolicy ParseExpirationPolicy(napi_env env, napi_value napiPolicy);
OperationResult<CacheConfiguration> ParseCacheConfiguration(napi_env env, napi_value napiConfiguration);
napi_value ExtractCookiesFromNapiHeaders(napi_env env, napi_value napiHeaders);
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_NAPI_CACHE_ENTITIES_PARSER_H
