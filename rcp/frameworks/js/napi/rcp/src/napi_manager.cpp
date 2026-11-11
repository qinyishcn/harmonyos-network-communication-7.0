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

#include "rcp_native_common_utils.h"

#include "napi_callback_parser.h"
#include "napi_manager.h"
#include "napi_parser.h"

#include "rcp/curl/curl_error_convertor.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr size_t FETCH_ID_PART_COUNT = 2;

uint64_t NapiManager::GetModuleId() const
{
    return moduleId_;
}

napi_threadsafe_function NapiManager::GetThreadsafeFunc(const std::string &fetchId) const
{
#ifndef NODE_RCP
    (void)fetchId;
    return threadsafeFunction_;
#else
    auto it = fetchMap_.find(fetchId);
    if (it == fetchMap_.end()) {
        return nullptr;
    }
    return it->second->threadsafe;
#endif
}

napi_threadsafe_function NapiManager::GetThreadsafeFunc() const
{
#ifndef NODE_RCP
    return threadsafeFunction_;
#else
    auto it = fetchMap_.begin();
    if (it == fetchMap_.end() || !it->second) {
        return nullptr;
    }
    return it->second->threadsafe;
#endif
}

#ifndef NODE_RCP
NapiManager::NapiManager(napi_env env) : env_(env)
{
    static thread_local std::once_flag once;
    std::call_once(once, [] { CommonUtils::RunInFfrtIfNotSdkOrRunSync([] {}, "NapiManagerVoidFunc"); });
    threadsafeFunction_ = NapiUtils::CreateThreadSafeFunc(env);
}
#else
NapiManager::NapiManager(napi_env env) : env_(env) {}
#endif

#ifndef NODE_RCP
NapiManager::~NapiManager()
{
    napi_release_threadsafe_function(threadsafeFunction_, napi_tsfn_abort);
}
#endif

std::string NapiManager::MakeSessionPrefix(const std::string &sessionId)
{
    return sessionId + "#";
}

std::string NapiManager::MakePromiseIdPrefix(const std::string &sessionId, const std::string &requestId)
{
    return MakeSessionPrefix(sessionId) + requestId + "#";
}

std::string NapiManager::MakePromiseId(const std::string &sessionId, const std::string &requestId)
{
    static std::atomic<uint64_t> id = 0;
    auto newId = std::to_string(id++);
    return MakePromiseIdPrefix(sessionId, requestId) + newId;
}

void NapiManager::NotifyNewModuleCreated()
{
    moduleId_ = NapiUtils::CreateAsyncCallbackQueue(env_);
}

void NapiManager::NotifyNewSession(const std::shared_ptr<SessionContext> &sessionContext)
{
    if (sessionContext == nullptr || sessionContext->session == nullptr) {
        return;
    }
    auto sessionIt = sessionMap_.find(sessionContext->session->GetId());
    if (sessionIt == sessionMap_.end()) {
        // session ref should be kept until session.close is called
        sessionMap_.emplace(sessionContext->session->GetId(), sessionContext);
    }
    // else will not happen
}

void NapiManager::NotifyNewDefaultSession(const std::string &sessionId, const std::shared_ptr<Session> &defaultSession)
{
    if (defaultSession == nullptr) {
        return;
    }
    auto sessionIt = defaultSessionMap_.find(sessionId);
    if (sessionIt == defaultSessionMap_.end()) {
        defaultSessionMap_.emplace(sessionId, defaultSession);
    }
}

uint32_t NapiManager::NotifyFetch(const std::string &fetchId, napi_value requestNapi,
                                  std::shared_ptr<FetchContext> &fetchContext)
{
    fetchMap_.emplace(fetchId, fetchContext);
    return FetchContextNapiParser(fetchContext).Parse(env_, requestNapi);
}

void NapiManager::NotifyCancel(const std::string &sessionId)
{
    auto session = GetSessionById(sessionId);
    if (session) {
        session->Cancel();
    }
}

void NapiManager::NotifyCancel(const std::string &sessionId, const std::string &requestId,
                               const std::shared_ptr<Session> &session)
{
    std::vector<decltype(fetchMap_.end())> removeList;
    for (auto it = fetchMap_.begin(); it != fetchMap_.end(); ++it) {
        if (CommonUtils::StartWith(it->first, MakePromiseIdPrefix(sessionId, requestId))) {
            removeList.emplace_back(it);
        }
    }
    for (const auto it : removeList) {
        if (session && it->second->request) {
            session->Cancel(it->second->request);
        }
    }
}

void NapiManager::NotifyClose(const std::string &sessionId)
{
    NotifyCancel(sessionId);
    auto sessionIt = sessionMap_.find(sessionId);
    if (sessionIt != sessionMap_.end()) {
        if (sessionIt->second) {
            sessionIt->second->Delete();
            if (sessionIt->second->session) {
                sessionIt->second->session->Close();
            }
        }
        sessionMap_.erase(sessionIt);
    }
}

void NapiManager::NotifyCloseByDefaultSession(const std::string &sessionId)
{
    auto defaultSessionIt = defaultSessionMap_.find(sessionId);
    if (defaultSessionIt != defaultSessionMap_.end()) {
        defaultSessionMap_.erase(defaultSessionIt);
    }
}

bool NapiManager::IsRequestDoneOrRejected(const std::string &fetchId)
{
    auto it = fetchMap_.find(fetchId);
    return it == fetchMap_.end() || it->second == nullptr || it->second->deferred == nullptr;
}

void NapiManager::NotifyRequestDone(const std::string &fetchId)
{
    auto it = fetchMap_.find(fetchId);
    if (it != fetchMap_.end()) {
        it->second->Delete();
        fetchMap_.erase(it);
    }
}

bool NapiManager::FetchIdIsValid(const std::string &id)
{
    return fetchMap_.find(id) != fetchMap_.end();
}

napi_value NapiManager::GetRequestNapiById(const std::string &id)
{
    for (const auto &[fetchId, fetchContext] : fetchMap_) {
        auto s = CommonUtils::Split(fetchId, "#");
        // second is requestId
        if (s.size() > FETCH_ID_PART_COUNT && s[1] == id) {
            auto requestNapi = NapiUtils::GetReference(env_, fetchContext->requestRef);
            return requestNapi;
        }
    }
    return NapiUtils::GetUndefined(env_);
}

std::shared_ptr<Session> NapiManager::GetSessionById(const std::string &id)
{
    auto defaultSessionIt = defaultSessionMap_.find(id);
    if (defaultSessionIt != defaultSessionMap_.end()) {
        auto defaultSession = defaultSessionIt->second;
        return defaultSession;
    }
    auto it = sessionMap_.find(id);
    if (it == sessionMap_.end()) {
        return nullptr;
    }
    return it->second->session;
}

std::shared_ptr<NapiManager> NapiManager::GetInstance(napi_env env)
{
    static thread_local std::shared_ptr<NapiManager> instance;
    if (instance) {
        return instance;
    }
    instance = std::make_shared<NapiManager>(env);
    return instance;
}
} // namespace OHOS::NetStackExt::Rcp