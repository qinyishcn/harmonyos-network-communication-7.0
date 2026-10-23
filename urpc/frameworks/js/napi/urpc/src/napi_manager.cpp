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

#include <future>

#include "napi_utils.h"
#include "napi_manager.h"
#include "nstackx_log.h"

namespace OHOS::NetStackExt::Urpc {
static constexpr char NAPI_MANAGER_TAG[] = "URPC_NAPI_MANAGER";
static NapiUtils::UvHandlerQueue uvHandlerQueue;

static void ThreadSafeJsCallback(napi_env env, napi_value, void *, void *data)
{
    auto *promisePtr = reinterpret_cast<std::promise<bool> *>(data);
    if (uvHandlerQueue.Empty()) {
        if (promisePtr != nullptr) {
            promisePtr->set_value(true);
        }
        return;
    }
    auto handler = uvHandlerQueue.Pop();
    handler();
    if (promisePtr != nullptr) {
        promisePtr->set_value(true);
    }
}

void NapiManager::InvokeUvHandler(NapiUtils::UvHandler handler)
{
    if (std::this_thread::get_id() == mainThreadId_) {
        handler();
        return;
    }
    std::promise<bool> promise;
    auto future = promise.get_future();
    uvHandlerQueue.Push(handler);
    napi_acquire_threadsafe_function(threadsafeFunction_);
    napi_status status =
        napi_call_threadsafe_function(threadsafeFunction_, &promise, napi_tsfn_blocking);
    if (status != napi_ok) {
        LOGE(NAPI_MANAGER_TAG, "call threadsafe function failed, status=%d", status);
        (void)uvHandlerQueue.Pop();
        promise.set_value(true);
    }
    future.get();
}

void NapiManager::PostUvHandler(NapiUtils::UvHandler handler)
{
    if (std::this_thread::get_id() == mainThreadId_) {
        handler();
        return;
    }
    uvHandlerQueue.Push(handler);
    napi_acquire_threadsafe_function(threadsafeFunction_);
    (void)napi_call_threadsafe_function(threadsafeFunction_, nullptr, napi_tsfn_nonblocking);
}

NapiManager::NapiManager(napi_env env)
{
    static uint32_t threadId = 0;
    auto name = std::string("ThreadSafeUrpc") + std::to_string(threadId);
    threadId++;
    napi_create_threadsafe_function(env, nullptr, nullptr, NapiUtils::CreateStringUtf8(env, name), 0, 1, nullptr,
                                    nullptr, nullptr, ThreadSafeJsCallback, &threadsafeFunction_);
    mainThreadId_ = std::this_thread::get_id();
}

NapiManager *NapiManager::GetInstance(napi_env env)
{
    static thread_local NapiManager *instance;
    if (instance) {
        return instance;
    }
    instance = new NapiManager(env);
    return instance;
}

NapiManager::~NapiManager()
{
    napi_release_threadsafe_function(threadsafeFunction_, napi_tsfn_abort);
}

} // namespace OHOS::NetStackExt::Urpc