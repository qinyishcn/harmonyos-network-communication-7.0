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

#ifndef URPC_COMMAND_H
#define URPC_COMMAND_H
#include "urpc.h"

namespace UrpcInternal {

class RawCallbackRequestCmd final : public Urpc::Command {
public:
    RawCallbackRequestCmd(std::string funcName, Urpc::UrpcSgl reqSgl, ReplyCallBack userFunc, Urpc::RequestCtx ctx,
        ReplyCallBack func, Urpc::Stub *stub, Urpc::StubOption option, int32_t stubId, uint32_t priority);
    int32_t Execute() override;
    int32_t GetCmdId() override;
    int32_t Reset() override;
    // Processing error. Terminate the execution.
    void ErrorProcess(int32_t errCode) override;
    // Invoke the callback to notify the user.
    void ReportError(int32_t errCode);

    std::string m_funcName;
    Urpc::UrpcSgl m_reqSgl;
    ReplyCallBack m_userFunc = nullptr;
    Urpc::RequestCtx m_ctx;
    ReplyCallBack m_func = nullptr;
    Urpc::Stub *m_stub = nullptr;
    Urpc::StubOption m_option;
    int32_t m_cmdId = -1;
    int32_t m_requestId = -1;
    int32_t m_stubId = -1;
    uint32_t m_priority = 0;

private:
    static void OnError(int32_t requestId, int32_t status, void *arg);

    Urpc::Session *m_session = nullptr;
    int32_t m_status = URPC_RETURN_SUCCESS;
    std::mutex m_rawMutex;
    std::shared_ptr<Urpc::ClientRaw> m_raw;
    std::chrono::steady_clock::time_point m_startTime = {};
};

class RawSyncRequestCmd final : public Urpc::Command {
public:
    RawSyncRequestCmd(std::string funcName, Urpc::UrpcSgl reqSgl, Urpc::UrpcSgl &rspSgl, Urpc::Stub *stub,
        Urpc::StubOption option, int32_t requestId, bool resumeSwitch, uint32_t priority);
    int32_t Execute() override;
    int32_t GetCmdId() override;
    int32_t Reset() override;
    void ErrorProcess(int32_t errCode) override;

private:
    int32_t SendAndGetResponseByRawWithRetrans();

    std::string m_funcName;
    Urpc::UrpcSgl m_reqSgl;
    Urpc::UrpcSgl &m_rspSgl;
    Urpc::Stub *m_stub;
    Urpc::StubOption m_option;
    int32_t m_requestId = -1;
    bool m_resumeSwitch = false;
    uint32_t m_priority = 0;
    std::shared_ptr<Urpc::ClientRaw> m_raw;
};
}  // namespace UrpcInternal
#endif