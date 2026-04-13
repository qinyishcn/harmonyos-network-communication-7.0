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
