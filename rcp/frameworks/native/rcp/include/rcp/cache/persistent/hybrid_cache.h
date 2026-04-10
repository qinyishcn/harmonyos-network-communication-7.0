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

#ifndef REMOTE_COMMUNICATION_HYBRID_CACHE_H
#define REMOTE_COMMUNICATION_HYBRID_CACHE_H

#include <chrono>
#include <memory>
#include <map>
#include <unordered_map>

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/cache.h"
#include "rcp/cache/persistent/expiration_policy.h"
#include "rcp/cache/persistent/serialized_metadata.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct HybridCacheConfiguration {
    std::optional<size_t> maxItems;
    std::optional<size_t> maxSize;
    ExpirationPolicy defaultExpirationPolicy = ExpirationPolicy::Never();
};

class PersistentStorage;

typedef std::function<std::chrono::system_clock::time_point()> Now;

class HybridCache : public Cache {
public:
    HybridCache(std::shared_ptr<PersistentStorage> storage, const HybridCacheConfiguration &configuration);

    HybridCache(std::shared_ptr<PersistentStorage> storage, const HybridCacheConfiguration &configuration, Now now);

    VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value) override;
    VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                   const ExpirationPolicy &expirationPolicy) override;
    GetResult Get(const Key &key) override;
    std::shared_ptr<CacheRecord> Get(const Key &key, Details) override;

    OperationResult<CacheState> GetState() override;
    CacheState GetState(Details) override;

    BoolResult Remove(const Key &key) override;
    OperationResult<std::vector<Key>> GetKeys() override;
    VoidResult Clear() override;

    void Close() override;
    ~HybridCache() override;

    HybridCache(const HybridCache &) = delete;
    HybridCache &operator=(const HybridCache &) = delete;
    HybridCache(HybridCache &&) = delete;
    HybridCache &operator=(HybridCache &&) = delete;

private:
    std::shared_ptr<PersistentStorage> storage_;

    size_t maxItems_;
    size_t maxSize_;
    ExpirationPolicy defaultExpirationPolicy_;
    Now now_;

    bool isInitialized_ = false;

#ifdef __SIZEOF_INT128__
    typedef unsigned __int128 uint128_t;
#else
    struct uint128_t {
        uint64_t high;
        uint64_t low;
        
        uint128_t() : high(0), low(0) {}
        uint128_t(uint64_t h, uint64_t l) : high(h), low(l) {}
        
        bool operator==(const uint128_t& other) const {
            return high == other.high && low == other.low;
        }
        
        bool operator<(const uint128_t& other) const {
            return (high < other.high) || 
                (high == other.high && low < other.low);
        }
        
        struct Hasher {
            size_t operator()(const uint128_t& id) const {
                return std::hash<uint64_t>()(id.high) ^ 
                    (std::hash<uint64_t>()(id.low) << 1);
            }
        };
    };
#endif

    struct MetaData {
        MetaData() = default;

        MetaData(size_t valueSize, uint64_t relativePriority) : valueSize(valueSize), priority_(relativePriority) {}

        VoidResult Update(const SerializedMetaData &serialized);

        size_t valueSize = 0;
        std::optional<std::chrono::time_point<std::chrono::system_clock>> expiredAt = {};
        std::optional<std::chrono::milliseconds> sliding = {};
        std::optional<std::chrono::milliseconds> relative = {};

        [[nodiscard]] OperationResult<SerializedMetaData> Serialize() const;

        void SetRelativePriority(uint64_t priority)
        {
            priority_ = priority;
        }

        [[nodiscard]] uint128_t GetPriority() const;

    private:
        typedef decltype(expiredAt.value().time_since_epoch().count()) EXPIRED_AT_COUNT;
        typedef decltype(sliding.value().count()) SLIDING_COUNT;
        typedef decltype(relative.value().count()) RELATIVE_COUNT;
        static constexpr size_t SERIALIZED_SIZE =
            sizeof(EXPIRED_AT_COUNT) + sizeof(SLIDING_COUNT) + sizeof(RELATIVE_COUNT);

        uint64_t priority_ = 0;
    };

    std::unordered_map<Key, MetaData, KeyHash> keyToMetaData_;

    uint64_t currentPriority_ = 0;
    size_t hitCount_ = 0;

    using ExpirationOrdersMap = std::map<uint128_t, Key>;

    ExpirationOrdersMap neverExpiredRecordPriorities_;
    ExpirationOrdersMap expiredRecordPriorities_;

    VoidResult Init();
    void RemoveLRUValue();
    void ClearState();
    void FreeSpaceForNewItem(const Key &key, size_t size);
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_HYBRID_CACHE_H
