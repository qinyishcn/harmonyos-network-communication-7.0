/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
