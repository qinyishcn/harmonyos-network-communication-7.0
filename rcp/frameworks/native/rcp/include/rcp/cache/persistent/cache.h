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

#ifndef REMOTE_COMMUNICATION_CACHE_H
#define REMOTE_COMMUNICATION_CACHE_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/configuration.h"
#include "rcp/cache/persistent/cache_state.h"
#include "rcp/cache/persistent/expiration_policy.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/value.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct CacheRecord {
    Key key;
    std::shared_ptr<CacheValue> value;
    ExpirationPolicy expirationPolicy;
};

class Cache {
public:
    using GetResult = OperationResult<std::shared_ptr<CacheRecord>>;

    static std::shared_ptr<Cache> Create(const CacheConfiguration &);

    virtual VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value) = 0;
    virtual VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                           const ExpirationPolicy &expirationPolicy) = 0;
    virtual GetResult Get(const Key &key) = 0;
    virtual std::shared_ptr<CacheRecord> Get(const Key &key, Details) = 0;

    virtual OperationResult<CacheState> GetState() = 0;
    virtual CacheState GetState(Details) = 0;
    virtual BoolResult Remove(const Key &key) = 0;

    typedef std::function<bool(const Key &key)> RemovePredicate;
    virtual OperationResult<std::vector<Key>> GetKeys() = 0;
    virtual VoidResult Clear() = 0;
    virtual void Close() = 0;
    virtual ~Cache() = default;
};

std::shared_ptr<CacheValue> FromString(const std::string &source);
std::string ToString(const std::shared_ptr<CacheValue> &source);
std::string ToString(const CacheValue &source);

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_H
