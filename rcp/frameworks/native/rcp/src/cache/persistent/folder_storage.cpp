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

#include "rcp/cache/persistent/folder_storage.h"
#include "rcp/cache/persistent/folder_storage_serialization.h"
#include "rcp/cache/persistent/file_system.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/cache/persistent/read_write_binary_file.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "rcp_native_log.h"
#include "rcp/error.h"

namespace OHOS::NetStackExt::Rcp::Cache {

constexpr const char *ITEM_DATA_FILE_EXTENSION = ".idb";
constexpr const char *METADATA_FILE = "metadata";

constexpr size_t VERSION_OFFSET = 0;
constexpr size_t METADATA_OFFSET = 1;

FolderStorage::FolderStorage(const FolderStorageConfiguration &configuration)
    : OHOS::NetStackExt::Rcp::Cache::FolderStorage(configuration, FileSystem::GetFacade())
{
}

FolderStorage::FolderStorage(const FolderStorageConfiguration &configuration, FileSystem &fileSystem)
    : pathToFolder_(configuration.pathToFolder), fileSystem_(fileSystem)
{
}

FolderStorage::~FolderStorage()
{
    Close();
}

static inline VoidResult CreateNotInitializedError()
{
    return VoidResult::Error("not initialized", Error::InvalidParameter);
}

VoidResult FolderStorage::Set(const Key &key, const std::shared_ptr<CacheValue> &value,
                              const SerializedMetaData &metaData)
{
    if (!isInitialized_) {
        return CreateNotInitializedError();
    }

    if (auto checkResult = FSSerialization::CheckSizes(key, value->size(), metaData.Size()); !checkResult) {
        return checkResult;
    }

    auto recordAndIndexSearch = keyToRecord_.find(key);

    auto append = recordAndIndexSearch == keyToRecord_.end();
    std::shared_ptr<RecordWithIndex> recordWithIndex = append ? GetKeyRecord() : recordAndIndexSearch->second;
    if (append) {
        recordWithIndex->record.isUsed = true;
    } else {
        valuesSize_ -= recordAndIndexSearch->second->record.valueSize;
    }
    recordWithIndex->record.valueSize = value->size();
    valuesSize_ += value->size();

    if (!value->empty()) {
        if (auto writeResult = fileSystem_.WriteToFile(GetPath(recordWithIndex->index), *value); !writeResult) {
            recordWithIndex->record.isUsed = false;
            valuesSize_ -= value->size();
            return writeResult;
        }
    }

    auto serialized = FSSerialization::SerializeRecord(key, value->size(), metaData);
    if (!serialized) {
        return VoidResult::Error(serialized);
    }
    if (auto writeResult = recordsFile_->Write(serialized.Value(),
                                               METADATA_OFFSET + recordWithIndex->index *
                                                                     FSSerialization::FOLDER_STORAGE_DATA_RECORD_SIZE);
        !writeResult) {
        recordWithIndex->record.isUsed = false;
        valuesSize_ -= value->size();
        return writeResult;
    }
    recordsFile_->Flush();

    keyToRecord_.insert_or_assign(key, recordWithIndex);

    return VoidResult::Success();
}

PersistentStorage::GetResult FolderStorage::Get(const Key &key)
{
    if (!isInitialized_) {
        return GetResult::Error(CreateNotInitializedError());
    }

    auto recordAndIndexSearch = keyToRecord_.find(key);
    if (recordAndIndexSearch == keyToRecord_.end()) {
        return GetResult::Success(nullptr);
    }

    if (recordAndIndexSearch->second->record.valueSize == 0) {
        return GetResult::Success(std::make_shared<CacheValue>(0));
    }

    auto value = std::make_shared<CacheValue>(recordAndIndexSearch->second->record.valueSize + 1);
    const auto file = GetPath(recordAndIndexSearch->second->index);
    auto readFromDisk = fileSystem_.ReadFromFile(file, *value);
    if (readFromDisk == value->size() - 1) {
        value->pop_back();
        return GetResult::Success(value);
    }

    return GetResult::Error(Errors::FolderStorage::CorruptedFile(file), Error::FileSystem);
}

std::shared_ptr<CacheValue> FolderStorage::Get(const Key &key, Details)
{
    return ToSimple(Get(key));
}

size_t FolderStorage::GetValuesSize() const
{
    return valuesSize_;
}

std::shared_ptr<FolderStorage::RecordWithIndex> FolderStorage::GetKeyRecord()
{
    if (freeRecords_.empty()) {
        auto target = std::make_shared<RecordWithIndex>();
        target->index = records_.size();
        records_.push_back(target);
        return target;
    }

    auto target = *freeRecords_.rbegin();
    freeRecords_.pop_back();
    return target;
}

std::filesystem::path FolderStorage::GetPath(size_t recordNumber) const
{
    return pathToFolder_ / (std::to_string(recordNumber) + ITEM_DATA_FILE_EXTENSION);
}

StorageInitResult FolderStorage::Init()
{
    if (isInitialized_) {
        return StorageInitResult::Success(std::make_shared<std::vector<KeyAndMetaData>>());
    }
    auto initResult = InitInternal();
    isInitialized_ = initResult.isOk;
    return initResult;
}

StorageInitResult FolderStorage::InitInternal()
{
    if (isInitialized_) {
        Close();
    }

    if (auto createResult = fileSystem_.CreateDirectory(pathToFolder_); !createResult) {
        return StorageInitResult::Error(Errors::FolderStorage::CreateFolder(createResult.errorMessage),
                                        Error::FileSystem);
    }

    auto pathToMetData = std::filesystem::absolute(pathToFolder_) / std::filesystem::path(METADATA_FILE);
    recordsFile_ = std::make_shared<ReadWriteBinaryFile>(pathToMetData);
    if (!recordsFile_->LastOpertationResult()) {
        return StorageInitResult::Error(
            Errors::FolderStorage::CreateMetadata(recordsFile_->LastOpertationResult().errorMessage),
            Error::FileSystem);
    }

    uint8_t version;
    auto readResult = recordsFile_->Read(version, VERSION_OFFSET);
    if (!readResult || readResult.Value() == 0 || version != FolderStorage::VERSION) {
        if (auto initResult = InitRecordsFile(); initResult) {
            return StorageInitResult::Success(std::make_shared<std::vector<KeyAndMetaData>>());
        } else {
            return StorageInitResult::Error(Errors::FolderStorage::InitMetadata(initResult.errorMessage),
                                            Error::FileSystem);
        }
    }

    return ReadRecords();
}

VoidResult FolderStorage::InitRecordsFile()
{
    if (auto truncateResult = recordsFile_->Truncate(METADATA_OFFSET); !truncateResult) {
        return truncateResult;
    }
    if (auto writeResult = recordsFile_->Write(FolderStorage::VERSION, VERSION_OFFSET); !writeResult) {
        return writeResult;
    }
    recordsFile_->Flush();
    return VoidResult::Success();
}

StorageInitResult FolderStorage::ReadRecords()
{
    static constexpr int RECORDS_TO_READ_AT_ONCE = 50;
    size_t fileOffset = METADATA_OFFSET;
    std::vector<uint8_t> buffer(FSSerialization::FOLDER_STORAGE_DATA_RECORD_SIZE * RECORDS_TO_READ_AT_ONCE);
    auto keysAndMetaData = std::make_shared<std::vector<KeyAndMetaData>>();
    while (true) {
        auto readResult = recordsFile_->Read(buffer, fileOffset);
        if (!readResult || (readResult.Value() % FSSerialization::FOLDER_STORAGE_DATA_RECORD_SIZE != 0)) {
            RCP_LOGE("[FST] Metadata corrupted");
            auto initResult = InitRecordsFile();
            CleanupState();
            if (initResult) {
                return StorageInitResult::Success(std::make_shared<std::vector<KeyAndMetaData>>());
            }
            return StorageInitResult::Error(Errors::FolderStorage::InitMetadata(initResult.errorMessage),
                                            Error::FileSystem);
        }

        fileOffset += readResult.Value();
        auto deserializationResult = FSSerialization::DeserializeRecords(buffer, readResult.Value());
        if (!deserializationResult) {
            return StorageInitResult::Error(Errors::FolderStorage::InitMetadata(deserializationResult.errorMessage),
                                            Error::FileSystem);
        }
        auto records = deserializationResult.Value();
        if (records.empty()) {
            break;
        }

        for (const auto &record : records) {
            auto target = std::make_shared<RecordWithIndex>();
            target->index = records_.size();
            target->record.isUsed = record.isUsed;
            if (record.isUsed) {
                target->record.valueSize = record.valueSize;
                valuesSize_ += record.valueSize;
                keyToRecord_.insert_or_assign(record.key, target);
                keysAndMetaData->push_back({record.key, record.metaData, record.valueSize});
            } else {
                freeRecords_.push_back(target);
            }

            records_.push_back(target);
        }
    }
    RCP_LOGD("[FST] Read %{public}zu records, free of them %{public}zu", records_.size(), freeRecords_.size());
    return StorageInitResult::Success(keysAndMetaData);
}

void FolderStorage::Close()
{
    if (!isInitialized_) {
        return;
    }

    recordsFile_->Close();
    CleanupState();
    isInitialized_ = false;
}

void FolderStorage::CleanupState()
{
    keyToRecord_.clear();
    freeRecords_.clear();
    records_.clear();
    valuesSize_ = 0;
}

bool FolderStorage::Remove(const Key &key)
{
    if (!isInitialized_) {
        return false;
    }

    auto recordAndIndexSearch = keyToRecord_.find(key);
    if (recordAndIndexSearch == keyToRecord_.end()) {
        return false;
    }

    auto recordAndIndex = recordAndIndexSearch->second;
    keyToRecord_.erase(recordAndIndexSearch);

    this->valuesSize_ -= recordAndIndex->record.valueSize;

    recordAndIndex->record.isUsed = false;

    freeRecords_.push_back(recordAndIndex);

    if (auto markResult = MarkRecordAsFree(recordAndIndex->index); !markResult) {
        return false;
    }

    if (!fileSystem_.DeleteFile(GetPath(recordAndIndex->index))) {
        return false;
    }
    return true;
}

VoidResult FolderStorage::MarkRecordAsFree(size_t recordIndex)
{
    if (auto writeResult =
            recordsFile_->Write(0, METADATA_OFFSET + FSSerialization::FOLDER_STORAGE_DATA_RECORD_SIZE * recordIndex);
        !writeResult) {
        return VoidResult::Error(Errors::FolderStorage::MarkAsFree(recordIndex, writeResult.errorMessage),
                                 Error::FileSystem);
    }
    recordsFile_->Flush();
    return VoidResult::Success();
}

void FolderStorage::Clear()
{
    for (const auto &recordAndIndex : keyToRecord_) {
        const auto name = GetPath(recordAndIndex.second->index);
        if (!fileSystem_.DeleteFile(name)) {
            RCP_LOGE("[FST] Failed to delete");
        }
    }

    CleanupState();
    recordsFile_->Truncate(METADATA_OFFSET);
    // remove all data files
}

} // namespace OHOS::NetStackExt::Rcp::Cache
