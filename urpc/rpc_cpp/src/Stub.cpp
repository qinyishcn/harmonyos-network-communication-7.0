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

#include <sys/stat.h>
#include "urpc.h"
#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
#include "command.h"
#include "id_map.h"

constexpr char TAG[] = "NSTACKX_URPC_STUB";
namespace Urpc {
using namespace std::chrono;
using std::this_thread::sleep_for;
using UrpcInternal::RawSyncRequestCmd;
using UrpcInternal::RawCallbackRequestCmd;

Stub::Stub()
{
    m_stubId = GetStubId();
}

Stub::~Stub()
{
    // Release the reply that is not read by the user.
    for (auto replyPair : m_replyMap) {
        if (replyPair.second.buf != nullptr) {
            free((void *)replyPair.second.buf);
        }
    }
}

URPC_STATUS Stub::GetSessionStatus()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_STATUS::ERROR;
    }
    return m_session->GetStatus();
}

int32_t Stub::SetSession(Session *session)
{
    if (session == nullptr) {
        LOGE(TAG, "invalid input");
        return NSTACKX_EFAILED;
    }
    m_session = session;
    return NSTACKX_EOK;
}

Session *Stub::GetSession()
{
    return m_session;
}

void Stub::SetOption(const StubOption &option)
{
    m_option = option;
}

int32_t Stub::GetSessionId()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return -1;
    }
    return m_session->GetSessionId();
}

void Stub::ReadyToWaitReply(int32_t requestId)
{
    std::lock_guard<std::mutex> lck(m_replyMapMutex);
    StubReply reply = {};
    m_replyMap[requestId] = reply;
}

int32_t Stub::WaitReply(StubReply &reply, int32_t requestId)
{
    int32_t status = URPC_RETURN_SUCCESS;
    steady_clock::time_point start = steady_clock::now();
    std::unique_lock<std::mutex> lck(m_replyMapMutex, std::defer_lock);
    while (true) {
        lck.lock();
        if (m_replyMap.find(requestId) == m_replyMap.end()) {
            status = URPC_RETURN_CANCEL;
            break;
        }
        // break loop when the buffer is not null or the status value changes.
        if (m_replyMap[requestId].buf != nullptr || m_replyMap[requestId].status != 0) {
            reply = m_replyMap[requestId];
            status = m_replyMap[requestId].status;
            break;
        }
        if (GetDurationInMs(start) >= (int32_t)m_option.GetTimeOut()) {
            status = URPC_RETURN_TIMEOUT;
            UrpcDeleteReplyCbByRequestId(requestId);
            break;
        }
        lck.unlock();
        sleep_for(milliseconds(1));
    }
    (void)m_replyMap.erase(requestId);

    if (status != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "wait reply fail. requestId %d status:%d", requestId, status);
        return status;
    }
    return URPC_RETURN_SUCCESS;
}

bool Stub::WriteReply(StubReply reply, int32_t requestId)
{
    bool flag = false;
    std::lock_guard<std::mutex> lck(m_replyMapMutex);
    if (m_replyMap.find(requestId) != m_replyMap.end()) {
        m_replyMap[requestId] = reply;
        flag = true;
    }
    return flag;
}

void Stub::AddRawRequestCtx(int32_t requestId, RequestCtx ctx)
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    m_rawRequestIdList[requestId] = ctx;
    return;
}

void Stub::EraseRawRequestId(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    (void)m_rawRequestIdList.erase(requestId);
    return;
}

bool Stub::IsRequestCancel(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    std::lock_guard<std::mutex> lck2(m_replyMapMutex);
    return ((m_rawRequestIdList.find(requestId) == m_rawRequestIdList.end()) &&
        (m_replyMap.find(requestId) == m_replyMap.end()));
}

int32_t Stub::SyncCall(StubRequest request, StubReply &reply)
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_RETURN_ERROR;
    }
    UrpcCallBuffer callBuffer = {};
    InitUrpcCallBufferByStubRequest(request, callBuffer, GetSessionId(), GetRequestId(), m_option.GetTimeOut(),
        URPC_DATA_TYPE_COMMON);
    int32_t ret = DComputeCallBuffer(&callBuffer, StubReplyCallBack, this);
    if (ret < 0) {
        LOGI(TAG, "failed to call buffer. sessionId %d requestId %d", callBuffer.serviceId, callBuffer.requestId);
        UrpcDeleteRequestIdNode(callBuffer.requestId);
        UrpcDeleteNotifyCbByRequestId(callBuffer.requestId);
        return URPC_RETURN_ERROR;
    }
    ReadyToWaitReply(callBuffer.requestId);
    ret = TickCalls(callBuffer.serviceId, callBuffer.requestId);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }

    return WaitReply(reply, callBuffer.requestId);
}

int32_t Stub::AsyncCall(StubRequest request, AsyncClientTag &tag)
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_RETURN_ERROR;
    }
    UrpcCallBuffer callBuffer = {};
    InitUrpcCallBufferByStubRequest(request, callBuffer, GetSessionId(), GetRequestId(), m_option.GetTimeOut(),
        URPC_DATA_TYPE_COMMON);
    int32_t ret = DComputeCallBuffer(&callBuffer, StubReplyCallBack, this);
    if (ret < 0) {
        LOGE(TAG, "failed to call buffer. sessionId %d requestId %d", callBuffer.serviceId, callBuffer.requestId);
        UrpcDeleteRequestIdNode(callBuffer.requestId);
        UrpcDeleteNotifyCbByRequestId(callBuffer.requestId);
        return URPC_RETURN_ERROR;
    }
    ReadyToWaitReply(callBuffer.requestId);
    ret = TickCalls(callBuffer.serviceId, callBuffer.requestId);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    tag.SetRequestId(callBuffer.requestId);
    return URPC_RETURN_SUCCESS;
}

int32_t Stub::CallbackCall(StubRequest request, ReplyCallBack func)
{
    if (m_session == nullptr || func == nullptr) {
        LOGE(TAG, "the session is not set correctly or invalid input.");
        return URPC_RETURN_ERROR;
    }
    UrpcCallBuffer callBuffer = {};
    InitUrpcCallBufferByStubRequest(request, callBuffer, GetSessionId(), GetRequestId(), m_option.GetTimeOut(),
        URPC_DATA_TYPE_COMMON);
    int32_t ret = DComputeCallBuffer(&callBuffer, func, this);
    if (ret < 0) {
        LOGE(TAG, "failed to call buffer. sessionId %d requestId %d", callBuffer.serviceId, callBuffer.requestId);
        UrpcDeleteRequestIdNode(callBuffer.requestId);
        UrpcDeleteNotifyCbByRequestId(callBuffer.requestId);
        return URPC_RETURN_ERROR;
    }
    ret = TickCalls(callBuffer.serviceId, callBuffer.requestId);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    return callBuffer.requestId;
}

int32_t Stub::CancelCallbackRequest()
{
    std::lock_guard<std::mutex> lck(m_replyMapMutex);
    for (auto replyPair : m_replyMap) {
        if (replyPair.second.buf != nullptr) {
            free((void *)replyPair.second.buf);
        }
        UrpcDeleteReplyCbByRequestId(replyPair.first);
    }
    m_replyMap.clear();
    return NSTACKX_EOK;
}

int32_t Stub::CancelRawRequest()
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    std::unordered_map<int32_t, RequestCtx> rawRequestIdList = m_rawRequestIdList;
    for (auto i : rawRequestIdList) {
        if (UrpcCancelRequestId(m_session->GetLastSessionId(), i.first) != 0) {
            return NSTACKX_EFAILED;
        }
        UrpcInternal::IdMap::EraseResumeDataByRequestId(i.first);
    }
    m_rawRequestIdList.clear();
    return NSTACKX_EOK;
}

int32_t Stub::Cancel()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_RETURN_ERROR;
    }
    if (CancelRawRequest() != 0) {
        LOGE(TAG, "failed to cancel all sync raw requests.");
        return NSTACKX_EFAILED;
    }
    if (m_session->CancelByStubId(m_stubId) != 0) {
        LOGE(TAG, "failed to cancel all callback raw requests. stubId:%d", m_stubId);
        return NSTACKX_EFAILED;
    }
    if (CancelCallbackRequest() != 0) {
        LOGE(TAG, "failed to cancel all non-raw requests.");
        return NSTACKX_EFAILED;
    }
    UrpcDeleteReplyCbByStub(this);
    LOGI(TAG, "cancel all requests from this stub succeeded.");
    return NSTACKX_EOK;
}

int32_t Stub::Cancel(int32_t requestId)
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_RETURN_ERROR;
    }
    UrpcInternal::IdMap::EraseResumeDataByRequestId(requestId);
    std::lock_guard<std::mutex> lck(m_replyMapMutex);
    if (m_replyMap.find(requestId) != m_replyMap.end()) {
        if (m_replyMap[requestId].buf != nullptr) {
            free((void *)m_replyMap[requestId].buf);
        }
        (void)m_replyMap.erase(requestId);
        UrpcDeleteReplyCbByRequestId(requestId);
    }
    if (m_session->CancelByCmdId(requestId) != NSTACKX_EOK) {
        LOGE(TAG, "cancel fail. requestId %d", requestId);
    }
    LOGI(TAG, "cancel requestId %d succeeded.", requestId);
    return NSTACKX_EOK;
}

int32_t Stub::Pause()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return URPC_RETURN_ERROR;
    }
    if (!IsRetransSwitchOn()) {
        LOGE(TAG, "retrans switch off");
        return NSTACKX_EFAILED;
    }
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    std::unordered_map<int32_t, RequestCtx> rawRequestIdList = m_rawRequestIdList;
    for (auto i : rawRequestIdList) {
        if (UrpcPauseRequest(GetSessionId(), i.first) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

int32_t Stub::Pause(int32_t cmdId)
{
    (void)cmdId;

    return NSTACKX_EOK;
}

RequestCtx Stub::GetCtxByRequestId(int32_t requestId)
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        RequestCtx ctx = {};
        return ctx;
    }
    EraseRawRequestId(requestId);
    return m_session->GetCtxByCmdId(requestId);
}

int32_t Stub::StubReplyCallBack(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status)
{
    Stub *stub = (Stub *)arg;
    LOGI(TAG, "requestId %d status is %d", requestId, status);
    if (status != URPC_RETURN_SUCCESS) {
        StubReply reply = {.buf = nullptr, .len = 0, .status = status};
        if (!stub->WriteReply(reply, requestId)) {
            LOGE(TAG, "write reply is failed");
        }
    } else {
        uint8_t *fbBuf = nullptr;
        if (len > 0) {
            // Because flowbuf uses free() to release memory, malloc() is used here.
            fbBuf = static_cast<uint8_t *>(malloc(len));
            if (fbBuf == nullptr) {
                LOGE(TAG, "malloc failed.");
                return NSTACKX_EFAILED;
            }
            if (memcpy_s(fbBuf, len, buffer, len) != EOK) {
                free(fbBuf);
                LOGE(TAG, "memcpy_s failed.");
                return NSTACKX_EFAILED;
            }
        }
        StubReply reply = {.buf = fbBuf, .len = len, .status = status};
        if (!stub->WriteReply(reply, requestId)) {
            LOGE(TAG, "write reply is failed");
            free(fbBuf);
        }
    }
    LOGI(TAG, "requestId %d reply callback is done", requestId);
    return NSTACKX_EOK;
}

ClientStream *Stub::StreamCall()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return nullptr;
    }
    return new ClientStream(GetSessionId(), m_option);
}

ClientRaw *Stub::RawCall()
{
    if (m_session == nullptr) {
        LOGE(TAG, "the session is not set correctly.");
        return nullptr;
    }
    return new ClientRaw(GetSessionId(), -1, m_option, this, false, 0);
}

int32_t Stub::SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply)
{
    MessageOption option;
    return SyncRawCallIntl(funcName, request, reply, -1, option);
}

int32_t Stub::SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply,
    const MessageOption &option)
{
    return SyncRawCallIntl(funcName, request, reply, -1, option);
}

int32_t Stub::SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply, int32_t requestId)
{
    UrpcInternal::IdMap::ResumeData data = {};
    if (!IsRetransSwitchOn() || requestId < 0 ||
        UrpcInternal::IdMap::GetResumeDataByRequestId(requestId, data) != NSTACKX_EOK) {
        LOGE(TAG, "retrans switch off or find resume data fail. requestId %d", requestId);
        return URPC_RETURN_ERROR;
    }
    LOGI(TAG, "Trigger retrans by user, requestId %d, priority: %d", requestId, data.priority);
    m_session->AddRetransTimes();
    MessageOption option;
    option.SetResumeSwitch(true);
    option.SetPrority(data.priority);
    return SyncRawCallIntl(funcName, request, reply, requestId, option);
}

int32_t Stub::SyncRawCallIntl(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply, int32_t requestId,
    const MessageOption &option)
{
    if (m_session == nullptr || request.sge_num == 0) {
        LOGE(TAG, "the session is not set correctly or invalid input.");
        return URPC_RETURN_ERROR;
    }
    RawSyncRequestCmd cmd(funcName, request, reply, this, m_option, requestId,
        option.GetResumeSwitch(), option.GetPriority());
    return cmd.Execute();
}

int32_t Stub::CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx)
{
    MessageOption option;
    return CallbackRawCallIntl(funcName, request, func, ctx, -1, option);
}

int32_t Stub::CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx,
    const MessageOption &option)
{
    return CallbackRawCallIntl(funcName, request, func, ctx, -1, option);
}

int32_t Stub::CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx,
    int32_t requestId)
{
    if (!IsRetransSwitchOn()) {
        LOGE(TAG, "retrans switch off");
        return URPC_RETURN_ERROR;
    }
    MessageOption option;
    return CallbackRawCallIntl(funcName, request, func, ctx, requestId, option);
}

int32_t Stub::CallbackRawCallIntl(const std::string &funcName, const UrpcSgl &request,
    ReplyCallBack func, RequestCtx ctx, int32_t requestId, const MessageOption &option)
{
    (void)requestId;
    if (m_session == nullptr || request.sge_num == 0 || func == nullptr) {
        LOGE(TAG, "the session is not set correctly or invalid input.");
        return URPC_RETURN_ERROR;
    }
    std::shared_ptr<RawCallbackRequestCmd> cmd = std::make_shared<RawCallbackRequestCmd>(
        funcName, request, func, ctx, RawReplyCallBack, this, m_option, m_stubId, option.GetPriority());
    return m_session->AddCmd(m_stubId, cmd);
}

int32_t Stub::TickCalls(int32_t sessionId, int32_t requestId)
{
    steady_clock::time_point start = steady_clock::now();
    while (true) {
        int32_t ret = DComputeTickCalls(sessionId, requestId);
        if (ret == NSTACKX_EOK) {
            break;
        } else if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            if (GetDurationInMs(start) >= (int32_t)m_option.GetTimeOut()) {
                (void)Cancel(requestId);
                LOGE(TAG, "tick calls timed out. sessionId %d requestId %d", sessionId, requestId);
                UrpcRemoveDataNode(sessionId, requestId);
                UrpcDeleteRequestIdNode(requestId);
                UrpcDeleteNotifyCbByRequestId(requestId);
                return URPC_RETURN_TIMEOUT;
            } else if (IsRequestCancel(requestId)) {
                LOGE(TAG, "tick calls cancel. sessionId %d requestId %d", sessionId, requestId);
                return URPC_RETURN_CANCEL;
            }
            sleep_for(milliseconds(1));
            continue;
        } else {
            LOGE(TAG, "failed to tick calls. sessionId %d requestId %d", sessionId, requestId);
            (void)Cancel(requestId);
            return URPC_RETURN_ERROR;
        }
    }
    return URPC_RETURN_SUCCESS;
}

int32_t Stub::GetTransProgress(int32_t requestId, UrpcTransProgress &tranProgress)
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    if (m_rawRequestIdList.find(requestId) == m_rawRequestIdList.end()) {
        return NSTACKX_EFAILED;
    }
    return UrpcGetProgressStat(requestId, &tranProgress);
}

int32_t Stub::GetTransProgress(std::vector<UrpcTransProgress> &tranProgressList)
{
    std::lock_guard<std::recursive_mutex> lck(m_rawRequestIdListMutex);
    if (m_rawRequestIdList.size() == 0) {
        return NSTACKX_EFAILED;
    }
    tranProgressList.clear();
    for (auto i : m_rawRequestIdList) {
        UrpcTransProgress progress = {};
        if (UrpcGetProgressStat(i.first, &progress) != NSTACKX_EOK) {
            continue;
        }
        tranProgressList.emplace_back(progress);
    }
    if (tranProgressList.size() == 0) {
        LOGE(TAG, "fail to get trans progress.");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t Stub::RawReplyCallBack(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status)
{
    Stub *stub = (Stub *)arg;
    Session *session = stub->GetSession();
    // The callback function is shielded when the request ID is invalid.
    std::shared_ptr<RawCallbackRequestCmd> cmd =
        std::dynamic_pointer_cast<RawCallbackRequestCmd>(session->GetCmdByRequestId(requestId));
    if (!cmd) {
        LOGE(TAG, "failed to get cmd. requestId %d status:%d", requestId, status);
        return NSTACKX_EOK;
    }
    int32_t ret = cmd->m_userFunc(buffer, len, arg, cmd->m_cmdId, status);
    session->CleanByCmdId(cmd->m_cmdId);
    LOGI(TAG, "Reply callback is done. requestId %d  status:%d", requestId, status);
    return ret;
}
}