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

#ifndef REMOTE_COMMUNICATION_RESPONSE_CACHE_H
#define REMOTE_COMMUNICATION_RESPONSE_CACHE_H

#include <memory>
#include <string>
#include <vector>

#include "rcp/response.h"

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/configuration.h"
#include "rcp/cache/persistent/cache_state.h"
#include "rcp/cache/persistent/expiration_policy.h"

namespace OHOS::NetStackExt::Rcp::Cache {

struct CachedResponse {
    std::string originalRequestId;
    StatusCode statusCode;
    std::string effectiveUrl;
    std::string reasonPhrase;
    std::string httpVersion;
    std::shared_ptr<Headers> headers;
    std::chrono::time_point<std::chrono::system_clock> timeStamp;
    std::vector<uint8_t> extra;
    std::vector<uint8_t> body;
};

class ResponseCacheKey {
public:
    ResponseCacheKey();
    explicit ResponseCacheKey(std::string url);
    ResponseCacheKey(std::string url, std::string method);
    ResponseCacheKey(std::string url, std::string method, std::string extra);
    [[nodiscard]] const std::string &Url() const
    {
        return internal_->url;
    };
    [[nodiscard]] const std::string &Method() const
    {
        return internal_->method;
    };
    [[nodiscard]] const std::string &Extra() const
    {
        return internal_->extra;
    };
    static OperationResult<ResponseCacheKey> Deserialize(const std::string &source);
    [[nodiscard]] std::string Serialize() const;
    bool operator<(const ResponseCacheKey &rhs) const;

private:
    struct Internal {
        Internal(std::string url, std::string method, std::string extra);

        std::string url;
        std::string method;
        std::string extra;
    };
    std::shared_ptr<Internal> internal_;
};

struct ResponseCacheRecord {
    ResponseCacheKey key;
    std::shared_ptr<CachedResponse> response;
    ExpirationPolicy expirationPolicy;
};

class ResponseCache {
public:
    using GetResult = OperationResult<std::shared_ptr<ResponseCacheRecord>>;
    using DumpResult = OperationResult<std::vector<std::shared_ptr<ResponseCacheRecord>>>;

    static std::shared_ptr<ResponseCache> Create(const CacheConfiguration &);

    virtual VoidResult Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response) = 0;
    virtual VoidResult Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                           const ExpirationPolicy &expirationPolicy) = 0;
    virtual GetResult Get(const ResponseCacheKey &key) = 0;
    virtual std::shared_ptr<ResponseCacheRecord> Get(const ResponseCacheKey &key, Details) = 0;

    [[nodiscard]] virtual OperationResult<CacheState> GetState() = 0;

    virtual BoolResult Remove(const ResponseCacheKey &key) = 0;

    enum UrlMatchKind { EXACT, AS_SUBSTRING };
    virtual BoolResult RemoveMultiple(const std::string &url, UrlMatchKind matchKind, const std::string &method) = 0;
    virtual VoidResult Clear() = 0;

    virtual DumpResult Dump() = 0;

    virtual void Close() = 0;
    virtual ~ResponseCache() = default;
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_RESPONSE_CACHE_H
