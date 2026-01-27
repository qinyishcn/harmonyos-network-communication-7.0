/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
