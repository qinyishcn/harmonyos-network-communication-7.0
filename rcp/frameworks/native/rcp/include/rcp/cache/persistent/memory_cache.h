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

#ifndef REMOTE_COMMUNICATION_MEMORY_CACHE_H
#define REMOTE_COMMUNICATION_MEMORY_CACHE_H

#include "rcp/cache/persistent/cache_state.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/value.h"

#include <memory>

namespace OHOS::NetStackExt::Rcp::Cache {

class MemoryCache {
public:
    virtual bool Set(const Key &key, const std::shared_ptr<CacheValue> &value) = 0;
    virtual std::shared_ptr<CacheValue> Get(const Key &key) = 0;
    virtual bool Remove(const Key &key) = 0;
    [[nodiscard]] virtual CacheState GetState() const = 0;
    virtual void Clear() = 0;
    virtual ~MemoryCache() = default;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_MEMORY_CACHE_H
