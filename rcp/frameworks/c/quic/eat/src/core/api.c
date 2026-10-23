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

#include "api.h"

#include <unistd.h>

#include "connection.h"
#include "defines.h"
#include "platform_mutex.h"
#include "securec.h"
#include "binding.h"
#include "clock.h"
#include "generic_proto.h"
#include "stream.h"
#include "worker.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_API
#define EAT_DATAGRAM_SIZE_MAX 1200

#define EAT_PERCENT_BASE 100
#define BYTE_BITS 8

#define EAT_SINGLE_SEND_MAX_IO_VEC_COUNT 1024
#define EAT_DEFAULT_PROTO EAT_PROTO_GENERIC

#define EAT_SINGLE_SEND_MAX_STREAM_DATA (16 * 1024 * 1024)  // 16M Bytes

#define EAT_DELETE_SOCKET_RETRY_TIME 30
#define EAT_DELETE_SOCKET_RETRY_INTERVAL_US 10000

#define EAT_ACK_FREQUENCY_MIN 2

static EAT *EAT_DoCreate(EAT_Role role)
{
    EAT *e = calloc(1, sizeof(EAT));
    if (e == NULL) {
        EAT_LOG_ERR("EAT calloc failed");
        return NULL;
    }

    if (EAT_ProtoInit(EAT_DEFAULT_PROTO, &e->proto) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("Failed to init default protocol for eat role %d", (int)role);
        goto FREE_EAT;
    }

    EAT_Binding *b = EAT_BindingCreate(role);
    if (b == NULL) {
        EAT_LOG_ERR("EAT binding create failed");
        goto UNINIT_PROTO;
    }

    e->taskQueue = EAT_LockFreeQueueCreate(EAT_TASK_QUEUE_SIZE);
    if (e->taskQueue == NULL) {
        goto DESTROY_BINDING;
    }
    uint32_t size = (role == EAT_LISTENER) ? g_eachListenerPktQueueSize : g_eachConnectionPktQueueSize;
    EAT_LOG_DTL("EAT role:%d, create queue size:%u", role, size);
    e->recvQueue = EAT_LockFreeQueueCreate(size);
    if (e->recvQueue == NULL) {
        EAT_LOG_ERR("EAT EAT_LockFreeQueueCreate failed");
        goto DESTROY_TASK_QUEUE;
    }

    e->binding = b;
    e->conn = NULL;
    e->role = role;
    e->stats.ccAlgorithm = EAT_DEFAULT_CONGESTION_CONTROL_ALGORITHM;
    (void)PlatMutexInit(&e->statsMutex, false);
    return e;

DESTROY_TASK_QUEUE:
    EAT_LockFreeQueueDestroy(e->taskQueue);
DESTROY_BINDING:
    (void)EAT_BindingDestroy(b);
UNINIT_PROTO:
    EAT_ProtoUninit(&e->proto);
FREE_EAT:
    free(e);
    return NULL;
}

EAT_EXPORT void EAT_ConfigGetDefault(EAT_Config *config)
{
    if (!config) {
        EAT_LOG_WARN("Invalid parameter, config is NULL");
        return;
    }

    (void)memset_s(config, sizeof(EAT_Config), 0, sizeof(EAT_Config));
    config->handshakeTimeoutMs = EAT_DEFAULT_HANDSHAKE_TIMEOUT_MS;
    config->handshakePtoTimeoutMs = EAT_HANDSHAKE_PHASE_PTO_TIMEOUT_MS;
    config->certVerifyClient = false;
    config->disableEncrypt = false;
    config->ccAlgorithm = EAT_DEFAULT_CONGESTION_CONTROL_ALGORITHM;
    config->enableDiscoverMtu = false;
    config->updateRangeWithPeerKnowsLargestAck = true;
    config->keepAliveTimeoutMs = EAT_DEFAULT_NETWORK_IDLE_TIMEOUT_MS;
    config->initialReceiveWindow = EAT_DEFAULT_INITIAL_RECEIVE_WINDOW;
    config->initialMaxStreamDataBidiLocal = EAT_STREAM_DEFAULT_RECV_WINDOW;
    config->initialMaxStreamDataBidiRemote = EAT_STREAM_DEFAULT_RECV_WINDOW;
    config->initialMaxStreamDataUni = EAT_STREAM_DEFAULT_RECV_WINDOW;
    config->initialMaxStreamsBidi = EAT_DEFAULT_MAX_STREAMS_PER_CONNECTION;
    config->initialMaxStreamsUni = EAT_DEFAULT_MAX_STREAMS_PER_CONNECTION;
    config->alpn = "urma";
    config->protocol = EAT_PROTOCOL_URMA;
}

EAT_EXPORT EAT *EAT_Create(EAT_Role role)
{
    if (role != EAT_CLIENT && role != EAT_LISTENER) {
        if (role == EAT_SERVER) {
            EAT_LOG_WARN("eat server should create by listener.");
        } else {
            EAT_LOG_WARN("Create unkown EAT type failed.");
        }
        return NULL;
    }

    return EAT_DoCreate(role);
}

static void EAT_ReleaseRecvQueue(EAT *e)
{
    while (true) {
        EAT_Packet *packet;
        uint32_t cnt = EAT_LockFreeQueueDequeue(e->recvQueue, (void **)&packet, 1);
        if (cnt == 0) {
            break;
        }
        e->ioHandler.freeReceivedPacket(e->ioHandler.io, packet);
    }
    EAT_LockFreeQueueDestroy(e->recvQueue);
}

uint64_t EAT_GetConnSrcId(EAT_BaseConnection *conn)
{
    if (conn == NULL) {
        return 0;
    }

    return EAT_GetConnSrcCid(EAT_ConnectionCast(conn));
}

void EAT_FreePrivateKeyAndCert(EAT *eat)
{
    size_t strLen = 0;
    if (eat->certString != NULL) {
        strLen = strlen(eat->certString) + 1;
        (void)memset_s(eat->certString, strLen, 0, strLen);
        free(eat->certString);
        eat->certString = NULL;
    }

    if (eat->privateKeyString != NULL) {
        strLen = strlen(eat->privateKeyString) + 1;
        (void)memset_s(eat->privateKeyString, strLen, 0, strLen);
        free(eat->privateKeyString);
        eat->privateKeyString = NULL;
    }
}

void EAT_TryDeleteSocket(EAT *eat)
{
    if (eat->ioOps.deleteSocket == NULL) {
        return;
    }

    int retry = EAT_DELETE_SOCKET_RETRY_TIME;
    EAT_ErrorCode ret;
    do {
        ret = eat->ioOps.deleteSocket(eat->ioHandler.io);
        if (ret != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_DTL("delete socket failed: %d, retry", ret);
            usleep(EAT_DELETE_SOCKET_RETRY_INTERVAL_US);
        }
    } while (ret != EAT_ERROR_CODE_SUCCESS && retry-- > 0);

    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("delete socket failed, error code %d", ret);
    }
}

EAT_EXPORT void EAT_Destroy(EAT *eat)
{
    if (eat == NULL) {
        EAT_LOG_WARN("Invalid parameter, eat is NULL");
        return;
    }

    if (eat->state.isFinalized == 0) {
        EAT_LOG_FATAL("eat:%lu destroy without Finalize", EAT_GetConnSrcId(eat->conn));
    }

    if (eat->conn != NULL) {
        free(eat->conn);
        eat->conn = NULL;
    }

    if (eat->ioHandler.io != NULL) {
        EAT_TryDeleteSocket(eat);
        eat->ioHandler.io = NULL;
    }

    EAT_ReleaseRecvQueue(eat);
    EAT_ClearTasks(eat);
    PlatMutexDestroy(&eat->statsMutex);

    if (eat->binding != NULL) {
        EAT_ErrorCode rst = EAT_BindingDestroy(eat->binding);
        if (rst != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("eat:%lu destroy binding failed", EAT_GetConnSrcId(eat->conn));
        }
    }
    EAT_FreePrivateKeyAndCert(eat);
    EAT_ProtoUninit(&eat->proto);

    free(eat);
}

bool EAT_PostTask(EAT *eat, EAT_ApiTaskItem *item)
{
    uint32_t cnt = EAT_LockFreeQueueEnqueue(eat->taskQueue, (void **)&item, 1);
    if (cnt != 1) {
        EAT_LOG_WARN("task %d post failed because task queue full", (int)item->type);
        return false;
    }

    // Here we don't check whether taskQueue is empty or not. taskQueue empty is a snapshot status,
    // because taskQueue can be dequeue and enqueue at same time by APP thread and EAT worker thread.
    // think about the following status:
    // while EAT worker thread is doing dequeue taskQueue, APP post task at the same time,
    // APP thread will think taskQueue is not empty, but after dequeue done, taskQueue is empty
    // APP get out-of-date snapshot of task queue status.
    // so call eventWakeHandler not matter task queue is empty or not before enqueue.
    if (eat->eventWakeHandler.event != NULL) {
        eat->eventWakeHandler.eventWakeHandler(eat->eventWakeHandler.event, eat);
    }
    return true;
}

static inline uint32_t GetTpgnFromCid(const uint8_t *dcid, uint8_t len)
{
    if (len < (uint8_t)sizeof(uint32_t)) {
        return 0;
    }
    dcid += EAT_CID_TPGN_OFFSET_BYTES;
    uint32_t res = 0;
    res = *(uint32_t *)(void *)dcid;
    res = ntohl(res);
    return res;
}

static inline uint8_t GetTpgnFlagFromCid(const uint8_t *dcid, uint8_t len)
{
    if (len < (uint8_t)sizeof(uint32_t) + 1) {
        return 0;
    }
    dcid += sizeof(uint32_t) + EAT_CID_TPGN_OFFSET_BYTES;
    return ((*(uint8_t *)(void *)dcid) >> (BYTE_BITS - 1));
}

static EAT *EAT_ServerCreate(EAT *listenerEat, EAT_Route *route, const uint8_t *dcid, uint8_t len)
{
    if (!listenerEat || listenerEat->role != EAT_LISTENER) {
        EAT_LOG_FATAL("EAT_ServerCreate , listenerEat be null or role error");
        return NULL;
    }
    EAT *e = EAT_DoCreate(EAT_SERVER);
    if (e == NULL) {
        return NULL;
    }
    if (dcid != NULL && len > 0) {
        e->binding->originCid = (uint8_t *)malloc(len);
        if (e->binding->originCid == NULL) {
            EAT_Destroy(e);
            return NULL;
        }
        (void)memcpy_s((void *)e->binding->originCid, len, dcid, len);
        e->binding->originCidLen = len;
    }
    e->listener = listenerEat;
    e->binding->parent = listenerEat->binding;
    e->tpgn = GetTpgnFromCid(dcid, len);
    e->tpgnFlag = GetTpgnFlagFromCid(dcid, len);
    return e;
}

static EAT_ErrorCode EAT_ServerAccept(EAT *eat, EAT_Route *route)
{
    if (eat == NULL || route == NULL) {
        EAT_LOG_FATAL("EAT_ServerAccept , eat or route be null");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_ErrorCode ret =
        eat->listener->eventHandler.onAccept(eat->listener, eat, eat->listener->eventHandler.user, route);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        // if false eat's life controled by listener, APP should not call eat API; if true controled by App
        if (eat->state.isInitialized == 1U) {
            EAT_LOG_FATAL("Server EAT initialized , App Accept should return true");
        }
        if (eat->state.isFinalized == 1U) {
            EAT_LOG_FATAL("Server EAT_Finalize called, App Accept should return true");
        }
    }

    return ret;
}

static bool EAT_InitializeCheckIoIos(const EAT_IoOps *ioOps)
{
    if (ioOps->dataPathInitialize == NULL || ioOps->dataPathUnInitialize == NULL || ioOps->createSocket == NULL ||
        ioOps->deleteSocket == NULL || ioOps->allocBuffer == NULL || ioOps->freeBuffer == NULL ||
        ioOps->freeReceivedPacket == NULL || ioOps->ioSend == NULL || ioOps->ioFlush == NULL ||
        ioOps->deriveServerSocketFromListenSocket == NULL || ioOps->getMtu == NULL) {
        return false;
    }
    return true;
}

static bool EAT_InitializeCheckHandler(const EAT *eat, const EAT_ApiEventHandler *eventHandler, const EAT_IoOps *ioOps,
    const EAT_EventWakeHandler *wakeHandler)
{
    if (eventHandler == NULL || ioOps == NULL) {
        return false;
    }

    if (!EAT_InitializeCheckIoIos(ioOps)) {
        return false;
    }
    if ((eventHandler->onConnected == NULL) || (eventHandler->onError == NULL) || (eventHandler->onClosed == NULL) ||
        (eat->role == EAT_CLIENT && (eventHandler->onCertificateVerify == NULL))) {
        return false;
    }
    if (wakeHandler != NULL && (wakeHandler->event == NULL || wakeHandler->eventWakeHandler == NULL)) {
        // wakeHandler can be NULL
        return false;
    }
    return true;
}

static EAT_ErrorCode EAT_InitializeCheckConfig(EAT *eat, const EAT_Config *config, const EAT_IoOps *ioOps)
{
    if ((config->privateKeyString == NULL) || (config->certString == NULL)) {
        if (eat->role == EAT_LISTENER) {
            EAT_LOG_WARN("certificate should be set on listener");
            return EAT_ERROR_CODE_INVALID_PARAM;
        }

        if ((eat->role == EAT_CLIENT) && config->certVerifyClient) {
            EAT_LOG_WARN("certificate should be set on client when config |certVerifyClient| was set to true");
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
    }

    if ((config->headerVersion >= EAT_HEAD_VERSION_MAX) ||
        (config->headerVersion == EAT_HEAD_VERSION_UB)) {
        EAT_LOG_WARN("wrong config |headerVersion| value");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if ((config->sessionLen != 0) && (config->session == NULL)) {
        EAT_LOG_WARN("config |session| should not null while |sessionLen| is not 0");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (config->ccAlgorithm >= EAT_NUM_CONGESTION_CONTROL_TYPES) {
        EAT_LOG_WARN("wrong config |ccAlgorithm| value");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (config->statsChangeThresholdPercent > EAT_PERCENT_BASE) {
        EAT_LOG_WARN("statsChangeThresholdPercent The value ranges from 0 to 100, configuration not supported");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (config->ackFrequency != 0 && config->ackFrequency < EAT_ACK_FREQUENCY_MIN) {
        EAT_LOG_WARN("According to the protocol, the value of ackFrequency must be greater than or equal to 2");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_InitializeCheck(EAT *eat, const EAT_ApiEventHandler *eventHandler, const EAT_IoOps *ioOps,
    const EAT_EventWakeHandler *wakeHandler, const EAT_Config *config)
{
    if (eat == NULL) {
        EAT_LOG_WARN("Invalid parameter, eat is NULL");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (config == NULL) {
        EAT_LOG_WARN("config should not null");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (!EAT_InitializeCheckHandler(eat, eventHandler, ioOps, wakeHandler)) {
        EAT_LOG_WARN("Invalid parameter, handlers set failed");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (EAT_InitializeCheckConfig(eat, config, ioOps) != EAT_ERROR_CODE_SUCCESS) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (config->enableOutOfBand) {
        EAT_LOG_WARN("OutOfBand mode is only supported with DPDK");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (eat->conn != NULL || eat->state.isInitialized == 1U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_ConfigIo(EAT *eat, const EAT_IoOps *ioOps, const EAT_Config *config)
{
    eat->route = config->route;
    eat->enableBusyPoll = config->enableBusyPoll;
    eat->ioHandler.route = config->route;
    eat->ioHandler.allocBuffer = ioOps->allocBuffer;
    eat->ioHandler.freeBuffer = ioOps->freeBuffer;
    eat->ioHandler.freeReceivedPacket = ioOps->freeReceivedPacket;
    eat->ioHandler.ioSend = ioOps->ioSend;
    eat->ioHandler.ioFlush = ioOps->ioFlush;
    eat->ioHandler.getMtu = ioOps->getMtu;
    eat->ioOps = *ioOps;
}

EAT_ErrorCode EAT_InitIo(EAT *eat, const EAT_IoOps *ioOps, EAT_InitIoConfig *ioConfig)
{
    if (eat->role != EAT_SERVER) {
        EAT_SocketConfig socketConfig = {0};
        socketConfig.isBindSrcPort = eat->enableOutOfBand ? true : false;
        socketConfig.eat = eat;
        socketConfig.callbacks.unreachableHandler = EAT_UnReachable;
        socketConfig.callbacks.recvHandler = EAT_ReceivePackets;
        socketConfig.workerIdx = ioConfig->workerIdx;
        bool addr_assigned = (eat->route.localAddress.ipv4.sin_addr.s_addr != INADDR_ANY ||
            memcmp(&eat->route.localAddress.ipv6.sin6_addr, &in6addr_any, sizeof(struct in6_addr)) != 0);
        if (addr_assigned) {
            socketConfig.localAddress = &eat->route.localAddress;
        }
        if (eat->role == EAT_CLIENT) {
            socketConfig.remoteAddress = &eat->route.remoteAddress;
            if (eat->enableOutOfBand) {
                socketConfig.srcPort = ioConfig->savedState.srcPort;
            }
            socketConfig.srcTpn = 0;
        }
        EAT_ErrorCode ret = ioOps->createSocket(&socketConfig, &eat->ioHandler.io);
        if (ret != EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("create socket failed");
            return ret;
        }
        if (!addr_assigned && socketConfig.localAddress != NULL) {
            (void)memcpy_s(&eat->route.localAddress, sizeof(EAT_Addr), socketConfig.localAddress, sizeof(EAT_Addr));
            free(socketConfig.localAddress);
        }
    } else {
        if (ioOps->deriveServerSocketFromListenSocket(eat->listener->ioHandler.io, eat->route, &eat->ioHandler.io) !=
            EAT_ERROR_CODE_SUCCESS) {
            EAT_LOG_ERR("create server socket failed");
            return EAT_ERROR_CODE_FAILED;
        }
    }
    eat->isSocketCreated = true;
    return EAT_ERROR_CODE_SUCCESS;
}

static bool EAT_SetRestoreParameter(EAT_Connection *conn, EAT *eat, const EAT_Config *config)
{
    if (config->savedState->dstCid == 0 && config->savedState->srcCid == 0) {
        conn->dstCid = EAT_ConnNewRandomCid(config->tpgn, config->tpgnFlag);
        if (conn->dstCid == NULL) {
            EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(conn), "generate dst cid failed.");
            conn->state.isClosedByLocal = 1;
            return false;
        }
        conn->srcCid = EAT_ConnNewRandomCid(config->tpgn, config->tpgnFlag);
        if (conn->srcCid == NULL) {
            free(conn->dstCid);
            EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(conn), "generate src cid failed.");
            conn->state.isClosedByLocal = 1;
            return false;
        }
        goto EXIT;
    }

    EAT_ConnectionId *dstcid = (EAT_ConnectionId *)calloc(1, sizeof(EAT_ConnectionId));
    if (dstcid == NULL) {
        return false;
    }
    conn->dstCid = dstcid;
    conn->dstCid->length = sizeof(uint64_t);
    *((uint64_t *)conn->dstCid->data) = config->savedState->dstCid;

    EAT_ConnectionId *srcCid = (EAT_ConnectionId *)calloc(1, sizeof(EAT_ConnectionId));
    if (srcCid == NULL) {
        free(dstcid);
        return false;
    }
    conn->srcCid = srcCid;
    conn->srcCid->length = sizeof(uint64_t);
    *((uint64_t *)conn->srcCid->data) = config->savedState->srcCid;

EXIT:
    conn->packetSender.nextPacketNumber[EAT_PKT_NUM_SPC_APP_DATA] = config->savedState->sendPacketNumber;
    conn->packetSender.sentManager.largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA] =
        config->savedState->ackedPacketNumber;
    conn->nextSrcCidSequenceNumber = 1;
    conn->srcCid->seqNumber = 0;
    return true;
}

static EAT_ErrorCode EAT_OnErrorFailed(EAT *eat, EAT_ErrorCode errorCode, char *errorChar)
{
    EAT_MaybeNotifyError(eat, errorCode, errorChar);
    return errorCode;
}

EAT_ErrorCode EAT_ConnRestoreConnection(EAT *eat, const EAT_Config *config)
{
    EAT_Connection *conn = EAT_ConnCreate(eat->role, eat, config);
    if (conn == NULL) {
        return EAT_OnErrorFailed(eat, EAT_ERROR_CODE_OUT_OF_MEM, "close by local: create conn malloc failed");
    }

    if (!EAT_SetRestoreParameter(conn, eat, config)) {
        EAT_ConnDestroy(conn);
        free(conn);
        return EAT_OnErrorFailed(eat, EAT_ERROR_CODE_OUT_OF_MEM, "close by local: restore parameter malloc failed");
    }

    if (!EAT_ConnStartRestoreConnection(conn, eat)) {
        EAT_ConnDestroy(conn);
        free(conn);
        return EAT_OnErrorFailed(eat, EAT_ERROR_CODE_FAILED, "close by local: restore conn failed");
    }

    eat->conn = &conn->base;
    conn->state.isConnected = 1U;
    conn->state.isConnectStart = 1U;
    if (eat->eventHandler.onConnected != NULL) {
        eat->eventHandler.onConnected(eat, eat->eventHandler.user);
        EAT_UpdateStats(EAT_ConnectionCast(eat->conn));
        if (conn->base.config.enableUpdateStats && conn->base.config.processStatsPeriodMs != 0) {
            EAT_ConnSetAlarm(conn, EAT_CONN_ALARM_REPORT_STATS,
                EAT_CurrentTimeUs64() + EAT_MSTOUS(conn->base.config.processStatsPeriodMs));
        }
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CopyPrivateKeyAndCert(EAT *eat, const EAT_Config *config)
{
    const char *privateKeyString = config->privateKeyString;
    const char *certString = config->certString;

    if (eat->role == EAT_SERVER) {
        privateKeyString = eat->listener->privateKeyString;
        certString = eat->listener->certString;
    }

    if (certString != NULL && eat->certString == NULL) {
        size_t certStringLen = strlen(certString) + 1;
        eat->certString = (char *)calloc(certStringLen, sizeof(char));
        if (eat->certString == NULL) {
            goto Error;
        }
        if (strcpy_s(eat->certString, certStringLen, certString) != EOK) {
            goto Error;
        }
    }

    if (privateKeyString != NULL && eat->privateKeyString == NULL) {
        size_t privateKeyStringLen = strlen(privateKeyString) + 1;
        eat->privateKeyString = (char *)calloc(privateKeyStringLen, sizeof(char));
        if (eat->privateKeyString == NULL) {
            goto Error;
        }
        if (strcpy_s(eat->privateKeyString, privateKeyStringLen, privateKeyString) != EOK) {
            goto Error;
        }
    }

    return EAT_ERROR_CODE_SUCCESS;
Error:
    EAT_LOG_ERR("Cert or private key inner copy failed.");
    EAT_FreePrivateKeyAndCert(eat);
    return EAT_ERROR_CODE_OUT_OF_MEM;
}

static void EAT_RedirectPrivateKeyAndCert(EAT_Config *config, EAT *eat)
{
    config->certString = eat->certString;
    config->privateKeyString = eat->privateKeyString;
}

static EAT_ErrorCode EAT_BindingInitInternal(EAT *eat)
{
    EAT_ServerHandler sHandler = {
        .create = EAT_ServerCreate,
        .destroy = EAT_Destroy,
        .accept = EAT_ServerAccept,
        .receivePackets = EAT_ReceivePackets,
        .listener = eat,
    };
    uint16_t ioMtu = eat->ioHandler.getMtu();
    EAT_BindingConfig bindingConfig = {
        .ioHandler = &eat->ioHandler,
        .serverHandler = NULL,
        .mtu = EAT_MAX(EAT_MIN_MTU, ioMtu),
    };
    if (eat->role == EAT_LISTENER) {
        bindingConfig.serverHandler = &sHandler;
    }

    EAT_ErrorCode ret = EAT_BindingInitialize(eat->binding, &bindingConfig);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    eat->binding->enableOutOfBand = eat->enableOutOfBand;

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_Initialize(EAT *eat, const EAT_ApiEventHandler *eventHandler, const EAT_IoOps *ioOps,
    const EAT_EventWakeHandler *wakeHandler, const EAT_Config *config)
{
    EAT_ErrorCode ret = EAT_InitializeCheck(eat, eventHandler, ioOps, wakeHandler, config);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }
    ret = EAT_ProtoInit(EAT_HeaderVersionToProtoType(config->headerVersion), &eat->proto);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    eat->enableOutOfBand = config->enableOutOfBand;
    eat->headerVersion = config->headerVersion;

    EAT_ConfigIo(eat, ioOps, config);
    if (!config->needDelaySocketCreation) {
        EAT_InitIoConfig ioConfig = {0};
        EAT_FillInitIoConfig(&ioConfig, &config->headerVersion, config->savedState, &config->ubConfig);
        if (wakeHandler != NULL && wakeHandler->event != NULL && ioOps->initAndGetProc != NULL) {
            ioConfig.workerIdx = ((EAT_Worker *) wakeHandler->event)->workerIdx + 1;
        }
        ret = EAT_InitIo(eat, ioOps, &ioConfig);
        if (ret != EAT_ERROR_CODE_SUCCESS) {
            return ret;
        }
    }

    eat->eventHandler = *eventHandler;
    if (wakeHandler != NULL) {
        eat->eventWakeHandler = *wakeHandler;
    }
    if (eat->role == EAT_CLIENT) {
        eat->tpgn = config->tpgn;
        eat->tpgnFlag = config->tpgnFlag;
    }

    ret = EAT_BindingInitInternal(eat);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }
    eat->binding->disableEncrypt = config->disableEncrypt;
    atomic_init(&eat->refcnt, 0);

    eat->stats.createStartTime = EAT_CurrentTimeUs64();
    ret = EAT_CopyPrivateKeyAndCert(eat, config);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    if (eat->role == EAT_LISTENER) {
        eat->state.isInitialized = 1U;
        return EAT_ERROR_CODE_SUCCESS;
    }

    if (eat->enableOutOfBand) {
        ret = EAT_ConnRestoreConnection(eat, config);
        if (ret != EAT_ERROR_CODE_SUCCESS) {
            return ret;
        }
        eat->state.isInitialized = 1U;
        return EAT_ERROR_CODE_SUCCESS;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        (void)EAT_BindingDestroy(eat->binding);
        eat->binding = NULL;
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    eat->state.isInitialized = 1U;
    item->type = EAT_API_TASK_INIT_CONN;
    item->data.initContext.config = *config;

    EAT_RedirectPrivateKeyAndCert(&item->data.initContext.config, eat);

    if (!EAT_PostTask(eat, item)) {
        free(item);
        (void)EAT_BindingDestroy(eat->binding);
        eat->binding = NULL;
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT uint32_t EAT_TpgnGet(EAT *eat)
{
    if (eat == NULL) {
        return 0;
    }
    if (eat->role == EAT_SERVER || eat->role == EAT_CLIENT) {
        return eat->tpgn;
    } else {
        return 0;
    }
}

EAT_EXPORT uint8_t EAT_TpgnFlagGet(EAT *eat)
{
    if (eat == NULL) {
        return 0;
    }
    if (eat->role == EAT_SERVER || eat->role == EAT_CLIENT) {
        return eat->tpgnFlag;
    } else {
        return 0;
    }
}

EAT_EXPORT EAT_Role EAT_RoleGet(EAT *eat)
{
    if (eat == NULL) {
        return EAT_UNDEFINED;
    }
    return eat->role;
}

static EAT_ErrorCode EAT_SaveConnState(EAT *eat, EAT_SavedState *savedState)
{
    if (savedState == NULL) {
        return EAT_ERROR_CODE_SUCCESS;
    }
    if (eat->ioOps.getLocalPort == NULL) {
        EAT_LOG_WARN("In DCA mode, ioOps getLocalPort cannot be empty");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    if (EAT_ConnectionCast(eat->conn) == NULL) {
        savedState->dstCid = eat->dstCid;
        savedState->srcCid = eat->srcCid;
        savedState->sendPacketNumber = eat->sendPacketNumber;
        savedState->ackedPacketNumber = eat->ackedPacketNumber;
        savedState->srcPort = eat->ioOps.getLocalPort(eat->ioHandler.io);
        return EAT_ERROR_CODE_SUCCESS;
    }
    savedState->dstCid = EAT_GetConnDstCid(EAT_ConnectionCast(eat->conn));
    savedState->srcCid = EAT_GetConnSrcCid(EAT_ConnectionCast(eat->conn));
    savedState->sendPacketNumber =
        EAT_ConnectionCast(eat->conn)->packetSender.nextPacketNumber[EAT_PKT_NUM_SPC_APP_DATA];
    savedState->ackedPacketNumber =
        EAT_ConnectionCast(eat->conn)->packetSender.sentManager.largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA];
    savedState->srcPort = eat->ioOps.getLocalPort(eat->ioHandler.io);
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_Finalize(EAT *eat, EAT_SavedState *savedState)
{
    if (eat == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (eat->state.isFinalized == 1) {
        return EAT_ERROR_CODE_SUCCESS;
    }

    EAT_ErrorCode ret = EAT_SaveConnState(eat, savedState);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    eat->state.isFinalized = 1U;
    if (eat->state.isInitialized == 0) {
        return EAT_ERROR_CODE_SUCCESS;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        eat->state.isFinalized = 0U;
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    if (eat->role == EAT_LISTENER) {
        item->type = EAT_API_TASK_STOP_LISTENER;
    } else {
        item->type = EAT_API_TASK_CLOSE_CONN;
    }
    if (!EAT_PostTask(eat, item)) {
        eat->state.isFinalized = 0U;
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_CreateStream(EAT *eat, const EAT_StreamConfig *streamConfig, uint32_t *streamHandleId)
{
    if (eat == NULL || streamConfig == NULL || streamHandleId == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (eat->eventHandler.onStreamEvent == NULL) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    *streamHandleId = atomic_fetch_add(&connection->nextStreamHandleId, 1);

    EAT_Stream *stream = EAT_StreamCreate(connection, *streamHandleId, streamConfig);
    if (stream == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    if (!EAT_ConnInsertToStreamHandleIdMap(connection, *streamHandleId, stream)) {
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        EAT_ConnRemoveFromStreamHandleIdMap(connection, *streamHandleId);
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_CREATE_STREAM;
    item->data.createStreamContext.streamConfig = *streamConfig;
    item->data.createStreamContext.streamParam.streamHandleId = *streamHandleId;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        EAT_ConnRemoveFromStreamHandleIdMap(connection, *streamHandleId);
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_CreateQuicStream(
    EAT *eat, const EAT_StreamConfig *streamConfig, uint64_t *streamId, void *userObject)
{
    if (eat == NULL || streamConfig == NULL || streamId == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_StreamIdManager *streamIdManager;
    if (streamConfig->streamType == EAT_STREAM_TYPE_UNIDIRECTIONAL) {
        streamIdManager = &connection->unidirectionalStreamIdManager;
    } else if (streamConfig->streamType == EAT_STREAM_TYPE_BIDIRECTIONAL) {
        streamIdManager = &connection->bidirectionalStreamIdManager;
    } else {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    atomic_fetch_add(&streamIdManager->selfCreatedStreamPending, 1);
    if (atomic_load(&streamIdManager->selfCreatedStreamPending) +
        atomic_load(&streamIdManager->selfCreatedStreamCount) > streamIdManager->selfCreatedStreamMaxCount) {
        EAT_LOG_ERR("Failed to create quic stream, because self-created stream limit is reached, pending:%lu, "
            "selfCreatedStreamCount:%lu, selfCreatedStreamMaxCount:%lu.",
            atomic_load(&streamIdManager->selfCreatedStreamPending),
            atomic_load(&streamIdManager->selfCreatedStreamCount),
            streamIdManager->selfCreatedStreamMaxCount);
        atomic_fetch_sub(&streamIdManager->selfCreatedStreamPending, 1);
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    *streamId = EAT_StreamIdManagerGetSelfCreatedStreamId(streamIdManager);
    uint32_t streamHandleId = atomic_fetch_add(&connection->nextStreamHandleId, 1);

    EAT_Stream *stream = EAT_StreamCreate(connection, streamHandleId, streamConfig);
    if (stream == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    EAT_StreamAssignStreamId(stream, *streamId);
    EAT_SetQuicStreamDirectionOpt(stream, EAT_ConnIsClient(connection));
    stream->userObject = userObject;

    if (!EAT_ConnInsertToStreamHandleIdMap(connection, streamHandleId, stream)) {
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    if (!EAT_ConnInsertToStreamIdMap(connection, *streamId, stream)) {
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        EAT_ConnRemoveFromStreamIdMap(connection, *streamId);
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_CREATE_QUIC_STREAM;
    item->data.createStreamContext.streamConfig = *streamConfig;
    item->data.createStreamContext.streamParam.streamHandleId = streamHandleId;
    item->data.createStreamContext.streamParam.quicStreamId = *streamId;

    if (!EAT_PostTask(eat, item)) {
        free(item);
        EAT_ConnRemoveFromStreamIdMap(connection, *streamId);
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_SetQuicStreamUserData(EAT *eat, uint64_t streamId, void *userObject)
{
    if (eat == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    if (conn == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    EAT_Vector key = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&conn->streamIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamIdMap, key);
    if (stream == NULL) {
        PlatMutexUnlock(&conn->streamIdMapMutex);
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    stream->userObject = userObject;
    PlatMutexUnlock(&conn->streamIdMapMutex);

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_SetQuicStreamBufferedDataThreshold(EAT *eat, uint64_t streamId, uint64_t threshold)
{
    if (eat == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    if (threshold < EAT_STREAM_BUFFERED_DATA_THRESHOLD_MIN_BYTES ||
        threshold > EAT_STREAM_BUFFERED_DATA_THRESHOLD_MAX_BYTES) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    if (conn == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    EAT_Vector key = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&conn->streamIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamIdMap, key);
    if (stream == NULL) {
        PlatMutexUnlock(&conn->streamIdMapMutex);
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    // Only the creator of the stream can configure its threshold
    if (!EAT_StreamCanSendData(EAT_ConnIsClient(conn), EAT_GetStreamType(stream->streamId))) {
        PlatMutexUnlock(&conn->streamIdMapMutex);
        return EAT_ERROR_CODE_INVALID_STATE;
    }
    stream->sendBuffer.dataBufferedThreshold = threshold;
    PlatMutexUnlock(&conn->streamIdMapMutex);

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_StreamDirection EAT_GetQuicStreamDirection(uint64_t streamId)
{
    if (EAT_StreamIdManagerIsUnidirectional(streamId)) {
        return EAT_STREAM_TYPE_UNIDIRECTIONAL;
    }
    return EAT_STREAM_TYPE_BIDIRECTIONAL;
}

static EAT_ErrorCode EAT_SendStreamDataCheck(
    EAT *eat, const EAT_IoVec *ioVec, uint32_t ioVecCount, bool fin, uint64_t *totalDataLength)
{
    if (eat == NULL || (ioVec == NULL && ioVecCount > 0) || eat->role == EAT_LISTENER ||
        ioVecCount > EAT_SINGLE_SEND_MAX_IO_VEC_COUNT) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    uint64_t dataLength = 0;
    for (size_t i = 0; i < ioVecCount; ++i) {
        if (ioVec[i].data == NULL && ioVec[i].length != 0) {
            return EAT_ERROR_CODE_INVALID_PARAM;
        }

        // Checks each individual |ioVec[i].length| to prevent integer overflow in abnormal usage
        if (ioVec[i].length > EAT_SINGLE_SEND_MAX_STREAM_DATA) {
            return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
        }

        dataLength += ioVec[i].length;
    }

    // |fin| must be set if there is no data to send
    if (dataLength == 0 && !fin) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (dataLength > EAT_SINGLE_SEND_MAX_STREAM_DATA) {
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    *totalDataLength = dataLength;
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_FindStreamToSend(EAT_Connection *conn, uint32_t streamHandleId, uint64_t dataLength)
{
    EAT_Vector key = {
        .length = sizeof(uint32_t),
        .buffer = &streamHandleId,
    };
    int ret = EAT_ERROR_CODE_SUCCESS;
    PlatMutexLock(&conn->streamHandleIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamHandleIdMap, key);
    if (stream == NULL) {
        ret = EAT_ERROR_CODE_INVALID_STATE;
        goto EXIT;
    }

    if (!EAT_StreamCanSendData(EAT_ConnIsClient(conn), EAT_GetStreamType(stream->streamId))) {
        ret = EAT_ERROR_CODE_INVALID_STATE;
        goto EXIT;
    }
    // Stream must be accessed within mutex since it may be closed and freed in EAT worker thread
    unsigned long long dataBuffered = atomic_load(&stream->sendBuffer.dataBuffered);
    if (dataBuffered > stream->sendBuffer.dataBufferedThreshold) {
        ret = EAT_ERROR_CODE_EAGAIN;
        goto EXIT;
    }

    // Adds |dataLength| to |dataBuffered| here since this call must also be protected by the mutex. Reduces
    // |dataBuffered| by |dataBuffered| if stream send failed later
    if (dataLength != 0) {
        (void)atomic_fetch_add(&stream->sendBuffer.dataBuffered, dataLength);
    }

EXIT:
    PlatMutexUnlock(&conn->streamHandleIdMapMutex);
    return ret;
}

static void EAT_RevertStreamDataBuffered(EAT_Connection *conn, uint32_t streamHandleId, uint64_t dataLength)
{
    if (dataLength == 0) {
        return;
    }

    EAT_Vector key = {
        .length = sizeof(uint32_t),
        .buffer = &streamHandleId,
    };
    PlatMutexLock(&conn->streamHandleIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamHandleIdMap, key);
    if (stream == NULL) {
        PlatMutexUnlock(&conn->streamHandleIdMapMutex);
        // If stream is closed and freed, no need to revert |dataBuffered|
        return;
    }

    (void)atomic_fetch_sub(&stream->sendBuffer.dataBuffered, dataLength);
    PlatMutexUnlock(&conn->streamHandleIdMapMutex);
}

EAT_EXPORT EAT_ErrorCode EAT_SendStreamData(
    EAT *eat, uint32_t streamHandleId, const EAT_IoVec *ioVec, uint32_t ioVecCount, bool fin)
{
    uint64_t dataLength = 0;
    EAT_ErrorCode ret = EAT_SendStreamDataCheck(eat, ioVec, ioVecCount, fin, &dataLength);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    ret = EAT_FindStreamToSend(connection, streamHandleId, dataLength);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    uint8_t *data = NULL;
    if (dataLength > 0) {
        // Allocates buffer to copy data so that user's data buffer can be freed after this call
        data = (uint8_t *)malloc(dataLength);
        if (data == NULL) {
            EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
            return EAT_ERROR_CODE_OUT_OF_MEM;
        }

        uint64_t tmpLength = 0;
        for (size_t i = 0; i < ioVecCount; ++i) {
            if (memcpy_s(data + tmpLength, dataLength - tmpLength, ioVec[i].data, ioVec[i].length) != EOK) {
                free(data);
                EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
                return EAT_ERROR_CODE_FAILED;
            }
            tmpLength += ioVec[i].length;
        }
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        free(data);
        EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_SEND_STREAM_DATA;
    item->data.streamDataContext.data = data;
    item->data.streamDataContext.length = dataLength;
    item->data.streamDataContext.fin = fin;
    item->data.streamDataContext.streamParam.streamHandleId = streamHandleId;
    item->data.streamDataContext.streamParam.isQuicStream = false;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        free(data);
        EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_FindStreamByStreamIdToSend(
    EAT_Connection *conn, uint64_t streamId, uint32_t *streamHandleId, uint64_t dataLength)
{
    EAT_Vector key = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    int ret = EAT_ERROR_CODE_SUCCESS;
    PlatMutexLock(&conn->streamIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamIdMap, key);
    if (stream == NULL) {
        ret = EAT_ERROR_CODE_INVALID_STATE;
        goto EXIT;
    }

    if (!EAT_StreamCanSendData(EAT_ConnIsClient(conn), EAT_GetStreamType(stream->streamId))) {
        ret = EAT_ERROR_CODE_INVALID_STATE;
        goto EXIT;
    }
    // Stream must be accessed within mutex since it may be closed and freed in EAT worker thread
    unsigned long long dataBuffered = atomic_load(&stream->sendBuffer.dataBuffered);
    if (dataBuffered > stream->sendBuffer.dataBufferedThreshold) {
        ret = EAT_ERROR_CODE_EAGAIN;
        goto EXIT;
    }

    // Adds |dataLength| to |dataBuffered| here since this call must also be protected by the mutex. Reduces
    // |dataBuffered| by |dataBuffered| if stream send failed later
    if (dataLength != 0) {
        (void)atomic_fetch_add(&stream->sendBuffer.dataBuffered, dataLength);
    }
    *streamHandleId = stream->streamHandleId;

EXIT:
    PlatMutexUnlock(&conn->streamIdMapMutex);
    return ret;
}

EAT_EXPORT EAT_ErrorCode EAT_SendQuicStreamData(
    EAT *eat, uint64_t streamId, const EAT_IoVec *ioVec, uint32_t ioVecCount, bool fin)
{
    uint64_t dataLength = 0;
    EAT_ErrorCode ret = EAT_SendStreamDataCheck(eat, ioVec, ioVecCount, fin, &dataLength);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    uint32_t streamHandleId = 0;
    ret = EAT_FindStreamByStreamIdToSend(connection, streamId, &streamHandleId, dataLength);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return ret;
    }

    uint8_t *data = NULL;
    if (dataLength > 0) {
        // Allocates buffer to copy data so that user's data buffer can be freed after this call
        data = (uint8_t *)malloc(dataLength);
        if (data == NULL) {
            EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
            return EAT_ERROR_CODE_OUT_OF_MEM;
        }

        uint64_t tmpLength = 0;
        for (size_t i = 0; i < ioVecCount; ++i) {
            if (memcpy_s(data + tmpLength, dataLength - tmpLength, ioVec[i].data, ioVec[i].length) != EOK) {
                free(data);
                EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
                return EAT_ERROR_CODE_FAILED;
            }
            tmpLength += ioVec[i].length;
        }
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        free(data);
        EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_SEND_STREAM_DATA;
    item->data.streamDataContext.data = data;
    item->data.streamDataContext.length = dataLength;
    item->data.streamDataContext.fin = fin;
    item->data.streamDataContext.streamParam.quicStreamId = streamId;
    item->data.streamDataContext.streamParam.isQuicStream = true;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        free(data);
        EAT_RevertStreamDataBuffered(connection, streamHandleId, dataLength);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_ResetStream(EAT *eat, uint32_t streamHandleId)
{
    if (eat == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_RESET_STREAM;
    item->data.streamContext.streamParam.streamHandleId = streamHandleId;
    item->data.streamContext.streamParam.isQuicStream = false;
    item->data.streamContext.appError = 0;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_ResetQuicStream(EAT *eat, uint64_t streamId, uint64_t appError)
{
    if (eat == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_RESET_STREAM;
    item->data.streamContext.streamParam.quicStreamId = streamId;
    item->data.streamContext.streamParam.isQuicStream = true;
    item->data.streamContext.appError = appError;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_ShutdownQuicStream(
    EAT *eat, uint64_t streamId, EAT_QuicStreamShutdown shutdown, uint64_t appError)
{
    if (eat == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    // Validate shutdown flags: must have at least one valid bit and no invalid bits
    uint32_t validShutdownMask = EAT_STREAM_SHUTDOWN_READ | EAT_STREAM_SHUTDOWN_WRITE;
    if (shutdown == 0 || (shutdown & ~validShutdownMask) != 0) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    // Direction permission check for unidirectional streams
    if (EAT_StreamIdManagerIsUnidirectional(streamId)) {
        EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(connection, streamId);
        if (stream != NULL) {
            bool isLocalInitiated = EAT_ConnUniStreamIsLocalInitialized(connection, streamId);
            if (shutdown == EAT_STREAM_SHUTDOWN_WRITE && !isLocalInitiated) {
                // Local is not the sender, cannot send RESET_STREAM
                EAT_LOG_WARN("Failed to shutdown stream write: local is not the sender of unidirectional stream, "
                             "connection ID: %lu, streamId: %lu",
                    EAT_GetConnSrcCid(connection), streamId);
                return EAT_ERROR_CODE_INVALID_PARAM;
            }
            if (shutdown == EAT_STREAM_SHUTDOWN_READ && isLocalInitiated) {
                // Local is the sender, cannot send STOP_SENDING
                EAT_LOG_WARN("Failed to shutdown stream read: local is the sender of unidirectional stream, "
                             "connection ID: %lu, streamId: %lu",
                    EAT_GetConnSrcCid(connection), streamId);
                return EAT_ERROR_CODE_INVALID_PARAM;
            }
        } else {
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_SHUTDOWN_STREAM;
    item->data.shutdownContext.streamParam.quicStreamId = streamId;
    item->data.shutdownContext.shutdown = shutdown;
    item->data.shutdownContext.appError = appError;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_QuicStreamGetInfo(
    EAT *eat, uint64_t streamId, EAT_QuicStreamInfoType type, EAT_QuicStreamInfo *streamInfo)
{
    if (eat == NULL || streamInfo == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (type >= EAT_STREAM_INFO_TYPE_MAX || type < EAT_STREAM_INFO_TYPE_PEER_SEND_ABORTED_ERROR) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_Vector key = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&connection->streamIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&connection->streamIdMap, key);

    int ret = EAT_ERROR_CODE_SUCCESS;
    if (stream == NULL) {
        ret = EAT_ERROR_CODE_INVALID_PARAM;
        goto EXIT;
    }

    switch (type) {
        case EAT_STREAM_INFO_TYPE_PEER_SEND_ABORTED_ERROR:
            if (!atomic_load(&stream->rstReceived)) {
                EAT_LOG_WARN("Failed to get peer send aborted error: stream has not received reset frame, "
                             "connection ID: %lu, streamId: %lu",
                    EAT_GetConnSrcCid(connection), streamId);
                ret = EAT_ERROR_CODE_NOT_FOUND;
                goto EXIT;
            }
            streamInfo->type = type;
            streamInfo->data.peerSendAbortedError.appError = stream->peerResetError;
            break;
        case EAT_STREAM_INFO_TYPE_PEER_RECEIVED_ABORTED_ERROR:
            if (!atomic_load(&stream->stopSendingReceived)) {
                EAT_LOG_WARN("Failed to get peer received aborted error: stream has not received stop sending frame, "
                             "connection ID: %lu, streamId: %lu",
                    EAT_GetConnSrcCid(connection), streamId);
                ret = EAT_ERROR_CODE_NOT_FOUND;
                goto EXIT;
            }
            streamInfo->data.peerReceivedAbortedError.appError = stream->peerStopSendingError;
            break;
        default:
            ret = EAT_ERROR_CODE_INVALID_PARAM;
            goto EXIT;
    }

EXIT:
    PlatMutexUnlock(&connection->streamIdMapMutex);
    return ret;
}

EAT_EXPORT EAT_ErrorCode EAT_StreamCanRead(EAT *eat, uint32_t streamHandleId)
{
    if (eat == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_STREAM_CAN_READ;
    item->data.streamContext.streamParam.streamHandleId = streamHandleId;
    item->data.streamContext.streamParam.isQuicStream = false;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_QuicStreamCanRead(EAT *eat, uint64_t streamId)
{
    if (eat == NULL || eat->role == EAT_LISTENER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL || eat->state.isInitialized == 0U || eat->state.isFinalized == 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    if (!EAT_StreamCanRecvData(EAT_ConnIsClient(connection), EAT_GetStreamType(streamId))) {
        EAT_LOG_WARN("The unidirectional stream created locally cannot be read.");
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_STREAM_CAN_READ;
    item->data.streamContext.streamParam.isQuicStream = true;
    item->data.streamContext.streamParam.quicStreamId = streamId;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT EAT_ErrorCode EAT_SendDatagram(EAT *eat, const uint8_t *buffer, uint16_t len)
{
    if ((eat == NULL) || (buffer == NULL) || (len == 0) || (len > EAT_DATAGRAM_SIZE_MAX)) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if ((connection == NULL) || (eat->state.isInitialized == 0U) || (eat->state.isFinalized == 1U)) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    DatagramItem *data = (DatagramItem *)malloc(sizeof(DatagramItem) + len);
    if (data == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    data->dataLen = len;
    if (memcpy_s(data->data, len, buffer, len) != EOK) {
        free(data);
        return EAT_ERROR_CODE_FAILED;
    }

    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        free(data);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    item->type = EAT_API_TASK_SEND_DATAGRAM;
    item->data.datagramContext.dataGramItem = data;
    if (!EAT_PostTask(eat, item)) {
        free(item);
        free(data);
        return EAT_ERROR_CODE_BUFFER_TOO_SMALL;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT uint32_t EAT_ReceivePackets(EAT *eat, EAT_Packet *packets[], uint32_t count)
{
    if (eat == NULL || eat->binding == NULL || packets == NULL || count == 0) {
        return 0;
    }

    if (eat->state.isClosed == 1) {
        return 0;
    }

    uint32_t cnt = EAT_LockFreeQueueEnqueue(eat->recvQueue, (void **)packets, count);
    if ((cnt > 0) && !eat->enableBusyPoll && (eat->eventWakeHandler.event != NULL)) {
        eat->eventWakeHandler.eventWakeHandler(eat->eventWakeHandler.event, eat);
    }
    return cnt;
}

EAT_EXPORT void EAT_UnReachable(EAT *eat, EAT_Addr *remoteAddress)
{
    if (eat == NULL) {
        EAT_LOG_WARN("Invalid parameter, eat is NULL");
        return;
    }

    if (eat->state.isClosed == 1) {
        return;
    }

#ifdef EAT_WITH_DEBUG
    if (remoteAddress != NULL) {
        bool flag = true;
        char ipstr[INET6_ADDRSTRLEN];
        if (remoteAddress->ip.sa_family == AF_INET) {
            if (inet_ntop(AF_INET, &(remoteAddress->ipv4.sin_addr), ipstr, INET_ADDRSTRLEN) == NULL) {
                flag = false;
            }
        } else if (remoteAddress->ip.sa_family == AF_INET6) {
            if (inet_ntop(AF_INET6, &(remoteAddress->ipv6.sin6_addr), ipstr, INET6_ADDRSTRLEN) == NULL) {
                flag = false;
            }
        } else {
            flag = false;
        }
        if (flag) {
            EAT_LOG_DTL("EAT unreachable of remoteAddress");
        } else {
            EAT_LOG_DTL("EAT unreachable of remoteAddress: unknown");
        }
    }
#endif

    EAT_LOG_WARN("eat %lu isFinalized:%u, isClosed:%u", EAT_GetConnSrcId(eat->conn), eat->state.isFinalized,
        eat->state.isClosed);
    EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
    if (item == NULL) {
        EAT_LOG_FATAL("create EAT_API_TASK_NETWORK_UNREACH task error ");
        return;
    }
    // TODO add detailed network problem
    item->type = EAT_API_TASK_NETWORK_UNREACH;
    if (!EAT_PostTask(eat, item)) {
        free(item);
    }
}

EAT_EXPORT EAT_ErrorCode EAT_MainProcess(EAT *eat, uint64_t currentTimeUs, uint64_t *nextTimerUs)
{
    if (eat == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    if (eat->state.isClosed == 1U && eat->state.notifyClosed != 1U) {
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_ErrorCode e = EAT_ProtoRun(&eat->proto, eat, currentTimeUs, nextTimerUs);
    if (e != EAT_ERROR_CODE_SUCCESS) {
        return e;
    }

    return (eat->state.isClosed == 1U && eat->state.notifyClosed != 1U) ? EAT_ERROR_CODE_INVALID_STATE
                                                                        : EAT_ERROR_CODE_SUCCESS;
}

EAT_EXPORT uint16_t EAT_LocalPortGet(EAT *eat)
{
    if (eat == NULL || eat->ioOps.getLocalPort == NULL) {
        EAT_LOG_WARN("Failed to get local port. Invalid parameter, eat is NULL");
        return 0;
    }

    return eat->ioOps.getLocalPort(eat->ioHandler.io);
}

EAT_EXPORT void *EAT_GetIoHandle(EAT *eat)
{
    if (eat == NULL) {
        EAT_LOG_WARN("Failed to get io. Invalid parameter, eat is NULL");
        return NULL;
    }

    return eat->ioHandler.io;
}

EAT_EXPORT uint64_t EAT_GetCurrentPacketSendRate(EAT *eat)
{
    if (eat == NULL || eat->conn == NULL) {
        return 0LU;
    }
    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL) {
        return 0LU;
    }
    EAT_PacketSentManager sentManager = connection->packetSender.sentManager;
    uint64_t timeNow = EAT_CurrentTimeUs64();
    if (timeNow > sentManager.samplingLastTime) {
        if (timeNow - sentManager.samplingLastTime > SEND_INTERVAL_THRESHOLD * sentManager.rtt.smoothedRtt) {
            uint64_t time_cost = timeNow - sentManager.samplingLastTime;
            return time_cost != 0 ? (sentManager.samplingBytes << MBPS_TO_BPS) / time_cost : 0;
        }
        return sentManager.samplingPacketSendRate;
    }
    return 0;
}

EAT_EXPORT const EAT_Route *EAT_GetRoute(EAT *eat)
{
    if (eat) {
        return &eat->route;
    }
    return NULL;
}

/* this function will be automatically called before main */
void __attribute__((constructor)) EAT_ApiConstructor(void)
{
    EAT_TscInit();
}
