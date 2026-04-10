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

#ifndef REMOTE_COMMUNICATION_ASYNC_RESPONSE_CACHE_H
#define REMOTE_COMMUNICATION_ASYNC_RESPONSE_CACHE_H

#include <memory>

#include "rcp/cache/response/response_cache.h"

namespace OHOS::NetStackExt::Rcp::Cache {

class AsyncResponseCache {
public:
    using GetCallback = OperationCompletedCallback<std::shared_ptr<ResponseCacheRecord>>;
    using VoidCallback = OperationCompletedCallback<void>;
    using StateCallback = OperationCompletedCallback<CacheState>;
    using DumpCallback = OperationCompletedCallback<std::vector<std::shared_ptr<ResponseCacheRecord>>>;
    using RemoveCallback = OperationCompletedCallback<bool>;

    static std::shared_ptr<AsyncResponseCache> Create(const CacheConfiguration &);
    static size_t GetCacheCount();

    virtual void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                     const VoidCallback &callback) = 0;
    virtual void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                     const ExpirationPolicy &expirationPolicy, const VoidCallback &callback) = 0;
    virtual void Get(const ResponseCacheKey &key, const GetCallback &callback) = 0;

    virtual void GetState(const StateCallback &callback) const = 0;

    virtual void Remove(const ResponseCacheKey &key, const RemoveCallback &callback) = 0;
    virtual void RemoveMultiple(const std::string &url, ResponseCache::UrlMatchKind matchKind,
                                const std::string &method, const RemoveCallback &callback) = 0;
    virtual void Clear(const VoidCallback &callback) = 0;
    virtual void Close(const VoidCallback &callback) = 0;
    virtual void Dump(const DumpCallback &callback) = 0;

    virtual ~AsyncResponseCache() = default;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_ASYNC_RESPONSE_CACHE_H
