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

#ifndef REMOTE_COMMUNICATION_WRITE_THROUGH_STORAGE_H
#define REMOTE_COMMUNICATION_WRITE_THROUGH_STORAGE_H

#include "rcp/cache/persistent/persistent_storage.h"

#include <memory>
#include <sys/types.h>

namespace OHOS::NetStackExt::Rcp::Cache {

class MemoryCache;

class WriteThroughStorage : public PersistentStorage {
public:
    WriteThroughStorage(std::shared_ptr<MemoryCache> memoryCache, std::shared_ptr<PersistentStorage> persistentStorage);

    WriteThroughStorage(const WriteThroughStorage &) = delete;
    WriteThroughStorage &operator=(const WriteThroughStorage &) = delete;
    WriteThroughStorage(WriteThroughStorage &&) = delete;
    WriteThroughStorage &operator=(WriteThroughStorage &&) = delete;
    ~WriteThroughStorage() override;

    StorageInitResult Init() override;
    VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                   const SerializedMetaData &metaData) override;
    GetResult Get(const Key &key) override;
    std::shared_ptr<CacheValue> Get(const Key &key, Details) override;

    [[nodiscard]] size_t GetValuesSize() const override;
    [[nodiscard]] std::string GetStateDetails() const override;
    bool Remove(const Key &key) override;
    void Clear() override;
    void Close() override;

private:
    std::shared_ptr<MemoryCache> memoryCache_;
    std::shared_ptr<PersistentStorage> persistentStorage_;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_WRITE_THROUGH_STORAGE_H
