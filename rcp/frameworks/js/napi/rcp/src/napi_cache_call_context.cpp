/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "napi_cache_call_context.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/error.h"

#include <vector>

namespace OHOS::NetStackExt::Rcp::Cache::Internal {

OperationResult<NapiCallContext> GetNapiCallContext(napi_env env, napi_callback_info info, size_t minParamNum,
                                                    size_t maxParamNum)
{
    napi_value jsThis = nullptr;
    size_t paramsCount = maxParamNum;

    NapiCallContext context;
    context.parameters.resize(maxParamNum + 1);

    napi_get_cb_info(env, info, &paramsCount, &context.parameters[0], &jsThis, nullptr);
    if (paramsCount < minParamNum) {
        return Cache::OperationResult<NapiCallContext>::Error(Errors::Interface::NotEnoughArguments(),
                                                              Error::InvalidParameter);
    }

    void *wrapped;
    if (napi_unwrap(env, jsThis, &(wrapped)) != napi_ok || wrapped == nullptr) {
        return Cache::OperationResult<NapiCallContext>::Error(Errors::Interface::NoNativeCache(),
                                                              Error::InvalidParameter);
    }

    context.nativeCache = static_cast<std::shared_ptr<Cache::AsyncResponseCache> *>(wrapped)->get();
    context.parameters.resize(paramsCount);
    return OperationResult<NapiCallContext>::Success(context);
}

} // namespace OHOS::NetStackExt::Rcp::Cache::Internal
