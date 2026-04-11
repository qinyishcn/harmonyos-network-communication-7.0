/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
