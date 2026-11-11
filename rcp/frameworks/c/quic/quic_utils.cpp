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

#include <arpa/inet.h>
#include <unistd.h>
#include "quic_utils.h"
#include "quic_log.h"
#include "quic_dns.h"
#include "securec.h"

static constexpr size_t HEX_CHARS_PER_BYTE = 2;

struct ErrorMap {
    EAT_ErrorCode earError;
    Rcp_QuicErrorCode rcpError;
};

static ErrorMap g_errorMap[] = {
    {EAT_ERROR_CODE_SUCCESS, RCP_QUIC_ERROR_CODE_SUCCESS},
    {EAT_ERROR_CODE_INVALID_PARAM, RCP_QUIC_ERROR_CODE_INVALID_PARAM},
    {EAT_ERROR_CODE_INVALID_STATE, RCP_QUIC_ERROR_CODE_INVALID_STATE},
    {EAT_ERROR_CODE_OUT_OF_MEM, RCP_QUIC_ERROR_CODE_OUT_OF_MEM},
    {EAT_ERROR_CODE_CLOSE_FROM_PEER, RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER},
    {EAT_ERROR_CODE_HANDSHAKE_TIMEOUT, RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT},
    {EAT_ERROR_CODE_NETWORK_IDLE_TIMEOUT, RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT},
    {EAT_ERROR_CODE_SEND_PENDING, RCP_QUIC_ERROR_CODE_SEND_PENDING},
    {EAT_ERROR_CODE_FINALIZE_PENDING, RCP_QUIC_ERROR_CODE_FINALIZE_PENDING},
    {EAT_ERROR_CODE_NETWORK_UNREACHABLE, RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE},
    {EAT_ERROR_CODE_ENCRYPT_ERROR, RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR},
    {EAT_ERROR_CODE_BUFFER_TOO_SMALL, RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL},
    {EAT_ERROR_CODE_EAGAIN, RCP_QUIC_ERROR_CODE_EAGAIN},
    {EAT_ERROR_CODE_CANCELED_BY_USER, RCP_QUIC_ERROR_CODE_FAILED},
    {EAT_ERROR_CODE_CONFLICT_TPGN, RCP_QUIC_ERROR_CODE_FAILED},
    {EAT_ERROR_CODE_STREAM_CLOSED, RCP_QUIC_ERROR_CODE_STREAM_CLOSED},
    {EAT_ERROR_INVALID_FRAME, RCP_QUIC_ERROR_INVALID_FRAME},
    {EAT_ERROR_CODE_NOT_FOUND, RCP_QUIC_ERROR_CODE_FAILED},
    {EAT_ERROR_CODE_FAILED, RCP_QUIC_ERROR_CODE_FAILED},
    {EAT_ERROR_CODE_STREAM_PEER_SEND_ABORTED, RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED},
    {EAT_ERROR_CODE_STREAM_PEER_RECEIVE_ABORTED, RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED},
};

Rcp_QuicErrorCode ConvertEatErrorToQuicError(EAT_ErrorCode eatError)
{
    for (const auto &m : g_errorMap) {
        if (m.earError == eatError) {
            return m.rcpError;
        }
    }
    return RCP_QUIC_ERROR_CODE_FAILED;
}

std::string EatAddrToString(const EAT_Addr *addr)
{
    if (addr == nullptr) {
        return "";
    }

    char ipStr[INET6_ADDRSTRLEN] = {0};

    if (addr->ip.sa_family == AF_INET) {
        const struct sockaddr_in *ipv4 = &addr->ipv4;
        if (inet_ntop(AF_INET, &ipv4->sin_addr, ipStr, sizeof(ipStr)) == nullptr) {
            QUIC_LOGE("EatAddrToString: Failed to convert IPv4 address");
            return "";
        }
    } else if (addr->ip.sa_family == AF_INET6) {
        const struct sockaddr_in6 *ipv6 = &addr->ipv6;
        if (inet_ntop(AF_INET6, &ipv6->sin6_addr, ipStr, sizeof(ipStr)) == nullptr) {
            QUIC_LOGE("EatAddrToString: Failed to convert IPv6 address");
            return "";
        }
    } else {
        QUIC_LOGE("EatAddrToString: Unknown address family: %d", addr->ip.sa_family);
        return "";
    }

    return std::string(ipStr);
}

std::string BytesToHex(const uint8_t *data, size_t len)
{
    if (data == nullptr || len == 0) {
        return "";
    }

    if (len > MAX_BYTES_TO_HEX_LEN) {
        len = MAX_BYTES_TO_HEX_LEN;
    }

    std::string hexStr;
    hexStr.reserve(len * HEX_CHARS_PER_BYTE);
    for (size_t i = 0; i < len; i++) {
        char buf[HEX_BUF_SIZE];
        int ret = snprintf_s(buf, sizeof(buf), sizeof(buf) - 1, "%02x", data[i]);
        if (ret < 0) {
            continue;
        }
        hexStr += buf;
    }

    return hexStr;
}

static void EatLogOutputFunc(EAT_LogLevel level, const char *logStr)
{
    (void)level;
    (void)logStr;
}

static void EatIoLogOutputFunc(unsigned int level, const char *logStr)
{
    (void)level;
    (void)logStr;
}

QuicConnectionWorker::QuicConnectionWorker() : workerPool(nullptr), ioOps(nullptr)
{
    QUIC_LOGI("QuicConnectionWorker: Initializing EAT globally");

    EAT_LogSetLevel(EAT_LOG_LVL_DETAIL);
    EAT_LogSetOutputFunc(EatLogOutputFunc);

    EAT_DataPathConfig dataPathConfig = {};
    dataPathConfig.coreMask = nullptr;
    dataPathConfig.mtu = DEFAULT_MTU;
    dataPathConfig.enableDiscoverMtu = true;
    dataPathConfig.ownThread = true;
    dataPathConfig.level = EAT_LOG_LVL_DETAIL;
    dataPathConfig.logFunc = EatIoLogOutputFunc;

    ioOps = EAT_GetIoOps(EAT_IO_TYPE_SOCKET);
    if (ioOps == nullptr || ioOps->dataPathInitialize == nullptr) {
        QUIC_LOGE("QuicConnectionWorker: Failed to get IO ops");
        return;
    }

    EAT_ErrorCode ret = ioOps->dataPathInitialize(&dataPathConfig);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("QuicConnectionWorker: Failed to initialize data path, error: %d", ret);
        ioOps = nullptr;
        return;
    }

    EAT_WorkerPoolConfig workerPoolConfig = {};
    workerPoolConfig.coreMask = nullptr;
    workerPoolConfig.needsCreateThread = true;
    const char *workerCoreMask = WORKER_CORE_MASK;
    workerPoolConfig.coreMask = const_cast<char *>(workerCoreMask);

    ret = EAT_WorkerPoolInitialize(&workerPoolConfig, &workerPool);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("QuicConnectionWorker: Failed to initialize worker pool, error: %d", ret);
        if (ioOps->dataPathUnInitialize) {
            ioOps->dataPathUnInitialize();
        }
        ioOps = nullptr;
        return;
    }

    QUIC_LOGI("QuicConnectionWorker: EAT initialized successfully");
}

QuicConnectionWorker::~QuicConnectionWorker()
{
    QUIC_LOGI("QuicConnectionWorker: Deinitializing EAT globally");
    EAT_WorkerPoolUninitialize(workerPool);
    workerPool = nullptr;
    if (ioOps != nullptr && ioOps->dataPathUnInitialize != nullptr) {
        ioOps->dataPathUnInitialize();
        ioOps = nullptr;
    }
    QUIC_LOGI("QuicConnectionWorker: EAT deinitialized successfully");
}

EAT_Worker *QuicConnectionWorker::GetWorker()
{
    if (workerPool == nullptr) {
        QUIC_LOGE("QuicConnectionWorker::GetWorker: EAT not initialized");
        return nullptr;
    }
    return EAT_WorkerPoolGetWorker(workerPool, 0);
}

EAT_IoOps *QuicConnectionWorker::GetIoOps()
{
    if (ioOps == nullptr) {
        QUIC_LOGE("QuicConnectionWorker::GetIoOps: EAT not initialized");
        return nullptr;
    }
    return ioOps;
}

QuicConnectionWorker &QuicConnectionWorker::GetInstance()
{
    static QuicConnectionWorker worker;
    return worker;
}

void FreeQuicSlistInternal(Rcp_QuicSlist *list)
{
    while (list != nullptr) {
        Rcp_QuicSlist *next = list->next;
        if (list->data != nullptr) {
            free(list->data);
            list->data = nullptr;
        }
        free(list);
        list = next;
    }
}

void HMS_Rcp_QuicFreeSlist(Rcp_QuicSlist *list)
{
    FreeQuicSlistInternal(list);
}

static bool HasInternetPermissionInternal()
{
    int testSock = socket(AF_INET, SOCK_STREAM, 0);
    if (testSock < 0 && errno == EPERM) {
        QUIC_LOGE("make tcp testSock failed errno is %d %s", errno, strerror(errno));
        return false;
    }
    if (testSock > 0) {
        if (close(testSock) < 0) {
            QUIC_LOGE("close test socket: %d error, errno: %d", testSock, errno);
        }
    }
    return true;
}

bool HasInternetPermission()
{
    static bool permission = HasInternetPermissionInternal();
    return permission;
}