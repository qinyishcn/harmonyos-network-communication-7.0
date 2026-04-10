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

#ifndef REMOTE_COMMUNICATION_LRU_MEMORY_CACHE_H
#define REMOTE_COMMUNICATION_LRU_MEMORY_CACHE_H

#include "rcp/cache/persistent/memory_cache.h"
#include "rcp/cache/persistent/configuration.h"

#include <map>
#include <unordered_map>

namespace OHOS::NetStackExt::Rcp::Cache {

class LRUMemoryCache : public MemoryCache {
public:
    explicit LRUMemoryCache(const MemoryCacheConfiguration &);
    LRUMemoryCache(const LRUMemoryCache &) = delete;
    LRUMemoryCache &operator=(const LRUMemoryCache &) = delete;
    LRUMemoryCache(LRUMemoryCache &&) = delete;
    LRUMemoryCache &operator=(LRUMemoryCache &&) = delete;

    bool Set(const Key &key, const std::shared_ptr<CacheValue> &value) override;
    std::shared_ptr<CacheValue> Get(const Key &key) override;
    bool Remove(const Key &key) override;
    CacheState GetState() const override;
    void Clear() override;

private:
    struct Item {
        std::shared_ptr<CacheValue> value;
        uint64_t priority;
    };

    void RemoveLRUValue();

    size_t maxItems_;
    size_t maxSize_;

    uint64_t currentPriority_ = 0;
    uint64_t footprintSize_ = 0;
    std::unordered_map<Key, Item, KeyHash> storage_;
    std::map<uint64_t, Key> itemPriorities_;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_LRU_MEMORY_CACHE_H
