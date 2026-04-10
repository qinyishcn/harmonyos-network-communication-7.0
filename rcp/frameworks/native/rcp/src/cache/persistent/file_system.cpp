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
