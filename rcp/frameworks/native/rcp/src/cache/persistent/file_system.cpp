/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/cache/persistent/file_system.h"

#include <climits>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <system_error>
#include <vector>

#include "rcp_native_log.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/error.h"

namespace OHOS::NetStackExt::Rcp::Cache {

VoidResult FileSystem::CreateDirectory(const std::filesystem::path &pathToDirectory)
{
    std::error_code errorCode;

    std::filesystem::create_directories(pathToDirectory, errorCode);
    if (!errorCode) {
        return VoidResult::Success();
    }

    return VoidResult::Error(Errors::FileOperations::CreateFolder(pathToDirectory, errorCode), Error::FileSystem);
}

VoidResult FileSystem::WriteToFile(const std::filesystem::path &pathToFile, const std::vector<uint8_t> &value)
{
    std::ofstream targetFile;
    targetFile.open(pathToFile, std::ios::binary);
    if (!targetFile.good()) {
        return VoidResult::Error(Errors::FileOperations::OpenFile(pathToFile), Error::FileSystem);
    }
    targetFile.write((char *)&((value)[0]), static_cast<std::streamsize>(value.size()));
    if (!targetFile.good()) {
        return VoidResult::Error(Errors::FileOperations::WriteToFile(pathToFile), Error::FileSystem);
    }
    targetFile.close();
    return VoidResult::Success();
}

size_t FileSystem::ReadFromFile(const std::string &pathToFile, std::vector<uint8_t> &target)
{
    char canonicalPath[PATH_MAX] = {0};
    if (realpath(pathToFile.c_str(), canonicalPath) == nullptr) {
        RCP_LOGE("[FS] Failed to get real path for %{public}d", errno);
        return 0;
    }

    std::fstream file(canonicalPath, std::ios::binary | std::ios::in);
    if (!file) {
        return 0;
    }

    file.read(reinterpret_cast<char *>(&target[0]), static_cast<std::streamsize>(target.size()));
    auto result = file.gcount();
    file.close();

    return result;
}

bool FileSystem::DeleteFile(const std::filesystem::path &pathToFile)
{
    return std::filesystem::remove(pathToFile);
}

} // namespace OHOS::NetStackExt::Rcp::Cache
