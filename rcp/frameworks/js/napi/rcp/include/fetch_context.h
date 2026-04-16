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

#ifndef REMOTE_COMMUNICATION_FETCH_CONTEXT_H
#define REMOTE_COMMUNICATION_FETCH_CONTEXT_H

#include <string>

#include "rcp/request.h"
#include "rcp/session.h"
#include "napi_utils.h"

namespace OHOS::NetStackExt::Rcp {
struct FetchContextNapiParser;
struct TracingConfigurationNapiParser;
struct FormFieldFileValueNapiParser;
struct RequestContentNapiParser;
struct ExclusionsNapiParser;
struct DnsRuleNapiParser;
class NapiManager;
struct FetchContext {
    friend struct FetchContextNapiParser;
    friend struct TracingConfigurationNapiParser;
    friend struct FormFieldFileValueNapiParser;
    friend struct RequestContentNapiParser;
    friend struct ExclusionsNapiParser;
    friend struct SecurityConfigurationNapiParser;
    friend struct DnsRuleNapiParser;
    friend class NapiManager;
    friend napi_value FetchBySession(napi_env env, napi_callback_info info);
    FetchContext() = delete;
    FetchContext(napi_env paraEnv, std::shared_ptr<Request> paraRequest, napi_value promise, napi_value requestNapi,
                 const std::string &id);
    void Delete();

private:
    std::shared_ptr<Request> request;
    std::string fetchId;
    napi_env env = nullptr;
    napi_ref requestRef = nullptr;
    napi_ref promiseRef = nullptr;
    napi_deferred deferred = nullptr;
    std::vector<napi_ref> callbackRef;
#ifdef NODE_RCP
    napi_threadsafe_function threadsafe = nullptr;
#endif
};

struct PromiseCallbackParam {
    napi_env env = nullptr;
    napi_deferred deferred = nullptr;
    std::string fetchId;
    std::shared_ptr<Response> response;
    uint32_t errCode = 0;
    std::optional<ExtendResponseInfo> info = std::nullopt;
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_FETCH_CONTEXT_H */
