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

#ifndef URPC_NAPI_MANAGER_H
#define URPC_NAPI_MANAGER_H

#include "napi_parser.h"
#include "napi_utils.h"

namespace OHOS::NetStackExt::Urpc {
class NapiManager {
public:
    NapiManager() = delete;
    void InvokeUvHandler(NapiUtils::UvHandler handler);
    void PostUvHandler(NapiUtils::UvHandler handler);
    [[nodiscard]] static NapiManager *GetInstance(napi_env env);
    ~NapiManager();

private:
    explicit NapiManager(napi_env env);
    napi_threadsafe_function threadsafeFunction_ = nullptr;
    std::thread::id mainThreadId_;
};
} // namespace OHOS::NetStackExt::Urpc
#endif
