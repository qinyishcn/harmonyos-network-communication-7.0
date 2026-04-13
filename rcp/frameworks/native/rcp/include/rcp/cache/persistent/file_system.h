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
