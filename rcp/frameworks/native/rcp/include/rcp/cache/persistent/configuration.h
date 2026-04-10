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

#ifndef REMOTE_COMMUNICATION_CACHE_CONFIGURATION_H
#define REMOTE_COMMUNICATION_CACHE_CONFIGURATION_H

#include "rcp/cache/persistent/expiration_policy.h"

#include <optional>
#include <filesystem>

namespace OHOS::NetStackExt::Rcp::Cache {

struct MemoryCacheConfiguration {
    std::optional<size_t> maxItems;
    std::optional<size_t> maxSize;
};

struct FileSystemCacheConfiguration {
    std::filesystem::path pathToFolder;
};

using PersistentCacheConfiguration = FileSystemCacheConfiguration;

struct CacheConfiguration {
    std::optional<MemoryCacheConfiguration> inMemory;
    std::optional<size_t> maxItems;
    std::optional<size_t> maxSize;
    FileSystemCacheConfiguration persistent;
    std::optional<ExpirationPolicy> defaultExpirationPolicy;
};
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_CONFIGURATION_H
