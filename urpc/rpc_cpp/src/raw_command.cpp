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

#include "command.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
#include "id_map.h"

constexpr char TAG[] = "NSTACKX_URPC_RAW_COMMAND";
namespace UrpcInternal {
using namespace Urpc;
using namespace std::chrono;
using std::this_thread::sleep_for;
#define IOF_SGE_FLAG_FD  0x80
struct RawRequest {
    std::string funcName;
    UrpcSgl reqSgl;
    RequestCtx ctx;
    ReplyCallBack func;
    std::shared_ptr<Urpc::ClientRaw> raw;
    Stub *stub;
    NotifyCallBack onError;
    void *onErrorArg;
    int32_t cmdId;
    uint32_t priority;
};

static uint32_t CalculateTotalSize(const UrpcSgl &reqSgl)
{
    uint32_t totalSize = 0;
    for (uint32_t i = 0; i < reqSgl.sge_num; i++) {
        if (reqSgl.sge[i].flag & IOF_SGE_FLAG_FD) {
            uint32_t fdSize = 0;
            if (GetSizeByFd(reqSgl.sge[i].fd, fdSize) != NSTACKX_EOK) {
                return 0;
            }
            totalSize += fdSize;
        } else {
            totalSize += reqSgl.sge[i].length;
        }
    }
    return totalSize;
}

static int32_t SendSglByNormalRaw(RawRequest &rawRequest)
{
    int32_t ret = 0;
    uint32_t totalSize = CalculateTotalSize(rawRequest.reqSgl);
    if (totalSize == 0) {
        LOGE(TAG, "Total size is zero.");
        return URPC_RETURN_ERROR;
    }
    if (rawRequest.func == nullptr) {
        ret = rawRequest.raw->Start(rawRequest.ctx, rawRequest.func, rawRequest.funcName, totalSize,
            (uint8_t *)rawRequest.reqSgl.sge[0].addr, rawRequest.reqSgl.sge[0].length);
    } else {
        ret = rawRequest.raw->Start(rawRequest.ctx, rawRequest.func, rawRequest.funcName, totalSize,
            (uint8_t *)rawRequest.reqSgl.sge[0].addr, rawRequest.reqSgl.sge[0].length, (void *)rawRequest.onError,
            rawRequest.onErrorArg, rawRequest.cmdId);
    }
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "raw start failed.");
        return ret;
    }
    for (uint32_t i = 0; i < rawRequest.reqSgl.sge_num; i++) {
        bool flag = rawRequest.reqSgl.sge[i].flag & IOF_SGE_FLAG_FD;
        bool isLast = false;
        if (i == (rawRequest.reqSgl.sge_num - 1)) {
            isLast = true;
        }
        if (flag) {
            ret = rawRequest.raw->SendData(rawRequest.reqSgl.sge[i].read, rawRequest.reqSgl.sge[i].fd, isLast);
        } else {
            ret = rawRequest.raw->SendData(
                (uint8_t *)rawRequest.reqSgl.sge[i].addr, rawRequest.reqSgl.sge[i].length, isLast);
        }
        if (ret != URPC_RETURN_SUCCESS) {
            LOGE(TAG, "raw send data failed.");
            return ret;
        }
    }
    return URPC_RETURN_SUCCESS;
}

static int32_t SendSglBySpecialRaw(const RawRequest &rawRequest)
{
    int32_t ret = 0;
    StubRequest stubRequest = {
        .buf = (uint8_t *)(uintptr_t)rawRequest.reqSgl.sge[0].addr,
        .len = (uint32_t)rawRequest.reqSgl.sge[0].length,
        .funcName = rawRequest.funcName,
        .priority = rawRequest.priority
    };
    if (rawRequest.func == nullptr) {
        ret = rawRequest.raw->Start(rawRequest.ctx, rawRequest.func, stubRequest);
    } else {
        ret = rawRequest.raw->Start(rawRequest.ctx, rawRequest.func, stubRequest, (void *)rawRequest.onError,
            rawRequest.onErrorArg, rawRequest.cmdId);
    }
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    return URPC_RETURN_SUCCESS;
}

static bool IsSpecialRaw(const UrpcSgl &request)
{
    if (request.sge_num == 1) {
        return true;
    }
    return false;
}
 
static int32_t SendSglByRaw(RawRequest &rawRequest)
{
    if (IsSpecialRaw(rawRequest.reqSgl)) {
        return SendSglBySpecialRaw(rawRequest);
    } else {
        return SendSglByNormalRaw(rawRequest);
    }
}

static int32_t SendAndGetResponseByRaw(RawRequest &rawRequest, UrpcSgl &rspSgl)
{
    int32_t ret = SendSglByRaw(rawRequest);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    uint8_t *replyBuf = nullptr;
    uint32_t replyBufLen = 0;
    ret = rawRequest.raw->GetResponse(&replyBuf, &replyBufLen);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    rspSgl.sge[0].addr = (uint64_t)replyBuf;
    rspSgl.sge[0].length = replyBufLen;
    rspSgl.sge_num = 1;
    return URPC_RETURN_SUCCESS;
}

int32_t RawSyncRequestCmd::SendAndGetResponseByRawWithRetrans()
{
    int32_t ret = URPC_RETURN_SUCCESS;
    RawRequest rawRequest = {};
    rawRequest.funcName = m_funcName;
    rawRequest.reqSgl = m_reqSgl;
    rawRequest.raw = m_raw;
    rawRequest.stub = m_stub;
    rawRequest.priority = m_priority;

    do {
        ret = SendAndGetResponseByRaw(rawRequest, m_rspSgl);
        UrpcClearProgressStat(m_raw->GetRequestId());
        if (ret != URPC_RETURN_SUCCESS && ret != URPC_RETURN_PAUSE_REQ) {
            (void)m_stub->GetCtxByRequestId(m_raw->GetRequestId());
        }
        if (ret == URPC_RETURN_PAUSE_RESP) {
            UrpcInternal::IdMap::UpdateResumeDataByRequestId(m_raw->GetRequestId());
            ret = URPC_RETURN_PAUSE_REQ;
            UrpcSendCancelData(m_raw->GetSessionId(), m_raw->GetRequestId());
        } else if (ret == URPC_RETURN_RETRANS_RESP) {
            UrpcInternal::IdMap::UpdateResumeDataByRequestId(m_raw->GetRequestId());
            ret = URPC_RETURN_RETRANS_REQ;
        }

        if ((ret != URPC_RETURN_RETRANS_REQ) && (ret != URPC_RETURN_PAUSE_REQ)) {
            UrpcInternal::IdMap::EraseResumeDataByRequestId(m_raw->GetRequestId());
        }
        if (ret == URPC_RETURN_RETRANS_REQ) {
            LOGI(TAG, "Trigger retrans, requestId %d", m_raw->GetRequestId());
            m_stub->GetSession()->AddRetransTimes();
        }
    } while (ret == URPC_RETURN_RETRANS_REQ);
    return ret;
}

RawSyncRequestCmd::RawSyncRequestCmd(std::string funcName, Urpc::UrpcSgl reqSgl, Urpc::UrpcSgl &rspSgl,
    Urpc::Stub *stub, Urpc::StubOption option, int32_t requestId, bool resumeSwitch, uint32_t priority)
    : m_funcName(funcName), m_reqSgl(reqSgl), m_rspSgl(rspSgl), m_stub(stub), m_option(option), m_requestId(requestId),
    m_resumeSwitch(resumeSwitch), m_priority(priority)
{}

int32_t RawSyncRequestCmd::Execute()
{
    m_raw = std::make_shared<ClientRaw>(0, m_requestId, m_option, m_stub, m_resumeSwitch, m_priority);
    int32_t ret = SendAndGetResponseByRawWithRetrans();
    // return requestId when pause.
    if (ret == URPC_RETURN_PAUSE_REQ) {
        IdMap::ResumeData data;
        if (m_resumeSwitch && GetResumeDataByRequestId(m_raw->GetRequestId(), data) == NSTACKX_EOK) {
            return m_raw->GetRequestId();
        } else {
            return URPC_RETURN_RESUME_TRANSMIT_ERROR;
        }
    }
    return ret;
}

int32_t RawSyncRequestCmd::GetCmdId()
{
    return 0;
}

int32_t RawSyncRequestCmd::Reset()
{
    return 0;
}

void RawSyncRequestCmd::ErrorProcess(int32_t errCode)
{
    (void)errCode;
}

RawCallbackRequestCmd::RawCallbackRequestCmd(std::string funcName, UrpcSgl reqSgl, ReplyCallBack userFunc,
    RequestCtx ctx, ReplyCallBack func, Stub *stub, StubOption option, int32_t stubId, uint32_t priority)
    : m_funcName(funcName), m_reqSgl(reqSgl), m_userFunc(userFunc), m_ctx(ctx), m_func(func), m_stub(stub),
      m_option(option), m_stubId(stubId), m_priority(priority)
{
    m_startTime = steady_clock::now();
    m_cmdId = Urpc::GetCmdId();
    m_session = stub->GetSession();
}

int32_t RawCallbackRequestCmd::Execute()
{
    uint32_t timeOut = GetRemainingTimeOut(m_option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime));
    if (timeOut == 0) {
        LOGE(TAG, "Cmd timeout. stubId %d cmdId %d requestId %d", m_stubId, m_cmdId, m_requestId);
        if (!m_session->IsCmdReplied(m_cmdId)) {
            ReportError(URPC_RETURN_TIMEOUT);
        }
        return NSTACKX_EFAILED;
    }
    StubOption option;
    option.set_timeout(timeOut);
    {
        std::lock_guard<std::mutex> lck(m_rawMutex);
        if (m_status != URPC_RETURN_SUCCESS) {
            return NSTACKX_EFAILED;
        }
        m_raw = std::make_shared<ClientRaw>(0, m_requestId, option, m_stub, false, m_priority);
    }
    RawRequest rawRequest = {
        .funcName = m_funcName,
        .reqSgl = m_reqSgl,
        .ctx = m_ctx,
        .func = m_func,
        .raw = m_raw,
        .stub = m_stub,
        .onError = OnError,
        .onErrorArg = (void *)m_session,
        .cmdId = m_cmdId,
        .priority = m_priority,
    };
    int32_t ret = SendSglByRaw(rawRequest);
    int32_t requestId = rawRequest.raw->GetRequestId();
    m_requestId = requestId;
    {
        std::lock_guard<std::mutex> lck(m_rawMutex);
        m_raw = nullptr;
    }
    if (ret == URPC_RETURN_ERROR) {
        LOGE(TAG, "Execute error. errcode %d stubId %d cmdId %d requestId %d", ret, m_stubId, m_cmdId,
            m_requestId);
        if (!m_session->IsCmdReplied(m_cmdId)) {
            timeOut = GetRemainingTimeOut(option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime));
            if (timeOut == 0) {
                ReportError(URPC_RETURN_TIMEOUT);
            } else {
                ReportError(URPC_RETURN_ERROR);
            }
        }
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t RawCallbackRequestCmd::GetCmdId()
{
    return m_cmdId;
}

int32_t RawCallbackRequestCmd::Reset()
{
    UrpcDeleteReplyCbByRequestId(m_requestId);
    LOGE(TAG, "Trigger retrans, cmdId:%d", m_cmdId);
    m_session->AddRetransTimes();
    return 0;
}

void RawCallbackRequestCmd::ErrorProcess(int32_t errCode)
{
    std::lock_guard<std::mutex> lck(m_rawMutex);
    if (m_raw != nullptr) {
        m_raw->ErrorProcess(errCode);
    }
    m_status = errCode;
    ReportError(errCode);
    LOGE(TAG, "Handle error. errcode %d stubId %d cmdId %d requestId %d", errCode, m_stubId, m_cmdId,
        m_requestId);
}

void RawCallbackRequestCmd::ReportError(int32_t errCode)
{
    (void)m_userFunc(nullptr, 0, m_stub, m_cmdId, errCode);
}

void RawCallbackRequestCmd::OnError(int32_t requestId, int32_t status, void *arg)
{
    Session *session = (Session *)arg;
    std::shared_ptr<RawCallbackRequestCmd> cmd =
        std::dynamic_pointer_cast<RawCallbackRequestCmd>(session->GetCmdByRequestId(requestId));
    if (!cmd) {
        LOGE(TAG, "failed to get cmd. requestId %d status:%d", requestId, status);
        return;
    }
    cmd->ErrorProcess(status);
    session->CleanByCmdId(cmd->GetCmdId());
}
}
