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

#ifndef REMOTE_COMMUNICATION_NAPI_MANAGER_H
#define REMOTE_COMMUNICATION_NAPI_MANAGER_H

#include <set>
#include <tuple>

#include "rcp/request.h"
#include "rcp/response.h"
#include "rcp/session.h"
#include "fetch_context.h"
#include "napi_parser.h"
#include "napi_utils.h"
#include "session_context.h"

namespace OHOS::NetStackExt::Rcp {
class NapiManager {
public:
    NapiManager() = delete;
    [[nodiscard]] static std::shared_ptr<NapiManager> GetInstance(napi_env env);
    [[nodiscard]] uint64_t GetModuleId() const;
    [[nodiscard]] napi_threadsafe_function GetThreadsafeFunc(const std::string &fetchId) const;
    [[nodiscard]] napi_threadsafe_function GetThreadsafeFunc() const;
#ifndef NODE_RCP
    ~NapiManager();
#endif
    void NotifyNewModuleCreated();
    void NotifyNewSession(const std::shared_ptr<SessionContext> &sessionContext);
    void NotifyNewDefaultSession(const std::string &sessionId,
                                 const std::shared_ptr<Session> &defaultSession);
    [[nodiscard]] uint32_t NotifyFetch(const std::string &fetchId, napi_value requestNapi,
                                       std::shared_ptr<FetchContext> &fetchContext);
    void NotifyCancel(const std::string &sessionId);
    void NotifyCancel(const std::string &sessionId, const std::string &requestId,
                      const std::shared_ptr<Session> &session);
    void NotifyClose(const std::string &sessionId);
    void NotifyCloseByDefaultSession(const std::string &sessionId);
    void NotifyRequestDone(const std::string &fetchId);
    bool IsRequestDoneOrRejected(const std::string &fetchId);

    [[nodiscard]] bool FetchIdIsValid(const std::string &id);
    [[nodiscard]] std::shared_ptr<Session> GetSessionById(const std::string &id);
    [[nodiscard]] napi_value GetRequestNapiById(const std::string &id);
    [[nodiscard]] static std::string MakePromiseId(const std::string &sessionId, const std::string &requestId);

private:
    [[nodiscard]] static std::string MakeSessionPrefix(const std::string &sessionId);
    [[nodiscard]] static std::string MakePromiseIdPrefix(const std::string &session, const std::string &requestId);

    std::unordered_map<std::string, std::shared_ptr<SessionContext>> sessionMap_;
    std::unordered_map<std::string, std::shared_ptr<Session>> defaultSessionMap_;
    std::unordered_map<std::string, std::shared_ptr<FetchContext>> fetchMap_;

public:
    explicit NapiManager(napi_env env);
private:
    napi_env env_ = nullptr;
    uint64_t moduleId_ = 0;
#ifndef NODE_RCP
    napi_threadsafe_function threadsafeFunction_ = nullptr;
#endif
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_NAPI_MANAGER_H */
