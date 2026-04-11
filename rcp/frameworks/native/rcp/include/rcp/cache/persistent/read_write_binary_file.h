/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_READ_WRITE_BINARY_FILE_H
#define REMOTE_COMMUNICATION_READ_WRITE_BINARY_FILE_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sys/types.h>
#include <vector>

#include "rcp/cache/operation_result.h"

namespace OHOS::NetStackExt::Rcp::Cache {

class ReadWriteBinaryFile {
public:
    explicit ReadWriteBinaryFile(std::filesystem::path pathToFile);
    ~ReadWriteBinaryFile();

    void Close();
    void Flush();
    VoidResult Write(uint8_t byte, size_t at);
    VoidResult Write(const std::vector<uint8_t> &bytes, size_t at);
    OperationResult<size_t> Read(uint8_t &byte, size_t at);
    OperationResult<size_t> Read(std::vector<uint8_t> &bytes, size_t at);
    VoidResult Truncate(size_t size);

    [[nodiscard]] const VoidResult &LastOpertationResult() const
    {
        return lastOpertationResult_;
    }

private:
    VoidResult Open();
    VoidResult WriteSeek(size_t at);
    VoidResult ReadSeek(size_t at);

    std::filesystem::path pathToFile_;
    VoidResult lastOpertationResult_;
    std::basic_fstream<char> file_;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_READ_WRITE_BINARY_FILE_H
