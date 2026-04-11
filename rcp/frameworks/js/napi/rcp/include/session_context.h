/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_SESSION_CONTEXT_H
#define REMOTE_COMMUNICATION_SESSION_CONTEXT_H

#include "rcp/session.h"
#include "napi_utils.h"

namespace OHOS::NetStackExt::Rcp {
struct SessionContext {
    explicit SessionContext(napi_env paraEnv) : env(paraEnv) {}
    std::shared_ptr<Session> session;
    napi_ref sessionRef = nullptr;
    void Delete();

private:
    napi_env env;
};
} // namespace OHOS::NetStackExt::Rcp

#endif /* REMOTE_COMMUNICATION_SESSION_CONTEXT_H */
