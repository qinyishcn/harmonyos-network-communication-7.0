/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
    [[nodiscard]] uint32_t NotifyFetch(const std::string &fetchId, napi_value requestNapi,
                                       std::shared_ptr<FetchContext> &fetchContext);
    void NotifyCancel(const std::string &sessionId);
    void NotifyCancel(const std::string &sessionId, const std::string &requestId);
    void NotifyClose(const std::string &sessionId);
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
    std::unordered_map<std::string, std::shared_ptr<FetchContext>> fetchMap_;

    explicit NapiManager(napi_env env);
    napi_env env_ = nullptr;
    uint64_t moduleId_ = 0;
#ifndef NODE_RCP
    napi_threadsafe_function threadsafeFunction_ = nullptr;
#endif
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_NAPI_MANAGER_H */
