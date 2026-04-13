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

#ifndef REMOTE_COMMUNICATION_SENDABLE_PARSER_H
#define REMOTE_COMMUNICATION_SENDABLE_PARSER_H

#include "napi_utils.h"

namespace OHOS::NetStackExt::Rcp {
class SendableParser {
public:
    static napi_value ResponseConvertSendable(napi_env env, napi_value responseNapi);
private:
    static napi_value MakeUrlSendable(napi_env env, napi_value arg);
    static napi_value MakeBodySendable(napi_env env, napi_value arg);
    static napi_value MakeTimeInfoSendable(napi_env env, napi_value arg);
    static napi_value MakeDownloadedToSendable(napi_env env, napi_value arg);
    static bool IsDebugInfoArrayValid(napi_env env, napi_value debugInfoNapi, int index);
    static napi_value MakeDebugInfoSendable(napi_env env, napi_value arg);
    static napi_value CreateCookiesArray(napi_env env, int32_t length, napi_value cookiesNapi);
    static napi_value CreateCookieAttributes(napi_env env, napi_value element);
    static napi_value MakeCookiesSendable(napi_env env, napi_value arg);
    static napi_value MakeHeadersSendable(napi_env env, napi_value arg);
    static napi_value MakeCacheInfoSendable(napi_env env, napi_value arg);
};
}
#endif //REMOTE_COMMUNICATION_SENDABLE_PARSER_H
