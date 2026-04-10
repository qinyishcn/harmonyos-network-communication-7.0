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

#ifndef REMOTE_COMMUNICATION_NAPI_CALLBACK_PARSER_H
#define REMOTE_COMMUNICATION_NAPI_CALLBACK_PARSER_H

#include "fetch_context.h"
#include "napi_utils.h"
#include "rcp/response.h"

namespace OHOS::NetStackExt::Rcp {
// async run in async thread
OnDataReceiveExtCallback MakeOnDataReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId);
OnProgressCallback MakeOnProgressCallback(napi_env env, napi_ref ref, const std::string &fetchId);
OnHeaderReceiveCallback MakeOnHeaderReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId);
OnVoidCallback MakeOnVoidCallback(napi_env env, napi_ref ref, const std::string &fetchId);
OnTimeInfoCallback MakeOnTimeInfoCallback(napi_env env, napi_ref ref, const std::string &fetchId);
OnStatusCodeReceiveCallback MakeOnStatusCodeReceiveCallback(napi_env env, napi_ref ref, const std::string &fetchId);
// run on main thread
ExclusionFunction MakeExclusionFunction(napi_env env, napi_ref ref, const std::string &fetchId);
DynamicDnsRule MakeDynamicDnsRule(napi_env env, napi_ref ref, const std::string &fetchId);
// sync run on async thread
GetDataExtCallback MakeGetDataCallback(napi_env env, napi_ref ref, const std::string &fetchId);
ValidationCallback MakeValidationCallback(napi_env env, napi_ref ref, const std::string &fetchId);
napi_value MakeResponseHeaders(napi_env env, const std::shared_ptr<Headers> &headers);
napi_value MakeTimeInfo(napi_env env, const std::optional<TimeInfo> &timeInfo);
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_NAPI_CALLBACK_PARSER_H */
