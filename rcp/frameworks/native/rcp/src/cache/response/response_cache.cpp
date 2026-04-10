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

#include "rcp/cache/response/response_cache.h"

#include "rcp_native_log.h"
#include <charconv>
#include <cstddef>
#include <memory>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "rcp/cache/cache_errors.h"
#include "rcp/cache/persistent/cache.h"
#include "rcp/cache/persistent/key.h"
#include "rcp/cache/response/response_serialization.h"
#include "rcp/error.h"

namespace OHOS::NetStackExt::Rcp::Cache {

class ResponseCacheImpl : public ResponseCache {
public:
    explicit ResponseCacheImpl(std::shared_ptr<Cache> cache) : cache_(std::move(cache)) {}

    VoidResult Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response) override;
    VoidResult Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                   const ExpirationPolicy &expirationPolicy) override;
    GetResult Get(const ResponseCacheKey &key) override;
    std::shared_ptr<ResponseCacheRecord> Get(const ResponseCacheKey &key, Details) override;
    [[nodiscard]] OperationResult<CacheState> GetState() override;
    BoolResult Remove(const ResponseCacheKey &key) override;
    BoolResult RemoveMultiple(const std::string &url, UrlMatchKind matchKind, const std::string &method) override;
    VoidResult Clear() override;
    void Close() override;

    DumpResult Dump() override;

    ResponseCacheImpl(const ResponseCacheImpl &) = delete;
    ResponseCacheImpl &operator=(const ResponseCacheImpl &) = delete;
    ResponseCacheImpl(ResponseCacheImpl &&) = delete;
    ResponseCacheImpl &operator=(ResponseCacheImpl &&) = delete;

    ~ResponseCacheImpl() override
    {
        RCP_LOGD("[RCI]~");
    }

private:
    std::shared_ptr<Cache> cache_;
    bool isInitialized_ = false;

    std::set<ResponseCacheKey> keys_;

    VoidResult Init();
    BoolResult RemoveMultipleAsSubstring(const std::string &url, const std::string &method);
    BoolResult RemoveMultipleExact(const std::string &url, const std::string &method);
};

std::shared_ptr<ResponseCache> ResponseCache::Create(const CacheConfiguration &configuration)
{
    auto cache = Cache::Create(configuration);
    return std::make_shared<ResponseCacheImpl>(cache);
}

ResponseCacheKey::ResponseCacheKey() : ResponseCacheKey("", "", "") {}
ResponseCacheKey::ResponseCacheKey(std::string url) : ResponseCacheKey(std::move(url), "", "") {}
ResponseCacheKey::ResponseCacheKey(std::string url, std::string method)
    : ResponseCacheKey(std::move(url), std::move(method), "")
{
}
ResponseCacheKey::ResponseCacheKey(std::string url, std::string method, std::string extra)
    : internal_(std::make_shared<Internal>(std::move(url), std::move(method), std::move(extra)))
{
}

ResponseCacheKey::Internal::Internal(std::string url, std::string method, std::string extra)
    : url(std::move(url)), method(std::move(method)), extra(std::move(extra))
{
}

bool ResponseCacheKey::operator<(const ResponseCacheKey &rhs) const
{
    const auto &lhs = *internal_;
    const auto &rhsi = *rhs.internal_;

    if (auto cmpResult = lhs.url.compare(rhsi.url); cmpResult < 0) {
        return true;
    } else if (cmpResult > 0) {
        return false;
    }

    if (auto cmpResult = lhs.method.compare(rhsi.method); cmpResult < 0) {
        return true;
    } else if (cmpResult > 0) {
        return false;
    }

    return lhs.extra < rhsi.extra;
}

std::string ResponseCacheKey::Serialize() const
{
    const auto &internal = *internal_;
    auto urlLength = internal.url.size();
    auto methodLength = internal.method.size();
    auto extraLength = internal.extra.size();
    auto header =
        std::to_string(urlLength) + "#" + std::to_string(methodLength) + "#" + std::to_string(extraLength) + "#";
    return header + internal.url + internal.method + internal.extra;
}

OperationResult<ResponseCacheKey> ResponseCacheKey::Deserialize(const std::string &source)
{
    using Result = OperationResult<ResponseCacheKey>;
    static const std::regex headerRegex(R"((\d+)#(\d+)#(\d+)#(.*))");
    std::smatch m;

    if (!regex_search(source, m, headerRegex)) {
        return Result::Error(Errors::ResponseCache::ParseSerializedHeader(), Error::InvalidParameter);
    }

    constexpr int urlSizeGroup = 1;
    constexpr int methodSizeGroup = 2;
    constexpr int extraSizeGroup = 3;
    constexpr int combinedGroup = 4;

    auto safeParseSize = [](const std::ssub_match &sm, size_t &out) -> bool {
        const char *first = &(*sm.first);
        const char *last = first + sm.length();

        auto [ptr, error] = std::from_chars(first, last, out);
        return error == std::errc() && ptr == last;
    };

    size_t urlSize = 0;
    size_t methodSize = 0;
    size_t extraSize = 0;

    if (!safeParseSize(m[urlSizeGroup], urlSize) || !safeParseSize(m[methodSizeGroup], methodSize) ||
        !safeParseSize(m[extraSizeGroup], extraSize)) {
        return Result::Error(Errors::ResponseCache::ParseSerializedHeader(), Error::InvalidParameter);
    }

    const auto &combined = m[combinedGroup].str();

    if (combined.size() != urlSize + methodSize + extraSize) {
        return Result::Error(Errors::ResponseCache::IncorrectSerializedHeader(), Error::InvalidParameter);
    }

    return Result::Success(ResponseCacheKey{std::string(&combined[0], &combined[urlSize]),
                                            std::string(&combined[urlSize], &combined[urlSize + methodSize]),
                                            std::string(&combined[urlSize + methodSize], &combined[combined.size()])});
}

VoidResult ResponseCacheImpl::Init()
{
    if (isInitialized_) {
        return VoidResult::Success();
    }

    auto getKeysResult = cache_->GetKeys();
    if (!getKeysResult) {
        return VoidResult::Error(getKeysResult);
    }

    for (const auto &key : getKeysResult.Value()) {
        auto deserializationResult = ResponseCacheKey::Deserialize(key.ToString());
        if (deserializationResult) {
            keys_.insert(deserializationResult.Value());
        } else {
            cache_->Clear();
            keys_.clear();
            break;
        }
    }

    isInitialized_ = true;
    return VoidResult::Success();
}

VoidResult ResponseCacheImpl::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response)
{
    if (auto initResult = Init(); !initResult) {
        return VoidResult::Error(initResult);
    }
    auto serialized = RSerialization::Serialize(*response);
    if (!serialized) {
        return VoidResult::Error(serialized);
    }
    auto setResult = cache_->Set(Key(key.Serialize()), serialized.Value());
    if (!setResult) {
        return setResult;
    }
    keys_.insert(key);
    return setResult;
}

VoidResult ResponseCacheImpl::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                                  const ExpirationPolicy &expirationPolicy)
{
    if (auto initResult = Init(); !initResult) {
        return VoidResult::Error(initResult);
    }

    auto serialized = RSerialization::Serialize(*response);
    if (!serialized) {
        return VoidResult::Error(serialized);
    }
    auto setResult = cache_->Set(Key(key.Serialize()), serialized.Value(), expirationPolicy);
    if (!setResult) {
        return setResult;
    }
    keys_.insert(key);
    return setResult;
}

ResponseCache::GetResult ResponseCacheImpl::Get(const ResponseCacheKey &key)
{
    if (auto initResult = Init(); !initResult) {
        return GetResult::Error(initResult);
    }

    auto serialized = cache_->Get(Key(key.Serialize()));
    if (!serialized) {
        return GetResult::Error(serialized);
    }

    auto &record = serialized.Value();
    if (!record) {
        return GetResult::Success(nullptr);
    }

    auto deserializationResult = RSerialization::Deserialize(record->value);
    if (!deserializationResult) {
        return GetResult::Error(deserializationResult);
    }

    return GetResult::Success(std::make_shared<ResponseCacheRecord>(
        ResponseCacheRecord{key, deserializationResult.Value(), record->expirationPolicy}));
}

std::shared_ptr<ResponseCacheRecord> ResponseCacheImpl::Get(const ResponseCacheKey &key, Details)
{
    return ToSimple(Get(key));
}

OperationResult<CacheState> ResponseCacheImpl::GetState()
{
    if (auto initResult = Init(); !initResult) {
        return OperationResult<CacheState>::Error(initResult);
    }

    return cache_->GetState();
}

BoolResult ResponseCacheImpl::Remove(const ResponseCacheKey &key)
{
    if (auto initResult = Init(); !initResult) {
        return BoolResult::Error(initResult);
    }

    const auto search = keys_.find(key);
    if (search == keys_.end()) {
        return BoolResult::Success(false);
    }

    keys_.erase(search);
    return cache_->Remove(Key(key.Serialize()));
}

BoolResult ResponseCacheImpl::RemoveMultiple(const std::string &url, UrlMatchKind matchKind, const std::string &method)
{
    if (matchKind == UrlMatchKind::AS_SUBSTRING) {
        return RemoveMultipleAsSubstring(url, method);
    }
    return RemoveMultipleExact(url, method);
}

BoolResult ResponseCacheImpl::RemoveMultipleAsSubstring(const std::string &url, const std::string &method)
{
    if (auto initResult = Init(); !initResult) {
        return BoolResult::Error(initResult);
    }

    if (keys_.empty()) {
        return BoolResult::Success(false);
    }

    const auto initialSize = keys_.size();

    if (url.empty() && method.empty()) {
        for (auto it = keys_.begin(); it != keys_.end();) {
            if (it->Method().empty() && it->Url().empty()) {
                cache_->Remove(Key(it->Serialize()));
                it = keys_.erase(it);
            } else {
                ++it;
            }
        }
        return BoolResult::Success(keys_.size() != initialSize);
    }

    if (method.empty()) {
        for (auto it = keys_.begin(); it != keys_.end();) {
            if (it->Url().find(url) != std::string::npos) {
                cache_->Remove(Key(it->Serialize()));
                it = keys_.erase(it);
            } else {
                ++it;
            }
        }
        return BoolResult::Success(keys_.size() != initialSize);
    }

    for (auto it = keys_.begin(); it != keys_.end();) {
        if (it->Method() == method && it->Url().find(url) != std::string::npos) {
            cache_->Remove(Key(it->Serialize()));
            it = keys_.erase(it);
        } else {
            ++it;
        }
    }
    return BoolResult::Success(keys_.size() != initialSize);
}

BoolResult ResponseCacheImpl::RemoveMultipleExact(const std::string &url, const std::string &method)
{
    if (auto initResult = Init(); !initResult) {
        return BoolResult::Error(initResult);
    }

    auto search = keys_.lower_bound(ResponseCacheKey{url});

    const auto initialSize = keys_.size();
    while (search != keys_.end()) {
        if (search->Url() != url) {
            break;
        }
        if (method.empty() || search->Method() == method) {
            cache_->Remove(Key(search->Serialize()));
            search = keys_.erase(search);
        } else {
            ++search;
        }
    }

    return BoolResult::Success(keys_.size() != initialSize);
}

VoidResult ResponseCacheImpl::Clear()
{
    keys_.clear();
    return cache_->Clear();
}

void ResponseCacheImpl::Close()
{
    RCP_LOGD("[RCI] Close");
    keys_.clear();
    isInitialized_ = false;
    cache_->Close();
}

ResponseCache::DumpResult ResponseCacheImpl::Dump()
{
    std::vector<std::shared_ptr<ResponseCacheRecord>> records;
    for (const auto &key : keys_) {
        auto record = Get(key, Details::Suppress);
        if (record) {
            record->response->body.resize(0);
            record->response->extra.resize(0);
            records.push_back(record);
        }
    }

    return DumpResult::Success(records);
}

} // namespace OHOS::NetStackExt::Rcp::Cache
