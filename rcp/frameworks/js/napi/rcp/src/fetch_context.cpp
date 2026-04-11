/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "fetch_context.h"

#include <utility>

namespace OHOS::NetStackExt::Rcp {
FetchContext::FetchContext(napi_env paraEnv, std::shared_ptr<Request> paraRequest, napi_value promise,
                           napi_value requestNapi, const std::string &id)
{
    env = paraEnv;
    promiseRef = NapiUtils::CreateReference(env, promise);
    requestRef = NapiUtils::CreateReference(env, requestNapi);
    request = std::move(paraRequest);
    fetchId = id;
#ifdef NODE_RCP
    threadsafe = NapiUtils::CreateThreadSafeFunc(env);
#endif
}

void FetchContext::Delete()
{
    // Delete explict, not in ~FetchContext because the thread may be destroyed before ~FetchContext
    NapiUtils::DeleteReference(env, requestRef);
    NapiUtils::DeleteReference(env, promiseRef);
    for (auto &ref : callbackRef) {
        NapiUtils::DeleteReference(env, ref);
    }
    deferred = nullptr;
#ifdef NODE_RCP
    if (threadsafe) {
        napi_release_threadsafe_function(threadsafe, napi_tsfn_abort);
        threadsafe = nullptr;
    }
#endif
}

} // namespace OHOS::NetStackExt::Rcp
