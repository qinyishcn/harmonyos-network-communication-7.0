/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CACHE_STATE_H
#define REMOTE_COMMUNICATION_CACHE_STATE_H

#include <cstddef>
#include <string>

namespace OHOS::NetStackExt::Rcp::Cache {

struct CacheState {
    size_t count = 0;
    size_t hitCount = 0;
    size_t size = 0;
    std::string internalDetails;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_STATE_H
