/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_FETCH_CONTEXT_H */
