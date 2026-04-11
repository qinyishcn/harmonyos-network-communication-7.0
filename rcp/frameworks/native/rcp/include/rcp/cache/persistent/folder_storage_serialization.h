/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_FOLDER_STORAGE_SERIALIZATION_H
#define REMOTE_COMMUNICATION_FOLDER_STORAGE_SERIALIZATION_H

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/serialized_metadata.h"

#include <cstddef>
#include <cstdint>
#include <dirent.h>
#include <sys/types.h>
#include <vector>

namespace OHOS::NetStackExt::Rcp::Cache::FSSerialization {

constexpr size_t RECORD_MAX_KEY_SIZE = 2048;
constexpr size_t MAX_VALUE_SIZE = 1 * 1024 * 1024 * 1024;
constexpr size_t RECORD_MAX_METADATA_SIZE = 48;
constexpr size_t RECORD_HEADER_SIZE = 16;
constexpr size_t FOLDER_STORAGE_DATA_RECORD_SIZE = RECORD_MAX_KEY_SIZE + RECORD_MAX_METADATA_SIZE + RECORD_HEADER_SIZE;

struct DeserializedRecord {
    bool isUsed = false;
    uint32_t valueSize = 0;
    SerializedMetaData metaData;
    Key key;
};

VoidResult CheckSizes(const Key &key, size_t valueSize, size_t metaDataSize);
OperationResult<std::vector<uint8_t>> SerializeRecord(const Key &key, uint32_t valueSize,
                                                      const SerializedMetaData &metaData);
std::vector<uint8_t> SerializeRecord(const Key &key, uint32_t valueSize, const SerializedMetaData &metaData, Details);

OperationResult<std::vector<DeserializedRecord>> DeserializeRecords(const std::vector<uint8_t> &buffer,
                                                                    size_t usedBytes);
std::vector<DeserializedRecord> DeserializeRecords(const std::vector<uint8_t> &buffer, size_t usedBytes, Details);
} // namespace OHOS::NetStackExt::Rcp::Cache::FSSerialization

#endif // REMOTE_COMMUNICATION_FOLDER_STORAGE_SERIALIZATION_H
