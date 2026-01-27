/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_MEMORY_CACHE_H
#define REMOTE_COMMUNICATION_MEMORY_CACHE_H

#include "rcp/cache/persistent/cache_state.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/persistent/value.h"

#include <memory>

namespace OHOS::NetStackExt::Rcp::Cache {

class MemoryCache {
public:
    virtual bool Set(const Key &key, const std::shared_ptr<CacheValue> &value) = 0;
    virtual std::shared_ptr<CacheValue> Get(const Key &key) = 0;
    virtual bool Remove(const Key &key) = 0;
    [[nodiscard]] virtual CacheState GetState() const = 0;
    virtual void Clear() = 0;
    virtual ~MemoryCache() = default;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_MEMORY_CACHE_H
