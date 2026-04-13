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

#include "rcp/cache/persistent/hybrid_cache.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <sys/stat.h>
#include <utility>
#include <vector>

#include "rcp_native_log.h"
#include "rcp/error.h"
#include "securec.h"

#include "rcp/cache/cache_errors.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/persistent_storage.h"

namespace OHOS::NetStackExt::Rcp::Cache {

HybridCache::HybridCache(std::shared_ptr<PersistentStorage> storage, const HybridCacheConfiguration &configuration)
    : HybridCache(std::move(storage), configuration, std::chrono::system_clock::now)
{
}

HybridCache::HybridCache(std::shared_ptr<PersistentStorage> storage, const HybridCacheConfiguration &configuration,
                         Now now)
    : storage_(std::move(storage)),
      maxItems_(configuration.maxItems.value_or(0)),
      maxSize_(configuration.maxSize.value_or(0)),
      defaultExpirationPolicy_(configuration.defaultExpirationPolicy),
      now_(std::move(now))
{
}

HybridCache::~HybridCache()
{
    RCP_LOGD("[HC]~");
    Close();
}

VoidResult HybridCache::Set(const Key &key, const std::shared_ptr<CacheValue> &value)
{
    return Set(key, value, defaultExpirationPolicy_);
}

VoidResult HybridCache::Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                            const ExpirationPolicy &expirationPolicy)
{
    if (!value) {
        return VoidResult::Error(Errors::Cache::NoValue(), Error::InvalidParameter);
    }

    if (auto initResult = Init(); !initResult) {
        return initResult;
    }

    Remove(key);

    if ((expirationPolicy.kind == ExpirationPolicy::Kind::Absolute && !expirationPolicy.absolute.has_value()) ||
        (expirationPolicy.kind == ExpirationPolicy::Kind::Relative && !expirationPolicy.relative.has_value()) ||
        (expirationPolicy.kind == ExpirationPolicy::Kind::Sliding && !expirationPolicy.sliding.has_value())) {
        return VoidResult::Error(Errors::Cache::ExpirationPolicy(), Error::InvalidParameter);
    }

    if (maxSize_ > 0 && value->size() > maxSize_) {
        return VoidResult::Error(Errors::Cache::TooLongItem(), Error::InvalidParameter);
    }

    FreeSpaceForNewItem(key, value->size());

    MetaData metaData(value->size(), ++currentPriority_);

    if (expirationPolicy.kind == ExpirationPolicy::Kind::Absolute) {
        metaData.expiredAt = expirationPolicy.absolute;
    } else if (expirationPolicy.kind == ExpirationPolicy::Kind::Relative) {
        metaData.expiredAt = now_() + expirationPolicy.relative.value();
        metaData.relative = expirationPolicy.relative;
    } else if (expirationPolicy.kind == ExpirationPolicy::Kind::Sliding) {
        metaData.expiredAt = now_() + expirationPolicy.sliding.value();
        metaData.sliding = expirationPolicy.sliding;
    }

    auto serialized = metaData.Serialize();
    if (!serialized) {
        return VoidResult::Error(serialized);
    }
    if (auto setResult = storage_->Set(key, value, serialized.Value()); !setResult) {
        return setResult;
    }

    if (expirationPolicy.kind == ExpirationPolicy::Kind::Never) {
        neverExpiredRecordPriorities_.insert_or_assign(metaData.GetPriority(), key);
    } else {
        expiredRecordPriorities_.insert_or_assign(metaData.GetPriority(), key);
    }

    keyToMetaData_.insert_or_assign(key, metaData);
    return VoidResult::Success();
}

void HybridCache::FreeSpaceForNewItem(const Key &key, size_t size)
{
    if (maxItems_ > 0 && keyToMetaData_.size() == maxItems_) {
        RemoveLRUValue();
    }

    if (maxSize_ == 0) {
        return;
    }

    auto newFootprintSize = storage_->GetValuesSize() + size;
    while (newFootprintSize > maxSize_) {
        RCP_LOGD("[HC] Going to remove. Predicted size %{public}zu", newFootprintSize);
        RemoveLRUValue();
        newFootprintSize = storage_->GetValuesSize() + size;
    }
}

OperationResult<CacheState> HybridCache::GetState()
{
    if (auto initResult = Init(); !initResult) {
        return OperationResult<CacheState>::Error(initResult);
    }
    return OperationResult<CacheState>::Success(
        {keyToMetaData_.size(), hitCount_, storage_->GetValuesSize(), storage_->GetStateDetails()});
}

CacheState HybridCache::GetState(Details)
{
    return ToSimple(GetState());
}

Cache::GetResult HybridCache::Get(const Key &key)
{
    if (auto initResult = Init(); !initResult) {
        return GetResult::Error(initResult);
    }

    auto search = keyToMetaData_.find(key);
    if (search == keyToMetaData_.end()) {
        return GetResult::Success(nullptr);
    }

    auto &metaData = search->second;
    auto now = now_();
    if (metaData.expiredAt) {
        if (now >= metaData.expiredAt.value()) {
            Remove(key);
            return GetResult::Success(nullptr);
        }
    }

    auto result = storage_->Get(key);
    if (!result) {
        Remove(key);
        return GetResult::Error(result);
    }

    if (metaData.expiredAt) {
        expiredRecordPriorities_.erase(metaData.GetPriority());
        if (metaData.sliding) {
            metaData.expiredAt = now + metaData.sliding.value();
        }
        metaData.SetRelativePriority(++currentPriority_);
        expiredRecordPriorities_.insert_or_assign(metaData.GetPriority(), key);
    } else {
        neverExpiredRecordPriorities_.erase(metaData.GetPriority());
        metaData.SetRelativePriority(++currentPriority_);
        neverExpiredRecordPriorities_.insert_or_assign(metaData.GetPriority(), key);
    }

    hitCount_++;

    const auto &record = result.Value();

    if (!metaData.expiredAt) {
        return GetResult::Success(std::make_shared<CacheRecord>(CacheRecord{key, record, ExpirationPolicy::Never()}));
    }

    if (metaData.sliding) {
        return GetResult::Success(std::make_shared<CacheRecord>(
            CacheRecord{key, record, ExpirationPolicy::Sliding(metaData.sliding.value())}));
    }

    if (metaData.relative) {
        return GetResult::Success(std::make_shared<CacheRecord>(
            CacheRecord{key, record, ExpirationPolicy::Relative(metaData.relative.value())}));
    }

    return GetResult::Success(std::make_shared<CacheRecord>(
        CacheRecord{key, record, ExpirationPolicy::Absolute(metaData.expiredAt.value())}));
}

std::shared_ptr<CacheRecord> HybridCache::Get(const Key &key, Details)
{
    return ToSimple(Get(key));
}

BoolResult HybridCache::Remove(const Key &key)
{
    if (auto initResult = Init(); !initResult) {
        return BoolResult::Error(initResult);
    }

    const auto search = keyToMetaData_.find(key);
    if (search == keyToMetaData_.end()) {
        RCP_LOGD("[HC] No key");
        return BoolResult::Success(false);
    }
    const auto &metaData = search->second;
    if (metaData.expiredAt) {
        expiredRecordPriorities_.erase(metaData.GetPriority());
    } else {
        neverExpiredRecordPriorities_.erase(metaData.GetPriority());
    }
    keyToMetaData_.erase(search);
    storage_->Remove(key);
    return BoolResult::Success(true);
}

OperationResult<std::vector<Key>> HybridCache::GetKeys()
{
    using Result = OperationResult<std::vector<Key>>;
    if (auto initResult = Init(); !initResult) {
        return Result::Error(initResult);
    }

    std::vector<Key> keys(keyToMetaData_.size());
    std::transform(keyToMetaData_.begin(), keyToMetaData_.end(), keys.begin(),
                   [](decltype(*keyToMetaData_.begin()) keyValue) { return keyValue.first; });

    return Result::Success(keys);
}

VoidResult HybridCache::Clear()
{
    if (auto initResult = Init(); !initResult) {
        return initResult;
    }
    storage_->Clear();
    ClearState();
    return VoidResult::Success();
}

void HybridCache::Close()
{
    storage_->Close();
    ClearState();
}

void HybridCache::ClearState()
{
    keyToMetaData_.clear();
    expiredRecordPriorities_.clear();
    neverExpiredRecordPriorities_.clear();
    hitCount_ = 0;
}

void HybridCache::RemoveLRUValue()
{
    Key keyToRemove;
    if (!expiredRecordPriorities_.empty()) {
        keyToRemove = expiredRecordPriorities_.begin()->second;
    } else {
        keyToRemove = neverExpiredRecordPriorities_.begin()->second;
    }

    Remove(keyToRemove);
}

VoidResult HybridCache::Init()
{
    if (isInitialized_) {
        return VoidResult::Success();
    }

    auto storageInitResult = storage_->Init();
    isInitialized_ = storageInitResult.isOk;
    if (!isInitialized_) {
        return VoidResult::Error(storageInitResult);
    }

    auto &restoredState = storageInitResult.Value();

    for (const auto &restoredRecord : *restoredState) {
        MetaData metaData(restoredRecord.valueSize, 0);
        if (auto updateResult = metaData.Update(restoredRecord.metaData); !updateResult) {
            return updateResult;
        }
        keyToMetaData_.insert_or_assign(restoredRecord.key, metaData);
    }

    return VoidResult::Success();
}

OperationResult<SerializedMetaData> HybridCache::MetaData::Serialize() const
{
    using Result = OperationResult<SerializedMetaData>;
    static auto copyError = Result::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);

    if (!expiredAt) {
        return Result::Success({});
    }

    EXPIRED_AT_COUNT expiredAtTSECount = expiredAt.value().time_since_epoch().count();
    SLIDING_COUNT slidingCount = -1;
    if (sliding) {
        slidingCount = sliding.value().count();
    }
    RELATIVE_COUNT relativeCount = -1;
    if (relative) {
        relativeCount = relative.value().count();
    }

    std::vector<uint8_t> buffer(SERIALIZED_SIZE);

    auto dest = &buffer[0];
    if (memcpy_s(dest, sizeof(expiredAtTSECount), &expiredAtTSECount, sizeof(expiredAtTSECount)) != EOK) {
        return copyError;
    }
    dest += sizeof(expiredAtTSECount);
    if (memcpy_s(dest, sizeof(slidingCount), &slidingCount, sizeof(slidingCount)) != EOK) {
        return copyError;
    }
    dest += sizeof(slidingCount);
    if (memcpy_s(dest, sizeof(relativeCount), &relativeCount, sizeof(relativeCount)) != EOK) {
        return copyError;
    }
    return Result::Success(SerializedMetaData(buffer));
}

VoidResult HybridCache::MetaData::Update(const SerializedMetaData &serialized)
{
    static auto copyError = VoidResult::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);
    if (serialized.Size() != SERIALIZED_SIZE) {
        return VoidResult::Success();
    }

    EXPIRED_AT_COUNT expiredAtTSECount;
    auto src = serialized.Data();
    if (memcpy_s(&expiredAtTSECount, sizeof(expiredAtTSECount), src, sizeof(expiredAtTSECount)) != EOK) {
        return copyError;
    }

    decltype(expiredAt.value().time_since_epoch()) tse(expiredAtTSECount);
    decltype(std::chrono::system_clock::now()) expiredAtValue(tse);
    expiredAt = expiredAtValue;

    SLIDING_COUNT slidingCount;
    src += sizeof(EXPIRED_AT_COUNT);
    if (memcpy_s(&slidingCount, sizeof(slidingCount), src, sizeof(slidingCount)) != EOK) {
        return copyError;
    }
    if (slidingCount > 0) {
        sliding = std::chrono::milliseconds(slidingCount);
    }

    RELATIVE_COUNT relativeCount;
    src += sizeof(SLIDING_COUNT);
    if (memcpy_s(&relativeCount, sizeof(relativeCount), src, sizeof(relativeCount)) != EOK) {
        return copyError;
    }
    if (relativeCount > 0) {
        relative = std::chrono::milliseconds(relativeCount);
    }
    return VoidResult::Success();
}

HybridCache::uint128_t HybridCache::MetaData::GetPriority() const
{
    static constexpr int BITS_IN_64BIT_LONG_VALUE = 64;
    if (!expiredAt.has_value()) {
#ifdef __SIZEOF_INT128__
        return priority_;
#else
        uint128_t result;
        result.high = 0;
        result.low = priority_;
        return result;
#endif
    }

#ifdef __SIZEOF_INT128__
    return static_cast<uint128_t>(expiredAt.value().time_since_epoch().count()) << BITS_IN_64BIT_LONG_VALUE | priority_;
#else
    uint128_t result;
    uint64_t expired_count = expiredAt.value().time_since_epoch().count();

    result.high = expired_count;
    result.low = priority_;

    return result;
#endif
}
} // namespace OHOS::NetStackExt::Rcp::Cache
