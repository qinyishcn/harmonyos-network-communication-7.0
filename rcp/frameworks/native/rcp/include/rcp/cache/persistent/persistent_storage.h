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

#ifndef REMOTE_COMMUNICATION_CACHE_INTERNALS_H
#define REMOTE_COMMUNICATION_CACHE_INTERNALS_H

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/serialized_metadata.h"
#include "rcp/cache/persistent/value.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct KeyAndMetaData {
    Key key;
    SerializedMetaData metaData;
    size_t valueSize = 0;
};

using StorageInitResult = OperationResult<std::shared_ptr<std::vector<KeyAndMetaData>>>;

class PersistentStorage {
public:
    using GetResult = OperationResult<std::shared_ptr<CacheValue>>;
    virtual StorageInitResult Init() = 0;
    virtual VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                           const SerializedMetaData &metaData) = 0;

    virtual GetResult Get(const Key &key) = 0;
    virtual std::shared_ptr<CacheValue> Get(const Key &key, Details) = 0;

    [[nodiscard]] virtual size_t GetValuesSize() const = 0;
    [[nodiscard]] virtual std::string GetStateDetails() const
    {
        return "";
    }
    virtual bool Remove(const Key &key) = 0;
    virtual void Clear() = 0;
    virtual void Close() = 0;
    virtual ~PersistentStorage() = default;
};
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_INTERNALS_H
