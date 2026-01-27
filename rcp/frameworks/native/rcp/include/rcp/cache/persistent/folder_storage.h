/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_FOLDER_STORAGE_H
#define REMOTE_COMMUNICATION_FOLDER_STORAGE_H

#include "rcp/cache/persistent/persistent_storage.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <sys/types.h>
#include <unordered_map>
#include <vector>

namespace OHOS::NetStackExt::Rcp::Cache {

struct FolderStorageConfiguration {
    std::filesystem::path pathToFolder;
};

class FileSystem;
class ReadWriteBinaryFile;

class FolderStorage : public PersistentStorage {
public:
    explicit FolderStorage(const FolderStorageConfiguration &configuration);
    FolderStorage(const FolderStorageConfiguration &configuration, FileSystem &fileSystem);

    FolderStorage(const FolderStorage &) = delete;
    FolderStorage &operator=(const FolderStorage &) = delete;
    FolderStorage(FolderStorage &&) = delete;
    FolderStorage &operator=(FolderStorage &&) = delete;
    ~FolderStorage() override;

    StorageInitResult Init() override;
    VoidResult Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                   const SerializedMetaData &metaData) override;
    GetResult Get(const Key &key) override;
    std::shared_ptr<CacheValue> Get(const Key &key, Details) override;

    size_t GetValuesSize() const override;
    bool Remove(const Key &key) override;
    void Clear() override;
    void Close() override;

    static constexpr int VERSION = 1;

private:
    struct Record {
        bool isUsed = false;
        size_t valueSize = 0;
    };

    struct RecordWithIndex {
        Record record;
        size_t index = 0;
    };

    std::shared_ptr<RecordWithIndex> GetKeyRecord();
    std::filesystem::path GetPath(size_t recordNumber) const;
    StorageInitResult InitInternal();
    StorageInitResult ReadRecords();
    VoidResult InitRecordsFile();
    VoidResult MarkRecordAsFree(size_t recordIndex);
    void CleanupState();

    std::filesystem::path pathToFolder_;
    FileSystem &fileSystem_;

    bool isInitialized_ = false;

    std::unordered_map<Key, std::shared_ptr<RecordWithIndex>, KeyHash> keyToRecord_;
    std::vector<std::shared_ptr<RecordWithIndex>> freeRecords_;
    std::vector<std::shared_ptr<RecordWithIndex>> records_;
    size_t valuesSize_ = 0;

    std::shared_ptr<ReadWriteBinaryFile> recordsFile_;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_FOLDER_STORAGE_H
