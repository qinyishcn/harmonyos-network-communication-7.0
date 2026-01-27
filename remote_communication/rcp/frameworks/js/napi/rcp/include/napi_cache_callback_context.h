/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_NAPI_CACHE_CALLBACK_CONTEXT_H
#define REMOTE_COMMUNICATION_NAPI_CACHE_CALLBACK_CONTEXT_H

#include "napi_utils.h"
#include "rcp/cache/operation_result.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct NapiCallbackContext {
    napi_env env = nullptr;
    napi_value promise = nullptr;

    explicit NapiCallbackContext(napi_env env);

    NapiCallbackContext(const NapiCallbackContext &) = delete;
    NapiCallbackContext &operator=(const NapiCallbackContext &) = delete;
    NapiCallbackContext(NapiCallbackContext &&) = delete;
    NapiCallbackContext &operator=(NapiCallbackContext &&) = delete;

    ~NapiCallbackContext();

    napi_status ResolveDeferred(napi_value resolution);

    template <typename T> napi_status RejectDeferred(const Cache::OperationResult<T> &result)
    {
        return RejectDeferred(result.errorCode, result.errorMessage);
    }

    void CallThreadsafeFunction(const NapiUtils::AsyncCallback &handler) const;

private:
    int64_t id_ = 0;
    napi_deferred deferred = nullptr;
    uint64_t moduleId = 0;
    napi_threadsafe_function threadsafeFunction = nullptr;

    void ReleaseThreadsafeFunction();
    napi_status RejectDeferred(Error errorCode, const std::string &errorMessage);
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_NAPI_CACHE_CALLBACK_CONTEXT_H
