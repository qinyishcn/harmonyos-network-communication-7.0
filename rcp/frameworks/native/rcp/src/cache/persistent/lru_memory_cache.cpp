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

#include "rcp/cache/persistent/lru_memory_cache.h"

namespace OHOS::NetStackExt::Rcp::Cache {

LRUMemoryCache::LRUMemoryCache(const MemoryCacheConfiguration &configuration)
    : maxItems_(configuration.maxItems.value_or(0)), maxSize_(configuration.maxSize.value_or(0))
{
}

bool LRUMemoryCache::Set(const Key &key, const std::shared_ptr<CacheValue> &value)
{
    Remove(key);
    if (maxItems_ > 0 && storage_.size() == maxItems_) {
        RemoveLRUValue();
    }
    if (maxSize_ > 0 && value->size() > maxSize_) {
        return false;
    }
    if (maxSize_ > 0) {
        auto newFootprintSize = footprintSize_ + value->size();
        while (newFootprintSize > maxSize_) {
            RemoveLRUValue();
            newFootprintSize = footprintSize_ + value->size();
        }
    }

    storage_.insert_or_assign(key, Item{value, ++currentPriority_});
    itemPriorities_.insert_or_assign(currentPriority_, key);
    footprintSize_ += value->size();
    return true;
}

CacheState LRUMemoryCache::GetState() const
{
    return {storage_.size(), 0, footprintSize_, ""};
}

std::shared_ptr<CacheValue> LRUMemoryCache::Get(const Key &key)
{
    auto search = storage_.find(key);
    if (search == storage_.end()) {
        return nullptr;
    }
    itemPriorities_.erase(search->second.priority);
    search->second.priority = ++currentPriority_;
    itemPriorities_.insert_or_assign(currentPriority_, key);

    return search->second.value;
}

bool LRUMemoryCache::Remove(const Key &key)
{
    auto search = storage_.find(key);
    if (search == storage_.end()) {
        return false;
    }

    footprintSize_ -= search->second.value->size();
    itemPriorities_.erase(search->second.priority);
    storage_.erase(search);
    return true;
}

void LRUMemoryCache::Clear()
{
    itemPriorities_.clear();
    storage_.clear();
    footprintSize_ = 0;
}

void LRUMemoryCache::RemoveLRUValue()
{
    auto const keyToRemove = itemPriorities_.begin()->second;
    Remove(keyToRemove);
}

} // namespace OHOS::NetStackExt::Rcp::Cache