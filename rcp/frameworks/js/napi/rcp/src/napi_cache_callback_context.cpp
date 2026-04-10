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

#include "napi_cache_callback_context.h"

#include "js_native_api.h"
#include "js_native_api_types.h"

#include "napi_manager.h"
#include "napi_parser.h"
#include "napi_utils.h"
#include "rcp_native_log.h"
#include "rcp_error_utils.h"
#include "node_api_types.h"
#include "spinlock_mutex.h"

#include <atomic>
#include <cstdint>
#include <unordered_set>

namespace OHOS::NetStackExt::Rcp::Cache {

static std::unordered_set<napi_env> liveEnvironments_;
static Synchronization::SpinlockMutex environmentsListAccessMutex_;
static void RegisterEnvironment(napi_env env)
{
    std::lock_guard lock(environmentsListAccessMutex_);
    if (liveEnvironments_.find(env) != liveEnvironments_.end()) {
        return;
    }


    static auto finalizeEnvironment = +[](napi_env env, void *finalize_data, void *finalize_hint) {
        std::lock_guard lock(environmentsListAccessMutex_);
        liveEnvironments_.erase(env);
    };
    napi_set_instance_data(env, nullptr, finalizeEnvironment, nullptr);

    liveEnvironments_.insert(env);
}

NapiCallbackContext::NapiCallbackContext(napi_env env) : env(env)
{
    static std::atomic<int64_t> counter = 0;

    id_ = ++counter;
    napi_create_promise(env, &deferred, &promise);

    RegisterEnvironment(env);
    moduleId = NapiManager::GetInstance(env)->GetModuleId();

#ifdef NODE_RCP
    threadsafeFunction = NapiUtils::CreateThreadSafeFunc(env);
#else
    threadsafeFunction = NapiManager::GetInstance(env)->GetThreadsafeFunc();
#endif
}

NapiCallbackContext::~NapiCallbackContext()
{
    ReleaseThreadsafeFunction();
}

napi_status NapiCallbackContext::ResolveDeferred(napi_value resolution)
{
    auto result = ::napi_resolve_deferred(env, deferred, resolution);
    ReleaseThreadsafeFunction();
    return result;
}

napi_status NapiCallbackContext::RejectDeferred(Error errorCode, const std::string &errorMessage)
{
    RCP_LOGD("[CACHENAPICB] NapiCallbackContext.RejectDeferred %{public}" PRId64 " %{public}s %{public}d", id_,
             errorMessage.c_str(), errorCode);

    auto napiError = CreateNapiRcpError(env, errorCode, CommonUtils::GetStringifiedRcpError(errorCode), errorMessage);

    auto result = ::napi_reject_deferred(env, deferred, napiError);
    ReleaseThreadsafeFunction();
    return result;
}

void NapiCallbackContext::CallThreadsafeFunction(const NapiUtils::AsyncCallback &handler) const
{
    std::lock_guard lock(environmentsListAccessMutex_);
    if (liveEnvironments_.find(env) == liveEnvironments_.end()) {
        return;
    }

    NapiUtils::NapiCallThreadsafeFunction(env, threadsafeFunction, handler, moduleId);
}

void NapiCallbackContext::ReleaseThreadsafeFunction()
{
#ifndef NODE_RCP
    return;
#endif
    std::lock_guard lock(environmentsListAccessMutex_);
    if (liveEnvironments_.find(env) == liveEnvironments_.end()) {
        return;
    }
    if (threadsafeFunction == nullptr) {
        return;
    }
    napi_release_threadsafe_function(threadsafeFunction, napi_tsfn_abort);
    threadsafeFunction = nullptr;
}
} // namespace OHOS::NetStackExt::Rcp::Cache
