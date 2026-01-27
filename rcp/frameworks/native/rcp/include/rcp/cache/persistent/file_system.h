/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_FILE_SYSTEM_FACADE_H
#define REMOTE_COMMUNICATION_FILE_SYSTEM_FACADE_H

#include <cstdint>
#include <filesystem>
#include <sys/types.h>
#include <vector>

#include "rcp/cache/operation_result.h"

namespace OHOS::NetStackExt::Rcp::Cache {

class FileSystem {
public:
    static FileSystem &GetFacade()
    {
        static FileSystem fileSystem;
        return fileSystem;
    }

    virtual VoidResult CreateDirectory(const std::filesystem::path &pathToDirectory);
    virtual VoidResult WriteToFile(const std::filesystem::path &pathToFile, const std::vector<uint8_t> &value);
    virtual size_t ReadFromFile(const std::string &pathToFile, std::vector<uint8_t> &target);
    virtual bool DeleteFile(const std::filesystem::path &pathToFile);

    virtual ~FileSystem() = default;

    FileSystem(const FileSystem &) = delete;
    FileSystem &operator=(const FileSystem &) = delete;
    FileSystem(FileSystem &&) = delete;
    FileSystem &operator=(FileSystem &&) = delete;

protected:
    FileSystem() = default;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_FILE_SYSTEM_FACADE_H
