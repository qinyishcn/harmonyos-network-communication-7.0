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

#include "rcp/cache/persistent/cache.h"

#include "rcp/cache/persistent/folder_storage.h"
#include "rcp/cache/persistent/hybrid_cache.h"
#include "rcp/cache/persistent/lru_memory_cache.h"
#include "rcp/cache/persistent/write_through_storage.h"

namespace OHOS::NetStackExt::Rcp::Cache {

constexpr size_t MEMORY_CACHE_DEFAULT_MAX_SIZE = 10 * 1024 * 1024;
constexpr size_t PERSISTENT_CACHE_DEFAULT_MAX_SIZE = 50 * 1024 * 1024;
constexpr auto DEFAULT_EXPIRATION_TIMEOUT = std::chrono::hours(1);

std::shared_ptr<Cache> Cache::Create(const CacheConfiguration &configuration)
{
    auto folderStorage =
        std::make_shared<FolderStorage>(FolderStorageConfiguration{configuration.persistent.pathToFolder});

    MemoryCacheConfiguration memoryCacheConfiguration;
    if (configuration.inMemory.has_value()) {
        memoryCacheConfiguration = configuration.inMemory.value();
    }

    if (!memoryCacheConfiguration.maxSize) {
        memoryCacheConfiguration.maxSize = MEMORY_CACHE_DEFAULT_MAX_SIZE;
    }

    auto memoryCache = std::make_shared<LRUMemoryCache>(memoryCacheConfiguration);
    auto storage = std::make_shared<WriteThroughStorage>(memoryCache, folderStorage);

    HybridCacheConfiguration hybridCacheConfiguration;
    hybridCacheConfiguration.maxItems = configuration.maxItems;
    hybridCacheConfiguration.maxSize = configuration.maxSize;

    hybridCacheConfiguration.defaultExpirationPolicy = configuration.defaultExpirationPolicy.has_value()
                                                           ? configuration.defaultExpirationPolicy.value()
                                                           : ExpirationPolicy::Relative(DEFAULT_EXPIRATION_TIMEOUT);

    if (hybridCacheConfiguration.maxSize == 0) {
        hybridCacheConfiguration.maxSize = PERSISTENT_CACHE_DEFAULT_MAX_SIZE;
    }
    return std::make_shared<HybridCache>(storage, hybridCacheConfiguration);
}

std::shared_ptr<CacheValue> FromString(const std::string &source)
{
    return std::make_shared<CacheValue>(source.begin(), source.end());
}

std::string ToString(const std::shared_ptr<CacheValue> &source)
{
    return {source->begin(), source->end()};
}

std::string ToString(const CacheValue &source)
{
    return {source.begin(), source.end()};
}

} // namespace OHOS::NetStackExt::Rcp::Cache