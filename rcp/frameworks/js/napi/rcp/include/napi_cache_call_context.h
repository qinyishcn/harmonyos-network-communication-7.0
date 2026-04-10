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

#ifndef REMOTE_COMMUNICATION_NAPI_CACHE_CALL_CONTEXT_H
#define REMOTE_COMMUNICATION_NAPI_CACHE_CALL_CONTEXT_H

#include "napi/native_api.h"
#include "rcp/cache/async_response_cache.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct NapiCallContext {
    std::vector<napi_value> parameters;
    AsyncResponseCache *nativeCache{};
    std::string errorDetails;

    const napi_value &operator[](size_t index)
    {
        return parameters[index];
    }

    [[nodiscard]] size_t Size() const
    {
        return parameters.size();
    }
};

namespace Internal {
OperationResult<NapiCallContext> GetNapiCallContext(napi_env env, napi_callback_info info, size_t minParamNum,
                                                    size_t maxParamNum);
}

template <size_t minParamNum = 0, size_t maxParamNum = 0>
OperationResult<NapiCallContext> GetNapiCallContext(napi_env env, napi_callback_info info)
{
    static_assert(minParamNum <= maxParamNum,
                  "The minimum number of call context parameters cannot be greater than the maximum number of call "
                  "context parameters");
    return Internal::GetNapiCallContext(env, info, minParamNum, maxParamNum);
}

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_NAPI_CACHE_CALL_CONTEXT_H
