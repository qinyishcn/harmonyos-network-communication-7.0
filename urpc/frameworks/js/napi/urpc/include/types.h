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

#ifndef URPC_TYPES_H
#define URPC_TYPES_H

#include "urpc.h"

namespace OHOS::NetStackExt::Urpc {
using namespace ::Urpc;

struct UrpcClient {
    Instance *instance;
    Session *session;
    std::atomic<uint32_t> refCount;
};

struct UrpcStub {
    uint32_t id;
    Stub *stub;
    std::atomic<uint32_t> refCount;
    std::atomic<bool> pendingDestroy {false};
    UrpcFunctionInfo *funcList;
    size_t funcSize;
};
} // namespace OHOS::NetStackExt::Urpc
#endif