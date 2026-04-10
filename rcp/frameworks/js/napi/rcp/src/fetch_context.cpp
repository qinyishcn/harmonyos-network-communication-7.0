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
