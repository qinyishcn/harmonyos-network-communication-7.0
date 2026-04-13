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

#include "rcp/cache/persistent/read_write_binary_file.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <sys/stat.h>
#include <system_error>
#include <vector>

#include "rcp_native_log.h"
#include "rcp/cache/cache_errors.h"
#include "rcp/error.h"

namespace OHOS::NetStackExt::Rcp::Cache {

ReadWriteBinaryFile::ReadWriteBinaryFile(std::filesystem::path pathToFile) : pathToFile_(std::move(pathToFile))
{
    lastOpertationResult_ = Open();
}

ReadWriteBinaryFile::~ReadWriteBinaryFile()
{
    Close();
}

void ReadWriteBinaryFile::Close()
{
    if (!file_.is_open()) {
        return;
    }

    file_.close();
}

void ReadWriteBinaryFile::Flush()
{
    file_.flush();
}

VoidResult ReadWriteBinaryFile::Open()
{
    const auto mode = std::ios::binary | std::ios::out | std::ios::in;
    file_.open(pathToFile_, mode);

    if (file_) {
        return VoidResult::Success();
    }

    file_.open(pathToFile_, std::ios::binary | std::ios::out | std::ios::trunc);
    if (!file_) {
        return VoidResult::Error(Errors::FileOperations::CreateFile(pathToFile_), Error::FileSystem);
    }
    file_.close();
    file_.open(pathToFile_, mode);

    if (!file_) {
        return VoidResult::Error(Errors::FileOperations::OpenNewFile(pathToFile_), Error::FileSystem);
    }

    return VoidResult::Success();
}

VoidResult ReadWriteBinaryFile::WriteSeek(size_t at)
{
    if (!lastOpertationResult_) {
        return lastOpertationResult_;
    }

    file_.clear();
    file_.seekp(static_cast<std::streamoff>(at), std::ios::beg);
    if (!file_) {
        lastOpertationResult_ = VoidResult::Error(Errors::FileOperations::WritePosition(), Error::FileSystem);
    }

    return lastOpertationResult_;
}

VoidResult ReadWriteBinaryFile::ReadSeek(size_t at)
{
    if (!lastOpertationResult_) {
        return lastOpertationResult_;
    }

    file_.clear();
    file_.seekg(static_cast<std::streamoff>(at), std::ios::beg);

    if (!file_) {
        lastOpertationResult_ = VoidResult::Error(Errors::FileOperations::ReadPosition(), Error::FileSystem);
    }

    return lastOpertationResult_;
}

VoidResult ReadWriteBinaryFile::Truncate(size_t size)
{
    file_.clear();
    file_.seekp(0);
    file_.seekg(0);

    std::error_code errorCode;
    std::filesystem::resize_file(pathToFile_, size, errorCode);

    if (errorCode) {
        lastOpertationResult_ = VoidResult::Error(Errors::FileOperations::Truncate(errorCode), Error::FileSystem);
    } else {
        lastOpertationResult_ = VoidResult::Success();
    }
    return lastOpertationResult_;
}

VoidResult ReadWriteBinaryFile::Write(uint8_t byte, size_t at)
{
    if (auto seekResult = WriteSeek(at); !seekResult) {
        return seekResult;
    }
    file_.write(reinterpret_cast<char *>(&byte), sizeof(byte));

    if (!file_) {
        lastOpertationResult_ = VoidResult::Error(Errors::FileOperations::WriteToFile(pathToFile_), Error::FileSystem);
    }

    return lastOpertationResult_;
}

VoidResult ReadWriteBinaryFile::Write(const std::vector<uint8_t> &bytes, size_t at)
{
    if (auto seekResult = WriteSeek(at); !seekResult) {
        return seekResult;
    }

    auto &source = const_cast<std::vector<uint8_t> &>(bytes);

    file_.write(reinterpret_cast<char *>(&(source[0])), static_cast<std::streamsize>(source.size()));

    if (!file_) {
        lastOpertationResult_ = VoidResult::Error(Errors::FileOperations::WriteToFile(pathToFile_), Error::FileSystem);
    }

    return VoidResult::Success();
}

OperationResult<size_t> ReadWriteBinaryFile::Read(uint8_t &byte, size_t at)
{
    using Result = OperationResult<size_t>;
    if (auto seekResult = ReadSeek(at); !seekResult) {
        return Result::Error(seekResult);
    }

    file_.read(reinterpret_cast<char *>(&byte), sizeof(byte));
    return Result::Success(file_.gcount());
}

OperationResult<size_t> ReadWriteBinaryFile::Read(std::vector<uint8_t> &bytes, size_t at)
{
    using Result = OperationResult<size_t>;
    if (auto seekResult = ReadSeek(at); !seekResult) {
        return Result::Error(seekResult);
    }

    file_.read(reinterpret_cast<char *>(&bytes[0]), static_cast<std::streamsize>(bytes.size()));
    return Result::Success(file_.gcount());
}

} // namespace OHOS::NetStackExt::Rcp::Cache