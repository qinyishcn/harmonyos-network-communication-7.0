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

#include "rcp/cache/persistent/write_through_storage.h"

#include <sys/stat.h>
#include <utility>

#include <nlohmann/json.hpp>

#include "rcp/cache/persistent/memory_cache.h"

using json = nlohmann::json;

namespace OHOS::NetStackExt::Rcp::Cache {

WriteThroughStorage::WriteThroughStorage(std::shared_ptr<MemoryCache> memoryCache,
                                         std::shared_ptr<PersistentStorage> persistentStorage)
    : memoryCache_(std::move(memoryCache)), persistentStorage_(std::move(persistentStorage))
{
}

WriteThroughStorage::~WriteThroughStorage()
{
    Close();
}

StorageInitResult WriteThroughStorage::Init()
{
    memoryCache_->Clear();
    return persistentStorage_->Init();
}

VoidResult WriteThroughStorage::Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                                    const SerializedMetaData &metaData)
{
    auto memoryCacheSetResult = memoryCache_->Set(key, value);
    auto persistentStorageSetResult = persistentStorage_->Set(key, value, metaData);
    if (!persistentStorageSetResult && memoryCacheSetResult) {
        memoryCache_->Remove(key);
        return persistentStorageSetResult;
    }
    if (!memoryCacheSetResult && persistentStorageSetResult) {
        memoryCache_->Remove(key);
    }
    return VoidResult::Success();
}

PersistentStorage::GetResult WriteThroughStorage::Get(const Key &key)
{
    auto memoryCacheSetResult = memoryCache_->Get(key);
    if (memoryCacheSetResult) {
        return GetResult::Success(memoryCacheSetResult);
    }
    auto persistentStorageResult = persistentStorage_->Get(key);
    if (persistentStorageResult) {
        memoryCache_->Set(key, persistentStorageResult.Value());
    }
    return persistentStorageResult;
}

std::shared_ptr<CacheValue> WriteThroughStorage::Get(const Key &key, Details)
{
    return ToSimple(Get(key));
}

size_t WriteThroughStorage::GetValuesSize() const
{
    return persistentStorage_->GetValuesSize();
}

std::string WriteThroughStorage::GetStateDetails() const
{
    auto inMemoryState = memoryCache_->GetState();

    json inMemoryStateJson;
    inMemoryStateJson["inMemoryCount"] = inMemoryState.count;
    inMemoryStateJson["inMemorySize"] = inMemoryState.size;

    return inMemoryStateJson.dump();
}

bool WriteThroughStorage::Remove(const Key &key)
{
    memoryCache_->Remove(key);
    return persistentStorage_->Remove(key);
}

void WriteThroughStorage::Clear()
{
    memoryCache_->Clear();
    persistentStorage_->Clear();
}

void WriteThroughStorage::Close()
{
    memoryCache_->Clear();
    persistentStorage_->Close();
}

} // namespace OHOS::NetStackExt::Rcp::Cache