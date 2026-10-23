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

constexpr char TAG[] = "NSTACKX_URPC_STREAM";

namespace Urpc {
using namespace std::chrono;
using std::this_thread::sleep_for;

ClientStream::ClientStream(int32_t sessionId, StubOption option)
    : m_sessionId(sessionId), m_option(option)
{}

int32_t ClientStream::Start(const std::string &funcName)
{
    m_streamIndex = 1;
    m_dataType = URPC_DATA_TYPE_STREAM;
    m_funcName = funcName;
    m_requestId = GetRequestId();
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.dataType = m_dataType;
    if (UrpcSendStreamStartNode(&callBuffer, nullptr, nullptr) != 0) {
        LOGE(TAG, "failed to send the start node of the stream.");
        UrpcDeleteRequestIdNode(m_requestId);
        UrpcDeleteNotifyCbByRequestId(m_requestId);
        return URPC_RETURN_ERROR;
    }
    int32_t ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientStream::Start(const StubRequest &request)
{
    UrpcCallBuffer callBuffer = {};
    m_dataType = URPC_DATA_TYPE_SPECIAL_STREAM;
    m_funcName = request.funcName;
    m_requestId = GetRequestId();
    InitUrpcCallBufferByStubRequest(request, callBuffer, m_sessionId, m_requestId, m_option.GetTimeOut(),
        URPC_DATA_TYPE_SPECIAL_STREAM);
    int32_t ret = DComputeCallBuffer(&callBuffer, nullptr, nullptr);
    if (ret < 0) {
        LOGE(TAG, "failed to call buffer. sessionId %d requestId %d", m_sessionId, m_requestId);
        UrpcDeleteRequestIdNode(m_requestId);
        UrpcDeleteNotifyCbByRequestId(m_requestId);
        return URPC_RETURN_ERROR;
    }
    ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientStream::SendData(const uint8_t *buffer, uint32_t len)
{
    if (m_streamIndex == 0 || buffer == nullptr || len == 0 || m_dataType == URPC_DATA_TYPE_SPECIAL_STREAM) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t streamIndex = m_streamIndex++;
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    callBuffer.len = len;
    callBuffer.buffer = buffer;
    if (UrpcSendStreamData(&callBuffer, 0) != NSTACKX_EOK) {
        return URPC_RETURN_ERROR;
    }
    int32_t ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientStream::Stop()
{
    if (m_dataType == URPC_DATA_TYPE_SPECIAL_STREAM) {
        return URPC_RETURN_SUCCESS;
    }
    uint32_t streamIndex = m_streamIndex;
    m_streamIndex = 0;
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.funcName = m_funcName.c_str();
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    callBuffer.len = 0;
    callBuffer.buffer = nullptr;
    if (UrpcSendStreamData(&callBuffer, 1) != NSTACKX_EOK) {
        LOGE(TAG, "failed to send the stop node of the stream.");
        return URPC_RETURN_ERROR;
    }
    int32_t ret = TickCalls();
    if (ret != URPC_RETURN_SUCCESS) {
        LOGE(TAG, "failed to TickCalls, ret: %d", ret);
        return ret;
    }
    m_streamIndex = 0;
    return URPC_RETURN_SUCCESS;
}

int32_t ClientStream::GetResponse(uint8_t **buffer, uint32_t *dataLen)
{
    if (buffer == nullptr || dataLen == nullptr) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t isLast = 0;
    int32_t ret = UrpcGetResponseData(m_requestId, buffer, dataLen, m_option.GetTimeOut(), &isLast);
    if (ret != URPC_RETURN_SUCCESS) {
        return ret;
    }
    if (isLast == 1) {
        return URPC_RETURN_ERROR;
    }
    return URPC_RETURN_SUCCESS;
}

int32_t ClientStream::TickCalls()
{
    steady_clock::time_point start = steady_clock::now();
    while (true) {
        int32_t ret = DComputeTickCalls(m_sessionId, m_requestId);
        if (ret == NSTACKX_EOK) {
            break;
        } else if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            if (GetDurationInMs(start) >= (int32_t)m_option.GetTimeOut()) {
                LOGE(TAG, "tick calls timed out. sessionId %d requestId %d", m_sessionId, m_requestId);
                UrpcRemoveDataNode(m_sessionId, m_requestId);
                UrpcDeleteRequestIdNode(m_requestId);
                UrpcDeleteNotifyCbByRequestId(m_requestId);
                return URPC_RETURN_TIMEOUT;
            }
            sleep_for(milliseconds(1));
            continue;
        } else {
            LOGE(TAG, "failed to tick calls. sessionId %d requestId %d", m_sessionId, m_requestId);
            return URPC_RETURN_ERROR;
        }
    }
    return URPC_RETURN_SUCCESS;
}

ServerStream::ServerStream(int32_t sessionId, int32_t requestId, uint32_t dataType)
    : m_sessionId(sessionId), m_requestId(requestId), m_dataType(dataType)
{}

int32_t ServerStream::SendData(const uint8_t *buffer, uint32_t len)
{
    if (buffer == nullptr || len == 0) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t streamIndex = m_streamIndex++;
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    callBuffer.len = len;
    callBuffer.buffer = buffer;
    return SendResponseData(&callBuffer);
}

int32_t ServerStream::Stop()
{
    uint32_t streamIndex = m_streamIndex;
    m_streamIndex = 0;
    UrpcCallBuffer callBuffer = {};
    callBuffer.serviceId = m_sessionId;
    callBuffer.requestId = m_requestId;
    callBuffer.dataType = m_dataType;
    callBuffer.streamIndex = streamIndex;
    return UrpcSendResponseFinish(&callBuffer);
}

int32_t ServerStream::GetRequest(uint8_t **buffer, uint32_t *dataLen)
{
    if (buffer == nullptr || dataLen == nullptr) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    uint32_t isLast = 0;
    bool timeOutFlag = false;
    steady_clock::time_point start = steady_clock::now();
    while (UrpcGetRequestData(m_requestId, buffer, dataLen, &isLast) != 0) {
        if (GetDurationInMs(start) >= (int32_t)SLEEP_TIME_MAX) {
            timeOutFlag = true;
            break;
        }
        sleep_for(milliseconds(1));
    }
    if (isLast == 1 || timeOutFlag) {
        return URPC_RETURN_ERROR;
    }
    return URPC_RETURN_SUCCESS;
}
}
