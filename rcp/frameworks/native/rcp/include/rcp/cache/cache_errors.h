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

#ifndef REMOTE_COMMUNICATION_CACHE_ERRORS_H
#define REMOTE_COMMUNICATION_CACHE_ERRORS_H

#include <cstddef>
#include <cstring>
#include <string>
#include <system_error>

namespace OHOS::NetStackExt::Rcp::Cache {

struct Errors {
    struct FileOperations {
        static std::string CreateFolder(const std::string &path, const std::error_code &errorCode)
        {
            return "unable to create folder at: " + path + ", " + errorCode.message();
        }
        static std::string OpenFile(const std::string &path)
        {
            return "failed to open: " + path + ", " + strerror(errno);
        }
        static std::string WriteToFile(const std::string &path)
        {
            return "failed to write: " + path + ", " + strerror(errno);
        }
        static std::string CreateFile(const std::string &path)
        {
            return std::string("failed to create file at: ") + path + ", " + strerror(errno);
        }
        static std::string OpenNewFile(const std::string &path)
        {
            return std::string("failed to open new file at: ") + path + ", " + strerror(errno);
        }
        static std::string WritePosition()
        {
            return std::string("failed to set write position: ") + strerror(errno);
        }
        static std::string ReadPosition()
        {
            return std::string("failed to set read position: ") + strerror(errno);
        }
        static std::string Truncate(const std::error_code &errorCode)
        {
            return "failed to truncate: " + errorCode.message();
        }
    };

    struct Serialization {
        static const char *TooLongKey()
        {
            return "key is too long";
        }
        static const char *TooLongItem()
        {
            return "item is too long";
        }
        static const char *TooLongMetaData()
        {
            return "meta data is too long";
        }
        static const char *CopyOperation()
        {
            return "copy operation fail";
        }
        static const char *IncorrectRecordsChunkSize()
        {
            return "records chunk size has to be multiple to record size";
        }
        static const char *IncorrectUsedBytesSize()
        {
            return "incorrect used bytes size";
        }
    };

    struct FolderStorage {
        static std::string CorruptedFile(const std::string &path)
        {
            return "corrupted data file: " + path;
        }
        static std::string CreateFolder(const std::string &originalError)
        {
            return "failed to create/use directory for state: " + originalError;
        }
        static std::string CreateMetadata(const std::string &originalError)
        {
            return "failed to create metadata file: " + originalError;
        }
        static std::string InitMetadata(const std::string &originalError)
        {
            return "failed to init metadata file: " + originalError;
        }
        static std::string MarkAsFree(size_t index, const std::string &originalError)
        {
            return "failed to mark record at index: " + std::to_string(index) + " as free, " + originalError;
        }
    };

    struct Cache {
        static const char *NoValue()
        {
            return "no value provided";
        }
        static const char *ExpirationPolicy()
        {
            return "improper expiration policy";
        }
        static const char *TooLongItem()
        {
            return "item is too long for cache limits";
        }
    };

    struct ResponseCache {
        static const char *ParseSerializedHeader()
        {
            return "failed to parse serialized header";
        }
        static const char *IncorrectSerializedHeader()
        {
            return "incorrect serialized header";
        }
        static const char *ParseMetaData()
        {
            return "failed to parse metadata";
        }
        static const char *IncorrectSerializedResponse()
        {
            return "incorrect serialized response";
        }
        static const char *CorruptedResponse()
        {
            return "corrupted response";
        }
        static const char *CacheClosed()
        {
            return "cache closed";
        }
    };

    struct Interface {
        static const char *NotEnoughArguments()
        {
            return "not enough arguments";
        }
        static const char *NoNativeCache()
        {
            return "no cache in context";
        }
        static const char *IncorrectType()
        {
            return "incorrect type";
        }
        static const char *NotPositive()
        {
            return "negative or zero for positive integer value";
        }
        static const char *OutOfRange()
        {
            return "value is out of range";
        }
        static const char *UrlParse()
        {
            return "failed to parse URL";
        }
        static const char *NoPersistentStorageConfiguration()
        {
            return "no persistent storage configuration";
        }
        static const char *NoPathToStorage()
        {
            return "no path to storage";
        }
        static const char *NoKey()
        {
            return "no key";
        }
        static const char *NoResponse()
        {
            return "no response";
        }
        static const char *NoConfiguration()
        {
            return "no configuration";
        }
        static const char *CreateCache()
        {
            return "failed to create cache";
        }
    };
};
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_ERRORS_H
