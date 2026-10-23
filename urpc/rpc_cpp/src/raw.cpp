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

#include "urpc.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
#include "id_map.h"

namespace Urpc {
using namespace std::chrono;
using std::this_thread::sleep_for;
constexpr char TAG[] = "NSTACKX_URPC_RAW";
/* 48*1350-64=64736 */
constexpr uint32_t RAW_DATA_SLICE_SIZE = 64736;

ClientRaw::ClientRaw(int32_t sessionId, StubOption option, Stub *stub, uint32_t priority)
    : m_sessionId(sessionId), m_option(option), m_stub(stub), m_priority(priority)
{}

ClientRaw::ClientRaw(int32_t sessionId, int32_t requestId, StubOption option,
    Stub *stub, bool resumeSwitch, uint32_t priority)
    : m_resumeSwitch(resumeSwitch), m_sessionId(sessionId), m_requestId(requestId),
    m_option(option), m_stub(stub), m_priority(priority)
{}

int32_t ClientRaw::Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize)
{
    return Start(ctx, func, funcName, totalSize, nullptr, 0, (void *)OnError, (void *)this, 0);
}

int32_t ClientRaw::Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize,
    const uint8_t *buffer, uint32_t len)
{
    return Start(ctx, func, funcName, totalSize, buffer, len, (void *)OnError, (void *)this, 0);
}

int32_t ClientRaw::Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize,
    const uint8_t *buffer, uint32_t len, void *onError, void *onErrorArg, int32_t cmdId)
{
    if (m_isStartTimeSet.exchange(true) == false) {
        m_startTime = steady_clock::now();
    }
    (void)ctx;
    m_status = URPC_RETURN_SUCCESS;
    m_dataType = URPC_DATA_TYPE_IOSTREAM;
    m_funcName = funcName;
    m_sessionId = m_stub->GetSessionId();
    m_totalSize = totalSize;
    m_streamIndex = 0;
    m_offset = 0;
    m_pauseOffset = 0;
    m_isSge0Send = false;
    m_isCallback = (func != nullptr) ? true : false;

    int32_t ret = ResumeInit(buffer, len, cmdId, onError, onErrorArg);
    if (ret != URPC_RETURN_SUCCESS) {
        if (ret != URPC_RETURN_PAUSE_REQ) {
            UrpcDeleteRequestIdNode(m_requestId);
            UrpcDeleteNotifyCbByRequestId(m_requestId);
        }
        LOGE(TAG, "failed to resume init. ret:%d sessionId %d requestId %d", ret, m_sessionId, m_requestId);
        return ret;
    }
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.timeOut = GetRemainingTimeOut(m_option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime));
    callBuffer.dataType = m_dataType;
    callBuffer.totalSize = totalSize;
    callBuffer.priority = m_priority;
    if (m_resumeSwitch && IsRetransSwitchOn()) {
        callBuffer.isResume = 1;
        callBuffer.tokenId = m_tid;
        callBuffer.workerId = m_wid;
    }
    if (UrpcSendStreamStartNode(&callBuffer, func, static_cast<void *>(m_stub)) != NSTACKX_EOK) {
        LOGE(TAG, "failed to send the start node of the stream. sessionId %d requestId %d", m_sessionId, m_requestId);
        UrpcDeleteRequestIdNode(m_requestId);
        UrpcDeleteNotifyCbByRequestId(m_requestId);
        return URPC_RETURN_ERROR;
    }

    ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    LOGI(TAG, "Client raw started successfully. sessionId %d requestId %d totalSize:%u timeout:%u", m_sessionId,
        m_requestId, m_totalSize.load(), m_option.GetTimeOut());
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::Start(RequestCtx ctx, ReplyCallBack func, StubRequest &request)
{
    return Start(ctx, func, request, (void *)OnError, (void *)this, 0);
}

int32_t ClientRaw::Start(RequestCtx ctx, ReplyCallBack func, const StubRequest &request, void *onError,
    void *onErrorArg, int32_t cmdId)
{
    if (m_isStartTimeSet.exchange(true) == false) {
        m_startTime = steady_clock::now();
    }
    m_status = URPC_RETURN_SUCCESS;
    m_dataType = URPC_DATA_TYPE_SPECIAL_STREAM;
    m_funcName = request.funcName;
    m_sessionId = m_stub->GetSessionId();
    UrpcCallBuffer callBuffer = {};
    m_requestId = Urpc::GetRequestId();
    InitUrpcCallBufferByStubRequest(request, callBuffer, m_sessionId, m_requestId, m_option.GetTimeOut(),
        URPC_DATA_TYPE_SPECIAL_STREAM, request.len, 0);
    int32_t ret = DComputeCallBuffer(&callBuffer, func, m_stub);
    if (ret < 0) {
        LOGE(TAG, "failed to call buffer. sessionId %d requestId %d", m_sessionId, m_requestId);
        UrpcDeleteRequestIdNode(m_requestId);
        UrpcDeleteNotifyCbByRequestId(m_requestId);
        return URPC_RETURN_ERROR;
    }
    if (func != nullptr) {
        m_isCallback = true;
        UrpcInternal::IdMap::UpdateIdMap(m_requestId, cmdId);
    } else {
        m_stub->AddRawRequestCtx(m_requestId, ctx);
    }

    ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    if (UrpcRegisterNotifyCallback(m_sessionId, m_requestId, (NotifyCallBack)onError, onErrorArg) != NSTACKX_EOK) {
        LOGE(TAG, "failed to register notify callback. sessionId %d requestId %d", m_sessionId, m_requestId);
    }
    LOGI(TAG, "Client raw started successfully, sessionId %d, requestId %d, totalSize:%d, timeout:%u", m_sessionId,
        m_requestId, request.len, m_option.GetTimeOut());
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::SendData(const uint8_t *buffer, uint32_t len)
{
    return SendData(buffer, len, false);
}

int32_t ClientRaw::SendData(const uint8_t *buffer, uint32_t len, bool isLast)
{
    if (buffer == nullptr || m_dataType == URPC_DATA_TYPE_SPECIAL_STREAM) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t offset = 0;
    while (offset < len) {
        if ((len - offset) > RAW_DATA_SLICE_SIZE) {
            int32_t ret = SendDataSlice((buffer + offset), RAW_DATA_SLICE_SIZE, false);
            if (ret != URPC_RETURN_SUCCESS) {
                LOGE(TAG, "send data by buf failed, ret:%d sessionId %d requestId %d totalSize:%u offset:%u isLast:%d",
                    ret, m_sessionId, m_requestId, m_totalSize.load(), m_offset.load(), (int32_t)isLast);
                return ret;
            }
            offset += RAW_DATA_SLICE_SIZE;
        } else {
            int32_t ret = SendDataSlice((buffer + offset), (len - offset), isLast);
            if (ret != URPC_RETURN_SUCCESS) {
                LOGE(TAG, "send data by buf failed, ret:%d sessionId %d requestId %d totalSize:%u offset:%u isLast:%d",
                    ret, m_sessionId, m_requestId, m_totalSize.load(), m_offset.load(), (int32_t)isLast);
                return ret;
            }
            offset += (len - offset);
        }
        m_isSge0Send = true;
    }

    LOGI(TAG, "send data by buf successful. sessionId %d requestId %d totalSize:%u offset:%u isLast:%d", m_sessionId,
        m_requestId, m_totalSize.load(), m_offset.load(), (int32_t)isLast);
    if (isLast && len == 0) {
        return Stop();
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::SendData(const RawOperator read, int32_t fd)
{
    return SendData(read, fd, false);
}

int32_t ClientRaw::SendData(const RawOperator read, int32_t fd, bool isLast)
{
    uint32_t fdSize = 0;
    if (read == nullptr || fd < 0 || m_dataType == URPC_DATA_TYPE_SPECIAL_STREAM ||
        GetSizeByFd(fd, fdSize) != NSTACKX_EOK) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t offset = 0;
    uint8_t *dataBuf = new uint8_t[RAW_DATA_SLICE_SIZE];
    while (true) {
        int32_t readLen = read(dataBuf, offset, RAW_DATA_SLICE_SIZE, fd);
        int32_t ret = 0;
        if (readLen <= 0) {
            break;
        } else if ((fdSize - offset) > RAW_DATA_SLICE_SIZE) {
            ret = SendDataSlice(dataBuf, readLen, false);
        } else {
            ret = SendDataSlice(dataBuf, readLen, isLast);
        }
        if (ret != URPC_RETURN_SUCCESS) {
            delete[] dataBuf;
            LOGE(TAG, "send data by fd failed, ret:%d sessionId %d requestId %d totalSize:%u offset:%u isLast:%d",
                ret, m_sessionId, m_requestId, m_totalSize.load(), m_offset.load(), (int32_t)isLast);
            return ret;
        }
        offset += (uint32_t)readLen;
        m_isSge0Send = true;
    }
    delete[] dataBuf;
    LOGI(TAG, "send data by fd successful. sessionId %d requestId %d totalSize:%u offset:%u isLast:%d", m_sessionId,
        m_requestId, m_totalSize.load(), m_offset.load(), (int32_t)isLast);
    if (isLast && fdSize == 0) {
        return Stop();
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::SendDataSlice(const uint8_t *buffer, uint32_t len, bool isLast)
{
    int32_t ret = CheckRawStatus();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "Raw status is error, error code: %d", ret);
        return ret;
    }
    uint32_t streamIndex = m_streamIndex++;
    if ((m_isSge0Send == false && m_resumeSwitch) || (m_offset < m_pauseOffset) ||
        m_stub->GetSession()->GetStatus() != URPC_STATUS::CONNECT_SUCCESS) {
        m_offset += len;
        return URPC_RETURN_SUCCESS;
    }
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    callBuffer.len = len;
    callBuffer.buffer = buffer;
    callBuffer.totalSize = m_totalSize;
    callBuffer.offset = m_offset;
    callBuffer.priority = m_priority;
    if (m_resumeSwitch && IsRetransSwitchOn()) {
        callBuffer.isResume = 1;
        callBuffer.tokenId = m_tid;
        callBuffer.workerId = m_wid;
    }

    if (UrpcSendStreamData(&callBuffer, (uint32_t)isLast) != NSTACKX_EOK) {
        LOGE(TAG, "UrpcSendStreamData failed");
        return URPC_RETURN_ERROR;
    }
    ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    m_offset += len;
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::Stop()
{
    if (m_dataType == URPC_DATA_TYPE_SPECIAL_STREAM) {
        return URPC_RETURN_SUCCESS;
    }
    if (m_stub->GetSession()->GetStatus() != URPC_STATUS::CONNECT_SUCCESS) {
        LOGE(TAG, "invalid session status %d. sessionId %d requestId %d",
            static_cast<int32_t>(m_stub->GetSession()->GetStatus()), m_sessionId, m_requestId);
        return URPC_RETURN_SUCCESS;
    }
    uint32_t streamIndex = m_streamIndex++;
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    callBuffer.totalSize = m_totalSize;
    callBuffer.offset = m_offset;
    if (m_resumeSwitch && IsRetransSwitchOn()) {
        callBuffer.isResume = 1;
        callBuffer.tokenId = m_tid;
        callBuffer.workerId = m_wid;
    }
    if (UrpcSendStreamData(&callBuffer, 1) != NSTACKX_EOK) {
        LOGE(TAG, "failed to send the stop node of the stream. sessionId %d requestId %d totalSize:%u offset:%u",
            m_sessionId, m_requestId, m_totalSize.load(), m_offset.load());
        return URPC_RETURN_ERROR;
    }
    int32_t ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    LOGI(TAG, "Client raw stoped successfully, sessionId %d requestId %d totalSize:%u offset:%u", m_sessionId,
        m_requestId, m_totalSize.load(), m_offset.load());
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::GetResponse(uint8_t **buffer, uint32_t *dataLen)
{
    if (buffer == nullptr || dataLen == nullptr) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t isLast = 0;
    int32_t ret = 0;
    ret = CheckRawStatus();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "Raw status is error, error code:%d sessionId %d requestId %d", ret, m_sessionId, m_requestId);
        return ret;
    }
    
    ret = UrpcGetResponseData(m_requestId, buffer, dataLen,
        GetRemainingTimeOut(m_option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime)), &isLast);
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to get response, ret:%d sessionId %d requestId %d", ret, m_sessionId, m_requestId);
        return ret;
    }
    m_isStartTimeSet = false;
    m_stub->EraseRawRequestId(m_requestId);
    LOGI(TAG, "get response successful, sessionId %d requestId %d", m_sessionId, m_requestId);
    return URPC_RETURN_SUCCESS;
}

int32_t ClientRaw::GetSessionId()
{
    return m_sessionId;
}

int32_t ClientRaw::GetRequestId()
{
    return m_requestId;
}

void ClientRaw::ErrorProcess(int32_t errCode)
{
    OnError(m_requestId, errCode, (void *)this);
}

void ClientRaw::OnError(int32_t requestId, int32_t status, void *arg)
{
    ClientRaw *raw = (ClientRaw *)arg;
    raw->m_status = status;
    LOGE(TAG, "requestId %d status %d", requestId, status);
    return;
}

void ClientRaw::IdMapAndNotifyInit(int32_t requestId, int32_t cmdId, void *onError, void *onErrorArg)
{
    if (m_isCallback) {
        UrpcInternal::IdMap::UpdateIdMap(requestId, cmdId);
    } else {
        RequestCtx ctx = {};
        m_stub->AddRawRequestCtx(requestId, ctx);
    }
    if (UrpcRegisterNotifyCallback(m_sessionId, requestId, (NotifyCallBack)onError, onErrorArg) != NSTACKX_EOK) {
        LOGE(TAG, "failed to register notify callback. sessionId %d requestId %d", m_sessionId, requestId);
    }
}

int32_t ClientRaw::ResumeInit(const uint8_t *buffer, uint32_t len, int32_t cmdId, void *onError, void *onErrorArg)
{
    if (!m_resumeSwitch || !IsRetransSwitchOn() || buffer == nullptr || len == 0) {
        m_requestId = Urpc::GetRequestId();
        IdMapAndNotifyInit(m_requestId, cmdId, onError, onErrorArg);
        return URPC_RETURN_SUCCESS;
    }
    int32_t ret = URPC_RETURN_SUCCESS;
    bool isResume = false;
    UrpcInternal::IdMap::ResumeData data = {};
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.totalSize = m_totalSize;
    callBuffer.dataType = m_dataType;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.buffer = buffer;
    callBuffer.isResume = 1;
    callBuffer.priority = m_priority;
    if (len > RAW_DATA_SLICE_SIZE) {
        callBuffer.len = RAW_DATA_SLICE_SIZE;
    } else {
        callBuffer.len = len;
    }
    if (m_requestId >= 0 && UrpcInternal::IdMap::GetResumeDataByRequestId(m_requestId, data) == NSTACKX_EOK) {
        if (data.isResponse) {
            m_stub->EraseRawRequestId(m_requestId);
            UrpcDeleteNotifyCbByRequestId(m_requestId);
            UrpcInternal::IdMap::EraseResumeDataByRequestId(m_requestId);
        } else {
            IdMapAndNotifyInit(m_requestId, cmdId, onError, onErrorArg);
            callBuffer.requestId = m_requestId;
            callBuffer.tokenId = data.tid;
            callBuffer.workerId = data.wid;
            callBuffer.timeOut = GetRemainingTimeOut(m_option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime));
            uint32_t offset;
            ret = UrpcGetRequestOffset(&callBuffer, &offset);
            if (ret == URPC_RETURN_SUCCESS) {
                isResume = true;
                if (offset >= m_totalSize) {
                    offset = 0;
                }
                m_pauseOffset = offset;
            } else if (ret != URPC_RETURN_CONTINUOUS_ERROR && ret < URPC_RETURN_SUCCESS) {
                isResume = true;
                UrpcDeleteNotifyCbByRequestId(m_requestId);
            } else {
                m_stub->EraseRawRequestId(m_requestId);
                UrpcDeleteNotifyCbByRequestId(m_requestId);
            }
            LOGI(TAG, "get request offset done. ret:%d sessionId %d requestId %d tid:%llu wid:%u offset:%u",
                ret, callBuffer.serviceId, callBuffer.requestId, data.tid, data.wid, m_pauseOffset.load());
        }
    }
    if (!isResume) {
        m_requestId = Urpc::GetRequestId();
        IdMapAndNotifyInit(m_requestId, cmdId, onError, onErrorArg);
        callBuffer.serviceId = m_sessionId;
        callBuffer.requestId = m_requestId;
        callBuffer.timeOut = GetRemainingTimeOut(m_option.GetTimeOut(), (uint32_t)GetDurationInMs(m_startTime));
        ret = UrpcGetWorkerTokenId(&callBuffer, &data.wid, &data.tid);
        if (ret == URPC_RETURN_SUCCESS) {
            data.priority = m_priority;
            UrpcInternal::IdMap::UpdateIdMap(m_requestId, data);
        } else {
            UrpcDeleteNotifyCbByRequestId(m_requestId);
        }
        LOGI(TAG, "get request wid and tid. ret:%d sessionId %d requestId %d  tid:%llu wid:%u",
            ret, callBuffer.serviceId, callBuffer.requestId, data.tid, data.wid);
        // Cannot resume when failed to get the tid and wid.
        if (ret == URPC_RETURN_PAUSE_REQ || ret == URPC_RETURN_CONTINUOUS_ERROR) {
            ret = URPC_RETURN_RESUME_TRANSMIT_ERROR;
        }
    }
    m_tid = data.tid;
    m_wid = data.wid;
    return ret;
}

int32_t ClientRaw::CheckRawStatus()
{
    if (m_status != URPC_RETURN_SUCCESS) {
        return m_status;
    } else if (GetDurationInMs(m_startTime) >= (int32_t)m_option.GetTimeOut()) {
        return URPC_RETURN_TIMEOUT;
    } else if (!m_isCallback && m_stub->IsRequestCancel(m_requestId)) {
        return URPC_RETURN_CANCEL;
    } else {
        return URPC_RETURN_SUCCESS;
    }
}

int32_t ClientRaw::TickCalls()
{
    while (true) {
        int32_t ret = DComputeTickCalls(m_sessionId, m_requestId);
        if (ret == NSTACKX_EOK) {
            break;
        } else if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            ret = CheckRawStatus();
            if (ret == URPC_RETURN_SUCCESS) {
                sleep_for(milliseconds(1));
                continue;
            }
            if (ret != URPC_RETURN_PAUSE_REQ) {
                UrpcRemoveDataNode(m_sessionId, m_requestId);
                UrpcDeleteRequestIdNode(m_requestId);
                UrpcDeleteNotifyCbByRequestId(m_requestId);
            }
            LOGE(TAG, "Raw status is error, error code: %d sessionId %d requestId %d", ret, m_sessionId,
                m_requestId);
            return ret;
        } else {
            LOGE(TAG, "failed to tick calls. sessionId %d requestId %d", m_sessionId, m_requestId);
            return URPC_RETURN_ERROR;
        }
    }
    return URPC_RETURN_SUCCESS;
}
}