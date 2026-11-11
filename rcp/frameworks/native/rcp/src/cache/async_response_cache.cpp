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

#include "rcp/cache/async_response_cache.h"

#include "cpp/queue.h"

#include "rcp/cache/cache_errors.h"
#include "spinlock_mutex.h"

#include "rcp_native_log.h"
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <string>

namespace OHOS::NetStackExt::Rcp::Cache {

class ResponseCacheGuard : public AsyncResponseCache {
public:
    ResponseCacheGuard(std::shared_ptr<ResponseCache> cache, std::string id);

    void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
             const VoidCallback &callback) override;
    void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
             const ExpirationPolicy &expirationPolicy, const VoidCallback &callback) override;
    void Get(const ResponseCacheKey &key, const GetCallback &callback) override;
    void Close(const VoidCallback &callback) override;
    void GetState(const StateCallback &callback) const override;
    void Remove(const ResponseCacheKey &key, const RemoveCallback &callback) override;
    void RemoveMultiple(const std::string &url, ResponseCache::UrlMatchKind matchKind, const std::string &method,
                        const RemoveCallback &callback) override;
    void Clear(const VoidCallback &callback) override;
    void Dump(const DumpCallback &callback) override;

    ResponseCacheGuard(const ResponseCacheGuard &) = delete;
    ResponseCacheGuard &operator=(const ResponseCacheGuard &) = delete;
    ResponseCacheGuard(ResponseCacheGuard &&) = delete;
    ResponseCacheGuard &operator=(ResponseCacheGuard &&) = delete;
    ~ResponseCacheGuard() override;

    [[nodiscard]] const std::string &GetId() const
    {
        return id_;
    }

private:
    std::shared_ptr<ResponseCache> cache_;
    std::string id_;
    mutable ffrt::queue queue_;
};

class ResponseCacheGuardsRegistry {
public:
    ResponseCacheGuard &Get(const CacheConfiguration &configuration);
    void Release(const std::string &id);
    size_t Size() const
    {
        std::lock_guard lock(guardsMapAccessMutex_);
        return guards_.size();
    }

private:
    struct Record {
        size_t usageCount = 0;
        ResponseCacheGuard *guard = nullptr;
    };

    using GuardsMap = std::unordered_map<std::string, Record>;
    GuardsMap guards_;
    mutable Synchronization::SpinlockMutex guardsMapAccessMutex_;
};

class SharedAsyncResponseCache : public AsyncResponseCache {
public:
    explicit SharedAsyncResponseCache(ResponseCacheGuardsRegistry &registry, const CacheConfiguration &configuration);
    void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
             const VoidCallback &callback) override;
    void Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
             const ExpirationPolicy &expirationPolicy, const VoidCallback &callback) override;
    void Get(const ResponseCacheKey &key, const GetCallback &callback) override;
    void GetState(const StateCallback &callback) const override;
    void Remove(const ResponseCacheKey &key, const RemoveCallback &callback) override;
    void RemoveMultiple(const std::string &url, ResponseCache::UrlMatchKind matchKind, const std::string &method,
                        const RemoveCallback &callback) override;
    void Clear(const VoidCallback &callback) override;

    void Close(const VoidCallback &callback) override;
    void Dump(const DumpCallback &callback) override;
    ~SharedAsyncResponseCache() override;

private:
    ResponseCacheGuardsRegistry &registry_;
    ResponseCacheGuard &guard_;
    bool released_ = false;
    std::string id_;
    int subId_;
};

ResponseCacheGuard::ResponseCacheGuard(std::shared_ptr<ResponseCache> cache, std::string id)
    : cache_(std::move(cache)), id_(std::move(id)), queue_(ffrt::queue_type::queue_serial, id.c_str())
{
    RCP_LOGD("[RCG-%{private}s] Create", id_.c_str());
}

void ResponseCacheGuard::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                             const VoidCallback &callback)
{
    queue_.submit([cache = cache_, k = key, r = response, cb = callback]() { cb(cache->Set(k, r)); });
}
void ResponseCacheGuard::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                             const ExpirationPolicy &expirationPolicy, const VoidCallback &callback)
{
    queue_.submit(
        [cache = cache_, k = key, r = response, e = expirationPolicy, cb = callback]() { cb(cache->Set(k, r, e)); });
}
void ResponseCacheGuard::Get(const ResponseCacheKey &key, const GetCallback &callback)
{
    queue_.submit([cache = cache_, k = key, cb = callback]() { cb(cache->Get(k)); });
}
void ResponseCacheGuard::GetState(const StateCallback &callback) const
{
    queue_.submit([cache = cache_, cb = callback]() { cb(cache->GetState()); });
}
void ResponseCacheGuard::Remove(const ResponseCacheKey &key, const RemoveCallback &callback)
{
    queue_.submit([cache = cache_, k = key, cb = callback]() { cb(cache->Remove(k)); });
}
void ResponseCacheGuard::RemoveMultiple(const std::string &url, ResponseCache::UrlMatchKind matchKind,
                                        const std::string &method, const RemoveCallback &callback)
{
    queue_.submit([cache = cache_, u = url, matchKind, m = method, cb = callback]() {
        cb(cache->RemoveMultiple(u, matchKind, m));
    });
}
void ResponseCacheGuard::Clear(const VoidCallback &callback)
{
    queue_.submit([cache = cache_, cb = callback]() { cb(cache->Clear()); });
}
void ResponseCacheGuard::Dump(const DumpCallback &callback)
{
    queue_.submit([cache = cache_, cb = callback]() { cb(cache->Dump()); });
}
void ResponseCacheGuard::Close(const VoidCallback &callback)
{
    RCP_LOGD("[RCG-%{private}s] defer close to the destructor", id_.c_str());
}
ResponseCacheGuard::~ResponseCacheGuard()
{
    RCP_LOGD("[RCG-%{private}s] ~ %{public}" PRId64, id_.c_str(), queue_.get_task_cnt());
}

template <typename T> static OperationResult<T> CreateCacheClosedError()
{
    return OperationResult<T>::Error(Errors::ResponseCache::CacheClosed(), Error::FileSystem);
}

SharedAsyncResponseCache::SharedAsyncResponseCache(ResponseCacheGuardsRegistry &registry,
                                                   const CacheConfiguration &configuration)
    : registry_(registry), guard_(registry.Get(configuration)), id_(guard_.GetId())
{
    static int counter = 0;
    subId_ = ++counter;
    RCP_LOGD("[SAR%{private}s-#%{public}d] Created", id_.c_str(), subId_);
}

void SharedAsyncResponseCache::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                                   const VoidCallback &callback)
{
    if (!released_) {
        return guard_.Set(key, response, callback);
    }
    callback(CreateCacheClosedError<void>());
}

void SharedAsyncResponseCache::Set(const ResponseCacheKey &key, const std::shared_ptr<CachedResponse> &response,
                                   const ExpirationPolicy &expirationPolicy, const VoidCallback &callback)
{
    if (!released_) {
        return guard_.Set(key, response, expirationPolicy, callback);
    }
    callback(CreateCacheClosedError<void>());
}

void SharedAsyncResponseCache::Get(const ResponseCacheKey &key, const GetCallback &callback)
{
    if (!released_) {
        return guard_.Get(key, callback);
    }
    callback(CreateCacheClosedError<std::shared_ptr<ResponseCacheRecord>>());
}

void SharedAsyncResponseCache::GetState(const StateCallback &callback) const
{
    if (!released_) {
        return guard_.GetState(callback);
    }
    callback(CreateCacheClosedError<CacheState>());
}

void SharedAsyncResponseCache::Remove(const ResponseCacheKey &key, const RemoveCallback &callback)
{
    if (!released_) {
        return guard_.Remove(key, callback);
    }
    callback(CreateCacheClosedError<bool>());
}

void SharedAsyncResponseCache::RemoveMultiple(const std::string &url, ResponseCache::UrlMatchKind matchKind,
                                              const std::string &method, const RemoveCallback &callback)
{
    if (!released_) {
        return guard_.RemoveMultiple(url, matchKind, method, callback);
    }
    callback(CreateCacheClosedError<bool>());
}

void SharedAsyncResponseCache::Dump(const DumpCallback &callback)
{
    if (!released_) {
        return guard_.Dump(callback);
    }
    callback(CreateCacheClosedError<std::vector<std::shared_ptr<ResponseCacheRecord>>>());
}

void SharedAsyncResponseCache::Clear(const VoidCallback &callback)
{
    if (!released_) {
        return guard_.Clear(callback);
    }
    callback(CreateCacheClosedError<void>());
}

void SharedAsyncResponseCache::Close(const VoidCallback &callback)
{
    if (!released_) {
        released_ = true;
        registry_.Release(guard_.GetId());
    }
    callback(VoidResult::Success());
}

SharedAsyncResponseCache::~SharedAsyncResponseCache()
{
    RCP_LOGD("[SAR%{private}s-#%{public}d] ~", id_.c_str(), subId_);
    if (!released_) {
        registry_.Release(guard_.GetId());
    }
}

inline static std::string GetId(const CacheConfiguration &configuration)
{
    return std::filesystem::absolute(configuration.persistent.pathToFolder);
}

ResponseCacheGuard &ResponseCacheGuardsRegistry::Get(const CacheConfiguration &configuration)
{
    std::lock_guard lock(guardsMapAccessMutex_);

    auto id = GetId(configuration);
    auto searchResult = guards_.find(id);
    if (searchResult != guards_.end()) {
        auto &record = searchResult->second;
        record.usageCount++;
        return *record.guard;
    }

    auto cache = ResponseCache::Create(configuration);
    auto guardPtr = new ResponseCacheGuard(cache, id);
    guards_.insert_or_assign(id, Record{1, guardPtr});
    return *guardPtr;
}

void ResponseCacheGuardsRegistry::Release(const std::string &id)
{
    std::lock_guard lock(guardsMapAccessMutex_);

    auto searchResult = guards_.find(id);
    if (searchResult == guards_.end()) {
        return;
    }

    auto &record = searchResult->second;
    RCP_LOGD("[RCGR] Release Guard for %{private}s with usage count %{public}zu invoked", id.c_str(),
             record.usageCount);

    if (--record.usageCount == 0) {
        delete record.guard;
        guards_.erase(searchResult);
    }
}

static ResponseCacheGuardsRegistry g_registry;

std::shared_ptr<AsyncResponseCache> AsyncResponseCache::Create(const CacheConfiguration &configuration)
{
    return std::make_shared<SharedAsyncResponseCache>(g_registry, configuration);
}

size_t AsyncResponseCache::GetCacheCount()
{
    return g_registry.Size();
}

} // namespace OHOS::NetStackExt::Rcp::Cache
