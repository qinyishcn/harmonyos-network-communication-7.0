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

#include "rcp/cache/persistent/folder_storage_serialization.h"

#include "rcp_native_log.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "rcp/cache/cache_errors.h"
#include "rcp/cache/operation_result.h"
#include "rcp/error.h"
#include "securec.h"

namespace OHOS::NetStackExt::Rcp::Cache::FSSerialization {

constexpr size_t RECORD_IS_USED_OFFSET = 0;
constexpr size_t RECORD_IS_USED_LENGTH = 1;

constexpr size_t RECORD_VALUE_SIZE_OFFSET = RECORD_IS_USED_OFFSET + RECORD_IS_USED_LENGTH;
constexpr size_t RECORD_VALUE_SIZE_LENGTH = 4;

constexpr size_t RECORD_KEY_SIZE_OFFSET = RECORD_VALUE_SIZE_OFFSET + RECORD_VALUE_SIZE_LENGTH;
constexpr size_t RECORD_KEY_SIZE_LENGTH = 4;

constexpr size_t RECORD_META_DATA_SIZE_OFFSET = RECORD_KEY_SIZE_OFFSET + RECORD_KEY_SIZE_LENGTH;
constexpr size_t RECORD_META_DATA_SIZE_LENGTH = 4;

constexpr size_t RECORD_IS_USED_VALUE = 1;

VoidResult CheckSizes(const Key &key, size_t valueSize, size_t metaDataSize)
{
    if (key.ToString().size() > RECORD_MAX_KEY_SIZE) {
        return VoidResult::Error(Errors::Serialization::TooLongKey(), Error::InvalidParameter);
    }
    if (valueSize > MAX_VALUE_SIZE) {
        return VoidResult::Error(Errors::Serialization::TooLongItem(), Error::InvalidParameter);
    }
    if (metaDataSize > RECORD_MAX_METADATA_SIZE) {
        return VoidResult::Error(Errors::Serialization::TooLongMetaData(), Error::InvalidParameter);
    }
    return VoidResult::Success();
}

std::vector<uint8_t> SerializeRecord(const Key &key, uint32_t valueSize, const SerializedMetaData &metaData, Details)
{
    return ToSimple(SerializeRecord(key, valueSize, metaData));
}

OperationResult<std::vector<uint8_t>> SerializeRecord(const Key &key, uint32_t valueSize,
                                                      const SerializedMetaData &metaData)
{
    using Result = OperationResult<std::vector<uint8_t>>;
    static auto errorResult = Result::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);

    auto buffer = std::vector<uint8_t>(FOLDER_STORAGE_DATA_RECORD_SIZE);
    buffer[RECORD_IS_USED_OFFSET] = RECORD_IS_USED_VALUE;
    if (memcpy_s(&buffer[RECORD_VALUE_SIZE_OFFSET], RECORD_VALUE_SIZE_LENGTH, &valueSize, RECORD_VALUE_SIZE_LENGTH) !=
        EOK) {
        return errorResult;
    }

    auto &keyValue = key.ToString();
    uint32_t keySize = keyValue.size();
    if (memcpy_s(&buffer[RECORD_KEY_SIZE_OFFSET], RECORD_KEY_SIZE_LENGTH, &keySize, RECORD_KEY_SIZE_LENGTH) != EOK) {
        return errorResult;
    }
    uint32_t metaDataSize = metaData.Size();
    if (memcpy_s(&buffer[RECORD_META_DATA_SIZE_OFFSET], RECORD_META_DATA_SIZE_LENGTH, &metaDataSize,
                 RECORD_META_DATA_SIZE_LENGTH) != EOK) {
        return errorResult;
    }
    if (metaDataSize > 0 &&
        memcpy_s(&buffer[RECORD_HEADER_SIZE], RECORD_MAX_METADATA_SIZE, metaData.Data(), metaDataSize) != EOK) {
        return errorResult;
    }
    if (memcpy_s(&buffer[RECORD_HEADER_SIZE + metaDataSize], RECORD_MAX_KEY_SIZE, keyValue.c_str(), keySize) != EOK) {
        return errorResult;
    }
    return Result::Success(buffer);
}

std::vector<DeserializedRecord> DeserializeRecords(const std::vector<uint8_t> &buffer, size_t usedBytes, Details)
{
    return ToSimple(DeserializeRecords(buffer, usedBytes));
}

OperationResult<std::vector<DeserializedRecord>> DeserializeRecords(const std::vector<uint8_t> &buffer,
                                                                    size_t usedBytes)
{
    using Result = OperationResult<std::vector<DeserializedRecord>>;

    static const auto copyError = Result::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);

    std::vector<DeserializedRecord> records;

    if ((buffer.size() % FOLDER_STORAGE_DATA_RECORD_SIZE) != 0) {
        return Result::Error(Errors::Serialization::IncorrectRecordsChunkSize(), Error::FileSystem);
    }

    size_t offset = 0;

    if (usedBytes > buffer.size()) {
        return Result::Error(Errors::Serialization::IncorrectUsedBytesSize(), Error::FileSystem);
    }

    while (offset < usedBytes) {
        records.emplace_back();
        auto &record = records.back();
        if (memcpy_s(&record.isUsed, sizeof(record.isUsed), &buffer[offset + RECORD_IS_USED_OFFSET],
                     RECORD_IS_USED_LENGTH) != EOK) {
            return copyError;
        }

        if (!record.isUsed) {
            offset += FOLDER_STORAGE_DATA_RECORD_SIZE;
            continue;
        }

        if (memcpy_s(&record.valueSize, sizeof(record.valueSize), &buffer[offset + RECORD_VALUE_SIZE_OFFSET],
                     RECORD_VALUE_SIZE_LENGTH) != EOK) {
            return copyError;
        }

        uint32_t keySize;
        if (memcpy_s(&keySize, sizeof(keySize), &buffer[offset + RECORD_KEY_SIZE_OFFSET], RECORD_KEY_SIZE_LENGTH) !=
            EOK) {
            RCP_LOGE("Failed to get key size");
            return copyError;
        }

        uint32_t metaDataSize;
        if (memcpy_s(&metaDataSize, sizeof(metaDataSize), &buffer[offset + RECORD_META_DATA_SIZE_OFFSET],
                     RECORD_META_DATA_SIZE_LENGTH) != EOK) {
            RCP_LOGE("Failed to get metadata size");
            return copyError;
        }

        if (metaDataSize > RECORD_MAX_METADATA_SIZE || keySize > RECORD_MAX_KEY_SIZE) {
            return copyError;
        }
        auto temp = buffer.data() + offset + RECORD_HEADER_SIZE;
        record.metaData = {temp, temp + metaDataSize};

        temp += metaDataSize;
        record.key = {temp, temp + keySize};
        offset += FOLDER_STORAGE_DATA_RECORD_SIZE;
    }

    return Result::Success(records);
}

} // namespace OHOS::NetStackExt::Rcp::Cache::FSSerialization
