/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
