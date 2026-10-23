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

#include "connection.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "log.h"
#include "frame.h"
#include "securec.h"
#include "clock.h"
#include "api.h"
#include "binding.h"
#include "packet_received_manager.h"
#include "stream.h"
#include "stream_send_buffer.h"
#include "stream_receive_buffer.h"
#include "transport_parameters.h"

#include "stream.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CONN

#define EAT_KEEP_ALIVE_FREQUENCY 3
#define TPGN_CREATE 0
#define TPGN_JOIN 1
#define TPGN_CREATE_MASK 0x7f
#define TPGN_JOIN_MASK 0x80

#define EAT_CONNECTION_STREAM_MAP_SIZE 128

static void EAT_ConnSetHandshakeTimeoutAlarm(EAT_Connection *connection);
static void EAT_ConnSetNetworkIdleAlarm(EAT_Connection *connection);
static void EAT_ConnInitAlarms(EAT_Connection *connection);

static EAT_Stream *EAT_ConnFindStreamInStreamHandleIdMap(EAT_Connection *conn, uint32_t streamHandleId)
{
    EAT_Vector key = {
        .length = sizeof(uint32_t),
        .buffer = &streamHandleId,
    };
    PlatMutexLock(&conn->streamHandleIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&conn->streamHandleIdMap, key);
    PlatMutexUnlock(&conn->streamHandleIdMapMutex);
    if (stream == NULL) {
        return NULL;
    }

    return stream;
}

EAT_Stream *EAT_ConnFindStreamInStreamIdMap(EAT_Connection *connection, uint64_t streamId)
{
    EAT_Vector key = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&connection->streamIdMapMutex);
    EAT_Stream *stream = EAT_HashMapFind(&connection->streamIdMap, key);
    PlatMutexUnlock(&connection->streamIdMapMutex);
    if (stream == NULL) {
        return NULL;
    }

    return stream;
}

EAT_ConnectionId *EAT_ConnNewRandomCid(uint32_t tpgn, uint8_t tpgnFlag)
{
    EAT_ConnectionId *cid = (EAT_ConnectionId *)calloc(1, sizeof(EAT_ConnectionId));
    if (cid == NULL) {
        return NULL;
    }

    cid->length = EAT_CID_LEN;
    *(uint32_t *)(void *)&cid->data[EAT_CID_TPGN_OFFSET_BYTES] = htonl(tpgn);
    uint32_t len = (uint32_t)sizeof(uint32_t) + EAT_CID_TPGN_OFFSET_BYTES;
    EAT_CryptoGenerateRandomBytes(&cid->data[len], EAT_CID_LEN - len);
    uint8_t *tpgnFlagRegion = (void *)&cid->data[len];
    if (tpgnFlag == TPGN_CREATE) {
        *tpgnFlagRegion = ((*tpgnFlagRegion) & TPGN_CREATE_MASK);
    } else if (tpgnFlag == TPGN_JOIN) {
        *tpgnFlagRegion = ((*tpgnFlagRegion) | TPGN_JOIN_MASK);
    }

    return cid;
}

EAT_ConnectionId *EAT_ConnNewCid(const uint8_t *cid, uint8_t len)
{
    if (cid == NULL || len == 0 || len > EAT_CID_MAX_LEN) {
        return NULL;
    }
    EAT_ConnectionId *newCid = (EAT_ConnectionId *)calloc(1, sizeof(EAT_ConnectionId));
    if (newCid == NULL) {
        return NULL;
    }

    newCid->length = len;
    if (memcpy_s(newCid->data, EAT_CID_MAX_LEN, cid, len) != EOK) {
        free(newCid);
        return NULL;
    }
    return newCid;
}

EAT_ConnectionId *EAT_ConnNewSourceCid(EAT_Connection *connection)
{
    EAT_ConnectionId *cid = (EAT_ConnectionId *)calloc(1, sizeof(EAT_ConnectionId));
    if (cid == NULL) {
        return NULL;
    }

    cid->length = EAT_CID_LEN;
    EAT_CryptoGenerateRandomBytes(&cid->data[0], EAT_CID_LEN);
    cid->seqNumber = connection->nextSrcCidSequenceNumber++;
    return cid;
}

static inline uint16_t EAT_MaxUdpPayloadSize(EAT_Connection *conn, uint16_t mtu)
{
    return conn->base.eat->route.remoteAddress.ip.sa_family == AF_INET
               ? (uint16_t)(mtu - EAT_MIN_V4_HEADER_LEN)
               : (uint16_t)(mtu - EAT_MIN_V6_HEADER_LEN);
}

static void EAT_ConnSetDefaultConfig(EAT_Connection *connection)
{
    EAT_ConnConfig *connConfig = &connection->base.config;
    connConfig->handshakeTimeoutMs = EAT_DEFAULT_HANDSHAKE_TIMEOUT_MS;
    connConfig->handshakePtoTimeoutMs = EAT_HANDSHAKE_PHASE_PTO_TIMEOUT_MS;
    connConfig->keepAliveTimeoutMs = EAT_DEFAULT_NETWORK_IDLE_TIMEOUT_MS;
    connConfig->keepAliveIntervalMs = EAT_DEFAULT_KEEP_ALIVE_INTERVAL_MS;
    connConfig->enableOutOfBand = false;
    if (connection->base.eat->enableOutOfBand) {
        connConfig->keepAliveIntervalMs = 0;
        connConfig->enableOutOfBand = connection->base.eat->enableOutOfBand;
    }
    connConfig->keepAliveIntervalMs = EAT_DEFAULT_KEEP_ALIVE_INTERVAL_MS;
    connConfig->bufferedTaDataThreshold = EAT_DEFAULT_TA_BUFFER_THRESHOLD;
    connConfig->receiveWindow = EAT_DEFAULT_INITIAL_RECEIVE_WINDOW;
    connConfig->maxPacketsPerRecv = EAT_DEFAULT_MAX_PKTS_PRE_FLUSH_RECV_PROCESS;
    connConfig->maxPacketsPerSend = EAT_DEFAULT_MAX_PKTS_PRE_FLUSH_SEND_PROCESS;
    // Memory consumption EAT stats
    connConfig->enableUpdateStats = false;
    connConfig->processStatsPeriodMs = 0;
    connConfig->statsChangeThresholdPercent = EAT_DEFAULT_PASSIVE_REPORT;
    connConfig->ccAlgorithm = EAT_DEFAULT_CONGESTION_CONTROL_ALGORITHM;
    connConfig->mtu = EAT_MIN_MTU;
    connConfig->updateRangeWithPeerKnowsLargestAck = true;
    connConfig->transportParametersLocal.maxIdleTimeoutMs = EAT_DEFAULT_NETWORK_IDLE_TIMEOUT_MS;
    connConfig->transportParametersLocal.initialMaxData = EAT_DEFAULT_INITIAL_RECEIVE_WINDOW;
    connConfig->transportParametersLocal.initialMaxStreamDataBidiLocal = EAT_STREAM_DEFAULT_RECV_WINDOW;
    connConfig->transportParametersLocal.initialMaxStreamDataBidiRemote = EAT_STREAM_DEFAULT_RECV_WINDOW;
    connConfig->transportParametersLocal.initialMaxStreamDataUni = EAT_STREAM_DEFAULT_RECV_WINDOW;
    connConfig->transportParametersLocal.initialMaxStreamsBidi = EAT_DEFAULT_MAX_STREAMS_PER_CONNECTION;
    connConfig->transportParametersLocal.initialMaxStreamsUni = EAT_DEFAULT_MAX_STREAMS_PER_CONNECTION;
    connConfig->transportParametersLocal.activeConnectionIdLimit = EAT_CONNECTION_ID_ACTIVE_COUNT;
    connConfig->transportParametersLocal.ackDelayExponent = EAT_DEFAULT_ACK_DELAY_EXPONENT;
    connection->base.transportParametersRemote.ackDelayExponent = EAT_DEFAULT_ACK_DELAY_EXPONENT;
    connConfig->transportParametersLocal.maxAckDelay = EAT_DEFAULT_MAX_ACK_DELAY_MS;
    connection->protocol = EAT_PROTOCOL_URMA;
}

static EAT_ErrorCode EAT_ConnParamCheck(EAT_Role role)
{
    if (role != EAT_CLIENT && role != EAT_LISTENER && role != EAT_SERVER) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static void EAT_ConnOnFrameAcked(EAT_Connection *conn, const EAT_Frame *frame)
{
    if (conn == NULL || frame == NULL) {
        return;
    }

    EAT_LOG_DTL("ConnOnFrameAcked: frame %d", (int)frame->frameType);
    if (frame->frameType == EAT_FRAME_CRYPTO) {
        EAT_CryptoOnCryptoFrameAcked(&conn->crypto, EAT_CryptoFrameCast(frame));
        return;
    }
    if (EAT_IsStreamFrame(frame->frameType)) {
        const EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);
        EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(conn, streamFrame->streamId);
        if (stream == NULL) {
            EAT_LOG_DTL("Failed to find the stream to ACK stream data, connection ID: %lu, streamId: %lu",
                EAT_GetConnSrcCid(conn), streamFrame->streamId);
            return;
        }

        EAT_StreamOnStreamFrameAcked(stream, EAT_StreamFrameCast(frame));
        return;
    }

    if (frame->frameType == EAT_FRAME_RESET_STREAM) {
        const EAT_ResetStreamFrame *resetFrame = EAT_ResetStreamFrameCast(frame);
        EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(conn, resetFrame->streamId);
        if (stream == NULL) {
            EAT_LOG_DTL("Failed to find the stream to ACK STREAM_RESET frame, connection ID: %lu, streamId: %lu",
                EAT_GetConnSrcCid(conn), resetFrame->streamId);
            return;
        }

        stream->resetAcked = true;
        // Closes stream's write side when RESET_STREAM is ACKed
        EAT_StreamCloseWriteSide(stream);
        return;
    }
}

static void EAT_ConnOnControlFrameRetransmit(EAT_Connection *conn, const EAT_Frame *frame)
{
    switch (frame->frameType) {
        case EAT_FRAME_HANDSHAKE_DONE:
            if (EAT_ConnIsServer(conn)) {
                EAT_SenderSendHandShakeDone(&conn->packetSender);
            }
            break;
        case EAT_FRAME_MAX_DATA:
            EAT_SenderSendMaxData(&conn->packetSender);
            break;
        case EAT_FRAME_DATA_BLOCKED:
            EAT_SenderSendDataBlocked(&conn->packetSender);
            break;
        case EAT_FRAME_MAX_STREAMS:
            EAT_SenderSetSendFlag(&conn->packetSender, EAT_SEND_FLAG_MAX_STREAMS);
            break;
        case EAT_FRAME_MAX_STREAMS_UNID:
            EAT_SenderSetSendFlag(&conn->packetSender, EAT_SEND_FLAG_MAX_STREAMS_UNID);
            break;
        case EAT_FRAME_STREAMS_BLOCKED:
            EAT_SenderSetSendFlag(&conn->packetSender, EAT_SEND_FLAG_STREAMS_BLOCK);
            break;
        case EAT_FRAME_STREAMS_BLOCKED_UNID:
            EAT_SenderSetSendFlag(&conn->packetSender, EAT_SEND_FLAG_STREAMS_BLOCK_UNID);
            break;
        default:
            break;
    }
}

static void EAT_ConnOnStreamControlFrameRetransmit(EAT_Connection *conn, const EAT_Frame *frame)
{
    uint64_t streamId;
    uint32_t streamSendFlags = 0;
    switch (frame->frameType) {
        case EAT_FRAME_RESET_STREAM: {
            EAT_ResetStreamFrame *f = EAT_ResetStreamFrameCast(frame);
            streamId = f->streamId;
            streamSendFlags = EAT_STREAM_SEND_FLAG_RESET;
            break;
        }
        case EAT_FRAME_STOP_SENDING: {
            EAT_StopSendingFrame *f = EAT_StopSendingFrameCast(frame);
            streamId = f->streamId;
            streamSendFlags = EAT_STREAM_SEND_FLAG_STOP_SENDING;
            break;
        }
        case EAT_FRAME_MAX_STREAM_DATA: {
            EAT_MaxStreamDataFrame *f = EAT_MaxStreamDataFrameCast(frame);
            streamId = f->streamId;
            streamSendFlags = EAT_STREAM_SEND_FLAG_MAX_DATA;
            break;
        }
        case EAT_FRAME_STREAM_DATA_BLOCKED: {
            EAT_StreamDataBlockedFrame *f = EAT_StreamDataBlockedFrameCast(frame);
            streamId = f->streamId;
            streamSendFlags = EAT_STREAM_SEND_FLAG_DATA_BLOCKED;
            break;
        }
        default:
            return;
    }

    EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(conn, streamId);
    if (stream) {
        stream->streamSendFlags |= streamSendFlags;
        EAT_SenderSetSendFlag(&conn->packetSender, EAT_SEND_FLAG_STREAM);
    }
}

static bool EAT_ConnOnFrameRetransmit(EAT_Connection *conn, const EAT_Frame *frame, EAT_RetransmissionType type)
{
    if (conn == NULL || frame == NULL || type >= EAT_RETRANSMISSION_NUMS) {
        return false;
    }

    EAT_LOG_DTL("ConnOnFrameRetransmit: frame %d , retransmission type %u .", (int)frame->frameType, (uint32_t)type);
    if (frame->frameType == EAT_FRAME_CRYPTO) {
        return EAT_ConnOnCryptoFrameLost(conn, EAT_CryptoFrameCast(frame));
    }

    if (EAT_IsRetransmitableControlFrame(frame->frameType)) {
        EAT_ConnOnControlFrameRetransmit(conn, frame);
        return true;
    }

    if (EAT_IsStreamControlFrame(frame->frameType)) {
        EAT_ConnOnStreamControlFrameRetransmit(conn, frame);
        return true;
    }

    if (EAT_IsStreamFrame(frame->frameType)) {
        const EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);
        EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(conn, streamFrame->streamId);
        if (stream == NULL) {
            EAT_LOG_DTL("Failed to find the stream to retransmit stream data, connection ID: %lu, streamId: %lu",
                EAT_GetConnSrcCid(conn), streamFrame->streamId);
            return false;
        }

        return EAT_StreamOnStreamFrameLost(stream, EAT_StreamFrameCast(frame));
    }

    return false;
}

static void EAT_ConnNotifierInit(EAT_Connection *conn)
{
    conn->notifier.handler = conn;
    conn->notifier.onFrameAcked = EAT_ConnOnFrameAcked;
    conn->notifier.onFrameRetransmit = EAT_ConnOnFrameRetransmit;

    EAT_SenderSetConnectionNotifier(&conn->packetSender, &conn->notifier);
}

static void ConnInitCache(EAT_Connection *conn)
{
    EAT_CacheInit(&conn->freeFrames, EAT_FrameAllocSize());
    EAT_CacheInit(&conn->freePackets, sizeof(EAT_SerializedPacket));
    EAT_CacheInit(&conn->streamRecvDataBlocks, sizeof(EAT_StreamBufferBlock));
    EAT_CacheInit(&conn->streamSendDataNodes, sizeof(EAT_StreamDataNode));
}

static void ConnUninitCache(EAT_Connection *conn)
{
    EAT_CacheUninit(&conn->freeFrames);
    EAT_CacheUninit(&conn->freePackets);
    EAT_CacheUninit(&conn->streamRecvDataBlocks);
    EAT_CacheUninit(&conn->streamSendDataNodes);
}

static bool EAT_ConnInitialize(EAT_Connection *conn, EAT_Role role, EAT *eat)
{
    EAT_ErrorCode err = EAT_SenderInitialize(&conn->packetSender);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        return false;
    }

    err = EAT_ReceiverInitialize(&conn->packetReceiver, conn->base.config.receiveWindow);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        EAT_SenderFinalize(&conn->packetSender);
        return false;
    }

    if (!EAT_HashMapInitialize(&conn->streamHandleIdMap, EAT_CONNECTION_STREAM_MAP_SIZE, SIZE_MAX)) {
        EAT_ReceiverFinalize(&conn->packetReceiver);
        EAT_SenderFinalize(&conn->packetSender);
        return false;
    }

    if (!EAT_HashMapInitialize(&conn->streamIdMap, EAT_CONNECTION_STREAM_MAP_SIZE, SIZE_MAX)) {
        EAT_ReceiverFinalize(&conn->packetReceiver);
        EAT_SenderFinalize(&conn->packetSender);
        EAT_HashMapDestroy(&conn->streamHandleIdMap, NULL);
        return false;
    }

    if (!EAT_StreamIdManagerInitialize(&conn->bidirectionalStreamIdManager, (role == EAT_CLIENT), false)) {
        EAT_ReceiverFinalize(&conn->packetReceiver);
        EAT_SenderFinalize(&conn->packetSender);
        EAT_HashMapDestroy(&conn->streamHandleIdMap, NULL);
        EAT_HashMapDestroy(&conn->streamIdMap, NULL);
        return false;
    }

    if (!EAT_StreamIdManagerInitialize(&conn->unidirectionalStreamIdManager, (role == EAT_CLIENT), true)) {
        EAT_StreamIdManagerFinalize(&conn->bidirectionalStreamIdManager);
        EAT_ReceiverFinalize(&conn->packetReceiver);
        EAT_SenderFinalize(&conn->packetSender);
        EAT_HashMapDestroy(&conn->streamHandleIdMap, NULL);
        EAT_HashMapDestroy(&conn->streamIdMap, NULL);
        return false;
    }

    EAT_ListenerSslCtx *listenerSslCtx = NULL;
    if (role == EAT_SERVER && eat->binding && eat->binding->parent) {
        listenerSslCtx = &EAT_CONTAINER_OF(eat->binding->parent, EAT_ListenerBinding, binding)->listenerSslCtx;
    }
    if (!eat->enableOutOfBand) {
        err = EAT_CryptoInitialize(&conn->crypto, listenerSslCtx);
        if (err != EAT_ERROR_CODE_SUCCESS) {
            EAT_SenderFinalize(&conn->packetSender);
            EAT_ReceiverFinalize(&conn->packetReceiver);
            EAT_HashMapDestroy(&conn->streamHandleIdMap, NULL);
            EAT_HashMapDestroy(&conn->streamIdMap, NULL);
            EAT_StreamIdManagerFinalize(&conn->bidirectionalStreamIdManager);
            EAT_StreamIdManagerFinalize(&conn->unidirectionalStreamIdManager);
            return false;
        }
    }

    EAT_ConnInitAlarms(conn);
    EAT_ConnNotifierInit(conn);
    ConnInitCache(conn);

    atomic_init(&conn->nextStreamHandleId, 0);
    HLIST_INIT(&conn->activeStreamList);
    (void)PlatMutexInit(&conn->streamHandleIdMapMutex, false);
    (void)PlatMutexInit(&conn->streamIdMapMutex, false);

    HLIST_INIT(&conn->datagramList);

    return true;
}

bool EAT_ValidateTpStringForZeroRtt(const char *s)
{
    if (!s || !*s) {
        return false;
    }

    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        len--;
    }
    if (len == 0) {
        return false;
    }

    bool ok = false;
    const char *p = s;
    const char *end = s + len;

    while (p < end) {
        if (!isalpha((unsigned char)*p) && *p != '_') {
            return false;
        }
        while (isalnum((unsigned char)*p) || *p == '_') {
            p++;
        }
        if (*p++ != '=') {
            return false;
        }

        const char *start = p;
        while (*p && *p != ';') {
            if (!isdigit((unsigned char)*p)) {
                return false;
            }
            p++;
        }
        if (p == start) {
            return false;
        }

        errno = 0;
        unsigned long long v = strtoull(start, NULL, 10);
        if (errno == ERANGE || v > UINT64_MAX) {
            return false;
        }

        ok = true;
        if (*p == ';') {
            p++;
        }
    }
    return ok;
}

EAT_Connection *EAT_ConnCreate(EAT_Role role, EAT *eat, const EAT_Config *config)
{
    if (EAT_ConnParamCheck(role) != EAT_ERROR_CODE_SUCCESS) {
        return NULL;
    }

    EAT_Connection *conn = calloc(1, sizeof(EAT_Connection));
    if (conn == NULL) {
        return NULL;
    }

    conn->base.eat = eat;
    conn->base.role = role;
    conn->cidLength = EAT_CID_LEN;
    conn->srcCidLimit = EAT_CONNECTION_ID_ACTIVE_COUNT;
    conn->state.flags = 0U;
    conn->totalPingReceived = 0U;
    conn->binding = eat->binding;
    conn->totalCountUpdateStats = 0U;
    conn->isAtFullBandwidth = false;

    EAT_ConnSetDefaultConfig(conn);
    EAT_ConnSetFromConfig(conn, config);

    // Set earlyDataAttempted flag if session/tp are present for QUIC 0-RTT resumption
    conn->earlyDataAttempted = false;
    if (conn->protocol == EAT_PROTOCOL_QUIC && conn->base.config.session != NULL &&
        conn->base.config.sessionLen > 0 && conn->base.config.resume_tp_str != NULL &&
        EAT_ValidateTpStringForZeroRtt(conn->base.config.resume_tp_str)) {
        conn->earlyDataAttempted = true;
        EAT_LOG_INFO("conn:%lu 0-RTT resumption enabled: session/tp present", EAT_GetConnSrcCid(conn));
        EAT_TransportParameters tp = {0};
        if (EAT_TransportParametersParseFromString(&tp, conn->base.config.resume_tp_str)) {
            if (tp.isSet.initialMaxStreamsBidi) {
                conn->base.transportParametersRemote.initialMaxStreamsBidi = tp.initialMaxStreamsBidi;
            }
            if (tp.isSet.initialMaxStreamsUni) {
                conn->base.transportParametersRemote.initialMaxStreamsUni = tp.initialMaxStreamsUni;
            }
            if (tp.isSet.initialMaxData) {
                conn->base.transportParametersRemote.initialMaxData = tp.initialMaxData;
            }
            if (tp.isSet.initialMaxStreamDataBidiLocal) {
                conn->base.transportParametersRemote.initialMaxStreamDataBidiLocal = tp.initialMaxStreamDataBidiLocal;
            }
            if (tp.isSet.initialMaxStreamDataBidiRemote) {
                conn->base.transportParametersRemote.initialMaxStreamDataBidiRemote = tp.initialMaxStreamDataBidiRemote;
            }
            if (tp.isSet.initialMaxStreamDataUni) {
                conn->base.transportParametersRemote.initialMaxStreamDataUni = tp.initialMaxStreamDataUni;
            }
        }
    }

    if (!EAT_ConnInitialize(conn, role, eat)) {
        free(conn);
        return NULL;
    }

    EAT_LOG_DTL("conn:%lu created.", EAT_GetConnSrcCid(conn));
    return conn;
}

static void EAT_ConnFreeAllCids(EAT_Connection *connection)
{
    if (connection->srcCid != NULL) {
        free(connection->srcCid);
        connection->srcCid = NULL;
    }

    if (connection->dstCid != NULL) {
        free(connection->dstCid);
        connection->dstCid = NULL;
    }
}

static void EAT_ConnCancelAllAlarms(EAT_Connection *connection)
{
    EAT_LOG_DTL("conn:%lu cancel all alarms.", EAT_GetConnSrcCid(connection));
    for (EAT_ConnAlarmType type = 0; type < EAT_CONN_ALARM_CNT; ++type) {
        connection->alarms[type].expirationTime = UINT64_MAX;
    }
}

void EAT_ConnDestroy(EAT_Connection *connection)
{
    if (connection == NULL) {
        return;
    }

    EAT_Stream *stream = NULL;
    EAT_Stream *next = NULL;
    HLIST_FOR_EACH_SAFE(stream, next, EAT_Stream, node, &connection->activeStreamList) {
        EAT_LOG_INFO("conn: %lu forcibly closes stream: %lu", EAT_GetConnSrcCid(connection), stream->streamId);
        EAT_ConnOnStreamClosed(connection, stream);
    }

    EAT_CryptoFinalize(&connection->crypto);
    EAT_SenderFinalize(&connection->packetSender);
    EAT_ReceiverFinalize(&connection->packetReceiver);

    // Both of these maps contain the same stream objects, only need to destroy once
    // Note: when this function is called, |streamHandleIdMap| cannot be accessed by any stream API calls in the API
    // thread, so no need to protect this call with mutex
    EAT_HashMapDestroy(&connection->streamHandleIdMap, (EAT_HashMapValueDestructor)EAT_StreamDestroy);
    EAT_HashMapDestroy(&connection->streamIdMap, NULL);
    PlatMutexDestroy(&connection->streamHandleIdMapMutex);
    PlatMutexDestroy(&connection->streamIdMapMutex);
    EAT_StreamIdManagerFinalize(&connection->bidirectionalStreamIdManager);
    EAT_StreamIdManagerFinalize(&connection->unidirectionalStreamIdManager);
    if (!HLIST_EMPTY(&connection->datagramList)) {
        DatagramItem *datagram = NULL;
        HLIST_FOR_EACH_POP(datagram, DatagramItem, node, &connection->datagramList)
        {
            free(datagram);
        }
        EAT_LOG_WARN("conn:%lu destroy with datagrams", EAT_GetConnSrcCid(connection));
    }
    EAT_ConnCancelAllAlarms(connection);
    EAT_ConnFreeAllCids(connection);
    EAT_CacheUninit(&connection->freeFrames);

    if (connection->closeDetail != NULL) {
        free(connection->closeDetail);
        connection->closeDetail = NULL;
    }

    if (connection->timeWaitPkt != NULL) {
        free(connection->timeWaitPkt);
        connection->timeWaitPkt = NULL;
        connection->timeWaitPktLen = 0;
    }

    if (connection->token != NULL) {
        if (connection->tokenLen > 0) {
            (void)memset_s(connection->token, (size_t)connection->tokenLen, 0, (size_t)connection->tokenLen);
        }
        free(connection->token);
        connection->token = NULL;
        connection->tokenLen = 0;
    }

    ConnUninitCache(connection);
}

static void EAT_ConnSetMtuFromConfig(EAT_Connection *connection, const EAT_Config *config)
{
    EAT_ConnConfig *connConfig = &connection->base.config;
    connConfig->mtu = connection->base.eat->ioHandler.getMtu();
}

static bool CheckParam(EAT_Connection *connection, const EAT_Config *config)
{
    if ((connection == NULL) || (config == NULL)) {
        EAT_LOG_WARN("conn:%lu invalid parameter.", EAT_GetConnSrcCid(connection));
        return false;
    }

    if (connection->state.isConnectStart == 1U) {
        EAT_LOG_WARN("conn:%lu should called before initialize connection.", EAT_GetConnSrcCid(connection));
        return false;
    }
    return true;
}

static void EAT_ConfigTransportParameters(EAT_TransportParameters *connTPConfig,
                                          const EAT_Config *eatConfig)
{
    if (connTPConfig == NULL || eatConfig == NULL) {
        return;
    }
    if (eatConfig->keepAliveTimeoutMs != 0) {
        connTPConfig->maxIdleTimeoutMs = eatConfig->keepAliveTimeoutMs;
    }
    if (eatConfig->initialMaxStreamDataBidiLocal != 0) {
        connTPConfig->initialMaxStreamDataBidiLocal = eatConfig->initialMaxStreamDataBidiLocal;
    }
    if (eatConfig->initialMaxStreamDataBidiRemote != 0) {
        connTPConfig->initialMaxStreamDataBidiRemote = eatConfig->initialMaxStreamDataBidiRemote;
    }
    if (eatConfig->initialMaxStreamDataUni != 0) {
        connTPConfig->initialMaxStreamDataUni = eatConfig->initialMaxStreamDataUni;
    }
    if (eatConfig->initialMaxStreamsBidi != 0) {
        connTPConfig->initialMaxStreamsBidi = eatConfig->initialMaxStreamsBidi;
    }
    if (eatConfig->initialMaxStreamsUni != 0) {
        connTPConfig->initialMaxStreamsUni = eatConfig->initialMaxStreamsUni;
    }
}

void EAT_ConnSetFromConfig(EAT_Connection *connection, const EAT_Config *config)
{
    if (!CheckParam(connection, config)) {
        return;
    }

    EAT_ConnConfig *connConfig = &connection->base.config;
    if (config->handshakeTimeoutMs > 0) {
        connConfig->handshakeTimeoutMs = config->handshakeTimeoutMs;
    }

    if (config->handshakePtoTimeoutMs > 0) {
        connConfig->handshakePtoTimeoutMs = config->handshakePtoTimeoutMs;
    }

    if (config->keepAliveTimeoutMs > 0) {
        connConfig->keepAliveTimeoutMs = config->keepAliveTimeoutMs;
        if (!connection->base.eat->enableOutOfBand) {
            connConfig->keepAliveIntervalMs =
                EAT_MIN(connConfig->transportParametersLocal.maxIdleTimeoutMs / EAT_KEEP_ALIVE_FREQUENCY,
                    EAT_DEFAULT_KEEP_ALIVE_INTERVAL_MS);
        }
    }

    if ((config->initialReceiveWindow >= EAT_MIN_INITIAL_RECEIVE_WINDOW) &&
        (config->initialReceiveWindow <= EAT_MAX_INITIAL_RECEIVE_WINDOW)) {
        connConfig->receiveWindow = config->initialReceiveWindow;
        connConfig->transportParametersLocal.initialMaxData = config->initialReceiveWindow;
    }

    connConfig->privateKeyString = config->privateKeyString;
    connConfig->certString = config->certString;
    connConfig->certVerifyClient = config->certVerifyClient;

    connConfig->disableEncrypt = config->disableEncrypt;
    connConfig->headerVersion = config->headerVersion;

    connConfig->session = config->session;
    connConfig->sessionLen = config->sessionLen;
    connConfig->resume_tp_str = config->resume_tp_str;

    connConfig->ccAlgorithm = config->ccAlgorithm;
    connection->base.eat->stats.ccAlgorithm = config->ccAlgorithm;
    connConfig->enableDiscoverMtu = config->enableDiscoverMtu;
    EAT_ConnSetMtuFromConfig(connection, config);
    if (config->enableUpdateStats && (config->processStatsPeriodMs > 0)) {
        connConfig->enableUpdateStats = true;
        connConfig->processStatsPeriodMs = config->processStatsPeriodMs;
        if (config->statsChangeThresholdPercent != 0) {
            connConfig->statsChangeThresholdPercent = config->statsChangeThresholdPercent;
        }
    }
    if (connection->base.role == EAT_CLIENT) {
        connConfig->tpgn = config->tpgn;
        connConfig->tpgnFlag = config->tpgnFlag;
    }
    if (connection->base.role != EAT_LISTENER && config->powerStartBytes > 0U && config->powerStartRate > 0U) {
        connConfig->powerStartBytes = config->powerStartBytes;
        connConfig->powerStartRate = config->powerStartRate;
    }

    if (config->savedState != NULL) {
        connConfig->savedState = *config->savedState;
    }
    connConfig->ubConfig = config->ubConfig;

    connConfig->updateRangeWithPeerKnowsLargestAck = config->updateRangeWithPeerKnowsLargestAck;
    connConfig->ackFrequency = config->ackFrequency == 0 ? EAT_DEFAULT_ACK_FREQUENCY : config->ackFrequency;
    connConfig->granularityTimeUs =
        config->granularityTimeUs == 0 ? EAT_ALARM_GRANULARITY_US : config->granularityTimeUs;
    connConfig->ackGranularityTimeUs =
        config->ackGranularityTimeUs == 0 ? connConfig->granularityTimeUs : config->ackGranularityTimeUs;
    EAT_ConfigTransportParameters(&connConfig->transportParametersLocal, config);
    connConfig->alpn = config->alpn == NULL ? EAT_DEFAULT_ALPN : config->alpn;
    connection->protocol = config->protocol;
    connConfig->sni = config->sni;

    // Token: copy from config (for 0-RTT resumption)
    // Token received from server via NEW_TOKEN frame, used in Initial packet's retry token field
    if (connection->protocol == EAT_PROTOCOL_QUIC && config->token != NULL && config->tokenLen > 0) {
        if (connection->token != NULL) {
            (void)memset_s(connection->token, (size_t)connection->tokenLen, 0, (size_t)connection->tokenLen);
            free(connection->token);
            connection->token = NULL;
            connection->tokenLen = 0;
        }
        connection->token = (uint8_t*)malloc((size_t)config->tokenLen);
        if (connection->token != NULL) {
            (void)memcpy_s(connection->token, (size_t)config->tokenLen, config->token, (size_t)config->tokenLen);
            connection->tokenLen = config->tokenLen;
            EAT_LOG_DTL(
                "conn:%lu copied token from config, len:%u", EAT_GetConnSrcCid(connection), connection->tokenLen);
        }
    }
}

static void EAT_ConnOnHandshakeExpire(EAT_Connection *connection, uint64_t now)
{
    connection->state.lastErrorCode = EAT_ERROR_CODE_HANDSHAKE_TIMEOUT;
    EAT_LOG_WARN("conn:%lu handshake timeout expired after %lu ms", EAT_GetConnSrcCid(connection),
        EAT_USTOMS(now - connection->state.timeOfStartConnection));

    for (int i = 0; i < EAT_ENCRYPTION_LEVEL_NUMS; i++) {
        EAT_LOG_WARN("send: next send offset:%lu, stream bytes consumed:%lu, unacked offset:%lu. recv: "
                     "highest offset:%lu, write offset:%lu, read offset:%lu",
            connection->crypto.sendBuffer[i].nextSendOffset,
            connection->crypto.sendBuffer[i].streamBytesConsumed,
            connection->crypto.sendBuffer[i].unAckedOffset,
            connection->crypto.recvBuffer[i].highestOffset,
            connection->crypto.recvBuffer[i].writeOffset,
            connection->crypto.recvBuffer[i].readOffset);
    }

    char *errorDetail = "handshake timeout";
    EAT_ConnTearDown(connection, true, false, EAT_TRANSPORT_ERROR_INTERNAL_ERROR, errorDetail);
}

static void EAT_ConnSetHandshakeTimeoutAlarm(EAT_Connection *connection)
{
    uint64_t expirationTime =
        connection->state.timeOfStartConnection + EAT_MSTOUS(connection->base.config.handshakeTimeoutMs);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_HANDSHAKE_TIMEOUT, expirationTime);
}

static void EAT_ConnOnNetworkIdleDetectedExpire(EAT_Connection *connection, uint64_t now)
{
    connection->state.lastErrorCode = EAT_ERROR_CODE_NETWORK_IDLE_TIMEOUT;
    uint64_t lastActiveTime =
        EAT_MAX(connection->state.timeOfFirstSentPacketAfterRecv, connection->state.timeOfLastReceivedPacket);
    uint64_t networkIdleDuration = EAT_USTOMS(now - lastActiveTime);
    if (networkIdleDuration < (uint64_t)connection->base.config.keepAliveTimeoutMs) {
        EAT_ConnSetNetworkIdleAlarm(connection);
        return;
    }

    EAT_LOG_INFO("conn:%lu no network activity after %lu ms", EAT_GetConnSrcCid(connection), networkIdleDuration);
    char *errorDetail = "no network activity";
    EAT_ConnTearDown(connection, true, true, EAT_TRANSPORT_ERROR_INTERNAL_ERROR, errorDetail);
}

static void EAT_ConnSetNetworkIdleAlarm(EAT_Connection *connection)
{
    uint64_t lastActiveTime =
        EAT_MAX(connection->state.timeOfFirstSentPacketAfterRecv, connection->state.timeOfLastReceivedPacket);
    uint64_t expirationTime = lastActiveTime + EAT_MSTOUS(connection->base.config.keepAliveTimeoutMs);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_NETWORK_IDLE, expirationTime);
}

static void EAT_ConnOnKeepAliveExpire(EAT_Connection *connection, uint64_t now)
{
    uint64_t lastActiveTime = connection->state.timeOfLastSentPacket;
    uint64_t networkIdleDuration = EAT_USTOMS(now - lastActiveTime);
    if (networkIdleDuration >= (uint64_t)connection->base.config.keepAliveIntervalMs) {
        // 1) clients send PINGs to prevent NAT timeouts.
        // 2) both clients and servers send PINGs to keep the connection alive.
        EAT_SenderSendPing(&connection->packetSender);
    }
}

void EAT_ConnSetKeepAliveAlarm(EAT_Connection *connection)
{
    if (connection->base.config.keepAliveIntervalMs == 0LLU) {
        EAT_LOG_DTL("conn:%lu don't do keep alive.", EAT_GetConnSrcCid(connection));
        return;
    }

    if (!EAT_ConnIsHandshakeCompleted(connection) || EAT_ConnIsClosed(connection)) {
        return;
    }

    uint64_t expirationTime =
        connection->state.timeOfLastSentPacket + EAT_MSTOUS(connection->base.config.keepAliveIntervalMs);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_KEEP_ALIVE, expirationTime);
}

static void EAT_StreamEventCallback(EAT_Connection *connection, void *streamUserObject, EAT_StreamParam *streamParam,
    EAT_ErrorCode errCode, const char *errDetail)
{
    EAT_ApiEventHandler *eventHandler = &connection->base.eat->eventHandler;
    if (streamParam->isQuicStream && eventHandler->onQuicStreamEvent != NULL) {
        eventHandler->onQuicStreamEvent(
            connection->base.eat, streamUserObject, streamParam->quicStreamId, errCode, errDetail);
    }
    if (!streamParam->isQuicStream && eventHandler->onStreamEvent != NULL) {
        eventHandler->onStreamEvent(
            connection->base.eat, eventHandler->user, streamParam->streamHandleId, errCode, errDetail);
    }
}

/* Callback when RESET_STREAM frame is received from peer */
void EAT_ConnOnStreamResetReceived(EAT_Connection *connection, EAT_Stream *stream)
{
    EAT_ApiEventHandler *eventHandler = &connection->base.eat->eventHandler;
    if (eventHandler->onQuicStreamEvent != NULL) {
        eventHandler->onQuicStreamEvent(connection->base.eat, stream->userObject, stream->streamId,
            EAT_ERROR_CODE_STREAM_PEER_SEND_ABORTED, "RESET_STREAM received");
    }
    if (eventHandler->onStreamEvent != NULL) {
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, stream->streamHandleId,
            EAT_ERROR_CODE_STREAM_PEER_SEND_ABORTED, "RESET_STREAM received");
    }
}

/* Callback when STOP_SENDING frame is received from peer */
void EAT_ConnOnStreamStopSendingReceived(EAT_Connection *connection, EAT_Stream *stream)
{
    EAT_ApiEventHandler *eventHandler = &connection->base.eat->eventHandler;
    if (eventHandler->onQuicStreamEvent != NULL) {
        eventHandler->onQuicStreamEvent(connection->base.eat, stream->userObject, stream->streamId,
            EAT_ERROR_CODE_STREAM_PEER_RECEIVE_ABORTED, "STOP_SENDING received");
    }
    if (eventHandler->onStreamEvent != NULL) {
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, stream->streamHandleId,
            EAT_ERROR_CODE_STREAM_PEER_RECEIVE_ABORTED, "STOP_SENDING received");
    }
}

static void EAT_ConnOnLossDetectionExpire(EAT_Connection *connection, uint64_t now)
{
    EAT_PacketSentManager *sentManager = &connection->packetSender.sentManager;
    EAT_PacketNumberSpace space;
    uint64_t lossTime = EAT_PacketSentManagerGetLossTime(sentManager, &space);
    // Time threshold loss Detection
    if (lossTime != 0) {
        EAT_LOG_DTL("ConnOnLossDetection : loss timeout , space : %u .", (uint32_t)space);
        EAT_PacketSentManagerInvokeLossDetection(sentManager, space, now);
        EAT_ConnSetLossDetectionAlarm(connection, now);
        if (EAT_ConnIsPacingAlarmSet(connection)) {
            EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_PACING);
        }
        return;
    }

    if (sentManager->inFlightBytes > 0U) {
        (void)EAT_PacketSentManagerGetPtoTime(sentManager, &space);
        EAT_LOG_DTL("ConnOnLossDetection : pto timeout , space : %u .", (uint32_t)space);
        EAT_ConnSendProbePackets(connection, space);
    } else {
        if (EAT_ConnIsPeerCompleteAddressValidation(connection)) {
            EAT_LOG_WARN("ConnOnLossDetection : peer validated address while inflight bytes is 0");
            return;
        }
        if (EAT_ConnIsDecryptionKeyAvailable(connection, EAT_ENCRYPTION_LEVEL_HANDSHAKE)) {
            EAT_SenderMaybeSendPingAtLevel(&connection->packetSender, EAT_ENCRYPTION_LEVEL_HANDSHAKE);
        } else {
            EAT_SenderMaybeSendPingAtLevel(&connection->packetSender, EAT_ENCRYPTION_LEVEL_INITIAL);
        }
    }

    sentManager->ptoCount++;
    EAT_ConnSetLossDetectionAlarm(connection, now);
    if (EAT_ConnIsPacingAlarmSet(connection)) {
        EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_PACING);
    }
}

void EAT_ConnSetLossDetectionAlarm(EAT_Connection *connection, uint64_t now)
{
    if (connection == NULL || EAT_ConnIsClosed(connection)) {
        return;
    }

    EAT_PacketSentManager *sentManager = &connection->packetSender.sentManager;
    EAT_PacketNumberSpace space;

    uint64_t lossTime = EAT_PacketSentManagerGetLossTime(sentManager, &space);
    if (lossTime != 0U) {
        EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_LOST_DETECTION, lossTime);
        EAT_LOG_DTL("SetLossDetectionAlarm : lossTimeout %lu ,interval %lu ", lossTime,
            (lossTime > now) ? (lossTime - now) : 0U);
        return;
    }

    // check anti-amplification limit later
    // Don't arm timer if there are no ack-eliciting packets in flight.
    if (sentManager->inFlightBytes == 0 && EAT_ConnIsPeerCompleteAddressValidation(connection)) {
        EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_LOST_DETECTION);
        return;
    }

    uint64_t timeout = EAT_PacketSentManagerGetPtoTime(sentManager, &space);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_LOST_DETECTION, timeout);
}

static void EAT_ConnOnAckDelayAlarmExpire(EAT_Connection *connection, uint64_t now)
{
    EAT_ConnMaybeSendAck(connection);
    connection->state.timeOfLastSentAck = now;
    EAT_ConnSetAckAlarm(connection);
}

void EAT_ConnSetAckAlarm(EAT_Connection *connection)
{
    if (!EAT_ConnIsHandshakeCompleted(connection) || EAT_ConnIsClosed(connection)) {
        return;
    }
    uint64_t ackTime = connection->state.timeOfLastSentAck + EAT_ConnGetMaxAckDelay(connection);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_ACK_DELAY, ackTime);
}

static void EAT_ConnOnPacingAlarmExpire(EAT_Connection *connection, uint64_t now)
{}

void EAT_ConnSetPacingAlarm(EAT_Connection *connection)
{
    if (!EAT_ConnIsHandshakeCompleted(connection) || EAT_ConnIsClosed(connection)) {
        return;
    }
    if (!EAT_ConnIsCongestionControlEnabled(connection)) {
        return;
    }

    uint64_t now = EAT_MAX(connection->roundStartTime, connection->state.timeOfLastReceivedPacket);
    now = EAT_MAX(now, connection->state.timeOfLastSentPacket);
    uint64_t expirationTime = EAT_SenderGetSendingTime(&connection->packetSender, now);
    if (expirationTime == now) {
        EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_PACING);
        return;
    }

    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_PACING, expirationTime);
}

bool EAT_ConnIsPacingAlarmSet(EAT_Connection *connection)
{
    if (!EAT_ConnIsCongestionControlEnabled(connection)) {
        return false;
    }

    return connection->alarms[EAT_CONN_ALARM_PACING].expirationTime != UINT64_MAX;
}

static void EAT_ConnReportStatsAlarmExpire(EAT_Connection *connection, uint64_t now)
{
    if (connection == NULL || connection->base.eat == NULL) {
        return;
    }

    if (connection->base.config.enableUpdateStats) {
        ++connection->totalCountUpdateStats;
        PlatMutexLock(&connection->base.eat->statsMutex);
        EAT_UpdateStats(connection);
        PlatMutexUnlock(&connection->base.eat->statsMutex);
    }

    uint64_t expirationTime = now + EAT_MSTOUS(connection->base.config.processStatsPeriodMs);
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_REPORT_STATS, expirationTime);
}

static void EAT_ConnInitAlarms(EAT_Connection *connection)
{
    for (EAT_ConnAlarmType type = 0; type < EAT_CONN_ALARM_CNT; ++type) {
        connection->alarms[type].expirationTime = UINT64_MAX;
    }
    connection->alarms[EAT_CONN_ALARM_HANDSHAKE_TIMEOUT].onAlarmCb = EAT_ConnOnHandshakeExpire;
    connection->alarms[EAT_CONN_ALARM_NETWORK_IDLE].onAlarmCb = EAT_ConnOnNetworkIdleDetectedExpire;
    connection->alarms[EAT_CONN_ALARM_KEEP_ALIVE].onAlarmCb = EAT_ConnOnKeepAliveExpire;
    connection->alarms[EAT_CONN_ALARM_LOST_DETECTION].onAlarmCb = EAT_ConnOnLossDetectionExpire;
    connection->alarms[EAT_CONN_ALARM_ACK_DELAY].onAlarmCb = EAT_ConnOnAckDelayAlarmExpire;
    connection->alarms[EAT_CONN_ALARM_PACING].onAlarmCb = EAT_ConnOnPacingAlarmExpire;
    connection->alarms[EAT_CONN_ALARM_MTU_DISCOVER].onAlarmCb = EAT_ConnOnMtuDAlarmExpire;
    connection->alarms[EAT_CONN_ALARM_REPORT_STATS].onAlarmCb = EAT_ConnReportStatsAlarmExpire;
}

static bool EAT_ConnStartClientConnection(EAT_Connection *connection)
{
    EAT_LOG_INFO(
        "client: get tpgn :%u, get tpgnFlag:%hhu", connection->base.config.tpgn, connection->base.config.tpgnFlag);
    connection->dstCid = EAT_ConnNewRandomCid(connection->base.config.tpgn, connection->base.config.tpgnFlag);
    if (connection->dstCid == NULL) {
        EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(connection), "generate dst cid failed.");
        connection->state.isClosedByLocal = 1;
        return false;
    }
    connection->dstCid->state.isUsed = 1U;
    connection->originDestCid = connection->dstCid;

    connection->srcCid = EAT_ConnNewSourceCid(connection);
    if (connection->srcCid == NULL) {
        EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(connection), "generate src cid failed.");
        free(connection->dstCid);
        connection->dstCid = NULL;
        connection->state.isClosedByLocal = 1;
        return false;
    }
    connection->srcCid->state.isUsed = 1U;
    connection->srcCidCount++;
    connection->originCid = connection->srcCid;
    connection->versionNegotiated = false;
    if (EAT_CryptoGenInitialLevelSecret(&connection->crypto) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR(
            "conn:%lu initialize failed because %s", EAT_GetConnSrcCid(connection), "gen initial secret failed.");
        free(connection->srcCid);
        free(connection->dstCid);
        connection->srcCid = NULL;
        connection->dstCid = NULL;
        connection->state.isClosedByLocal = 1;
        return false;
    }
    return true;
}

static bool EAT_ConnStartServerConnection(EAT_Connection *connection)
{
    connection->dstCid = EAT_ConnNewRandomCid(0, 0);
    if (connection->dstCid == NULL) {
        EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(connection), "generate dst cid failed.");
        connection->state.isClosedByLocal = 1;
        return false;
    }
    connection->srcCid = EAT_ConnNewCid(connection->binding->originCid, connection->binding->originCidLen);
    if (connection->srcCid == NULL) {
        EAT_LOG_ERR("conn:%lu initialize failed because %s", EAT_GetConnSrcCid(connection), "generate src cid failed.");
        free(connection->dstCid);
        connection->dstCid = NULL;
        connection->state.isClosedByLocal = 1;
        return false;
    }
    connection->originDestCid = connection->srcCid;
    return true;
}

static void EAT_ConnSetStats(EAT_Connection *connection)
{
    connection->state.isConnectStart = 1U;
    connection->state.timeOfStartConnection = EAT_CurrentTimeUs64();
    connection->state.timeOfLastReceivedPacket = connection->state.timeOfStartConnection;
    connection->state.timeOfLastSentPacket = connection->state.timeOfStartConnection;
    connection->state.timeOfFirstSentPacketAfterRecv = connection->state.timeOfStartConnection;
}

void EAT_ConnRestoreChangeState(EAT_Connection *connection)
{
    connection->quicVersion = EAT_QUIC_VERSION_LATEST;
    if (connection->base.role == EAT_LISTENER) {
        return;
    }
    if (connection->base.role == EAT_CLIENT) {
        connection->dstCid->state.isUsed = 1U;
    }
    connection->srcCid->state.isUsed = 1U;
    connection->srcCidCount++;
    connection->originCid = connection->srcCid;
}

bool EAT_ConnStartRestoreConnection(EAT_Connection *connection, EAT *eat)
{
    if (!eat->enableOutOfBand) {
        return false;
    }
    EAT_ConnRestoreChangeState(connection);
    if (connection->base.config.enableDiscoverMtu) {
        EAT_SenderSetMaxPacketLen(
            &connection->packetSender, EAT_MaxUdpPayloadSize(connection, connection->mtuDiscovery.mtu));
    } else {
        EAT_SenderSetMaxPacketLen(
            &connection->packetSender, EAT_MaxUdpPayloadSize(connection, connection->base.config.mtu));
    }
    EAT_ConnSetStats(connection);
    if (connection->base.role != EAT_LISTENER) {
        EAT_ConnSetNetworkIdleAlarm(connection);
    }
    EAT_ConnRestoreOnHandshakeComplete(connection);
    connection->packetReceiver.lastDecryptedPacketLevel = EAT_ENCRYPTION_LEVEL_1_RTT;
    connection->packetSender.encryptLevel = EAT_ENCRYPTION_LEVEL_1_RTT;
    return true;
}

static void EAT_ConnSetPktNumWithNoRetransFrames(EAT_Connection *connection)
{
    connection->pktCountWithNoRetransFrames = 0;
    connection->maxPktCountWithNoRetransFrames = EAT_MAX_PKT_COUNT_WITH_NO_RETRANS_FRAMES;
}

bool EAT_ConnStartConnection(EAT_Connection *connection, uint32_t eatVersion)
{
    if (connection == NULL) {
        return false;
    }

    connection->quicVersion = eatVersion;
    if (connection->base.role == EAT_CLIENT) {
        if (!EAT_ConnStartClientConnection(connection)) {
            return false;
        }
    } else if (connection->base.role == EAT_SERVER) {
        // for server accept connection
        if (!EAT_ConnStartServerConnection(connection)) {
            return false;
        }
    }

    if (connection->base.config.enableDiscoverMtu) {
        EAT_SenderSetMaxPacketLen(&connection->packetSender, EAT_MIN_UDP_PAYLOAD_SIZE);
    } else {
        EAT_SenderSetMaxPacketLen(
            &connection->packetSender, EAT_MaxUdpPayloadSize(connection, connection->base.config.mtu));
    }
    if (!EAT_CryptoStartConnection(&connection->crypto)) {
        free(connection->srcCid);
        free(connection->dstCid);
        connection->srcCid = NULL;
        connection->dstCid = NULL;
        connection->state.isClosedByLocal = 1;
        return false;
    }

    EAT_ConnSetStats(connection);
    if (connection->base.role != EAT_LISTENER) {
        EAT_ConnSetHandshakeTimeoutAlarm(connection);
        EAT_ConnSetNetworkIdleAlarm(connection);
    }
    if (connection->base.config.updateRangeWithPeerKnowsLargestAck) {
        // 非可重传包计数初始化
        EAT_ConnSetPktNumWithNoRetransFrames(connection);
    }
    EAT_LOG_DTL("conn:%lu start connection handshake success", EAT_GetConnSrcCid(connection));
    return true;
}

void EAT_ConnTearDown(
    EAT_Connection *connection, bool closeFromLocal, bool silentClose, uint64_t error, const char *errorDetail)
{
    bool isSilent = silentClose;
    EAT_LOG_INFO("conn:%lu teardown from local:%d because %s",
        EAT_GetConnSrcCid(connection),
        closeFromLocal,
        errorDetail ? errorDetail : "unknown");
    // flush ack when connection tear down
    EAT_SenderSendAck(&connection->packetSender);
    if (closeFromLocal) {
        if (connection->state.isClosedByLocal == 1U) {
            // close done.
            return;
        }

        connection->state.isClosedByLocal = 1U;
        if (connection->state.isClosedByPeer == 1U) {
            // peer closed first. peer close was acknowledged with connection close frame. do none thing.
            return;
        }

        // Locally closed first, all pending packets.
        // and enter 'closing period' to wait a (optional) connection close response from peer.
        EAT_SenderFlush(&connection->packetSender);
    } else {
        if (connection->state.isClosedByPeer == 1U) {
            // close done.
            return;
        }

        connection->state.isClosedByPeer = 1U;
        if (connection->state.isClosedByLocal == 1U) {
            // connection close frame was sent.
            // peer acknowledged our local close with close frame,
            // or peer is also is "closing period" before receive close form this end (both end send close
            // contemporaneous).
            return;
        }

        // peer closed first, we should acknowledge the close with a connection close frame.
        // and enter 'draining period' to flush out any leftover packets.
        if ((connection->state.isConnected == 0U) && EAT_ConnIsClient(connection)) {
            // server terminates a connection attempt.
            isSilent = true;
        }
    }

    EAT_LOG_DTL("conn:%lu teardown silentClose:%d clear things and send close frame", EAT_GetConnSrcCid(connection),
        isSilent ? 1 : 0);
    // Close all streams and clear all pending datagrams
    EAT_SenderOnConnectionTeardown(&connection->packetSender);
    EAT_ConnCancelAllAlarms(connection);

    connection->closeErrorCode = error;
    if (errorDetail != NULL) {
        connection->closeDetailLen = (uint32_t)(strlen(errorDetail) + 1);
        connection->closeDetail = (char *)malloc(connection->closeDetailLen);
        if (connection->closeDetail == NULL) {
            EAT_LOG_WARN("conn:%lu fail to alloc memory for closeDetail", EAT_GetConnSrcCid(connection));
            connection->closeDetailLen = 0;
        } else {
            if (strcpy_s(connection->closeDetail, connection->closeDetailLen, errorDetail) != EOK) {
                // in close process, not return in error
                EAT_LOG_ERR("conn teardown error in strcpy_s");
                free(connection->closeDetail);
                connection->closeDetail = NULL;
                connection->closeDetailLen = 0;
            }
        }
    }

    if (!isSilent && (connection->base.role != EAT_LISTENER)) {
        EAT_SenderSendConnectionClose(&connection->packetSender);
    }
}

void EAT_ConnCloseConnection(EAT_Connection *connection, uint64_t error, const char *errorDetail)
{
    if (connection == NULL) {
        return;
    }

    if (connection->state.isConnectStart == 0U) {
        EAT_LOG_WARN("connection was not start yet. do none thing");
        return;
    }

    connection->state.isClosedByApp = 1U;
    EAT_ConnTearDown(connection, true, false, error, errorDetail);
}

void EAT_ConnProcessReceivedPackets(EAT_Connection *connection)
{
    if (EAT_ConnIsClosed(connection)) {
        return;
    }
    EAT_ReceiverProcessPendingPackets(&connection->packetReceiver);
}

void EAT_ConnFlushPackets(EAT_Connection *connection)
{
    if (EAT_ConnIsClosed(connection) && (connection->state.isCloseFrameSent == 1U)) {
        return;
    }

    EAT_SenderFlush(&connection->packetSender);
    EAT_ConnSetLossDetectionAlarm(connection, connection->state.timeOfLastSentPacket);
}

uint64_t EAT_ConnNextProcessTime(EAT_Connection *connection)
{
    uint64_t now = connection->roundStartTime;
    if (!EAT_ConnIsClosed(connection) &&
        EAT_ReceiverHasPacketsToProcess(&connection->packetReceiver)) {
        return now;
    }

    uint64_t time = UINT64_MAX;
    for (EAT_ConnAlarmType type = 0; type < EAT_CONN_ALARM_CNT; ++type) {
        time = EAT_MIN(time, connection->alarms[type].expirationTime);
    }

    return time;
}

void EAT_ConnProcessExpiredTimer(EAT_Connection *connection)
{
    if (EAT_ConnIsClosed(connection)) {
        return;
    }

    uint64_t now = connection->roundStartTime;
    for (EAT_ConnAlarmType type = 0; type < EAT_CONN_ALARM_CNT; ++type) {
        if (connection->alarms[type].expirationTime > now) {
            continue;
        }
        connection->alarms[type].expirationTime = UINT64_MAX;
        connection->alarms[type].onAlarmCb(connection, now);
    }
}

void EAT_ConnSetAlarm(EAT_Connection *connection, EAT_ConnAlarmType type, uint64_t expirationTime)
{
    if ((connection == NULL) || (type >= EAT_CONN_ALARM_CNT)) {
        return;
    }
    connection->alarms[type].expirationTime = expirationTime;
}

void EAT_ConnCancelAlarm(EAT_Connection *connection, EAT_ConnAlarmType type)
{
    if ((connection == NULL) || (type >= EAT_CONN_ALARM_CNT)) {
        return;
    }
    connection->alarms[type].expirationTime = UINT64_MAX;
}

void EAT_ConnSendProbePackets(EAT_Connection *connection, EAT_PacketNumberSpace space)
{
    int8_t probeNum = EAT_PTO_PACKET_CNT_MAX;
    EAT_PacketSentManager *sentManager = &connection->packetSender.sentManager;
    PacketNumberQueue *unAckedPackets = &sentManager->unAckedPackets[space];
    connection->packetSender.pendingTimerTransmissionCount = 0;
    EAT_SerializedPacket *packet = NULL;

    PACKET_NUMBER_QUEUE_FOR_EACH(idx, unAckedPackets)
    {
        PacketNumberQueueNode *node = PacketNumberQueueFind(unAckedPackets, idx);
        if (node == NULL) {
            continue;
        }

        packet = EAT_CONTAINER_OF(node, EAT_SerializedPacket, unackedNode);
        if (packet != NULL && packet->isAckEliciting == 1 && packet->hasReTransmittableFrames == 1) {
            if (!EAT_PacketSentManagerMarkRetransmission(sentManager, packet, EAT_RETRANSMISSION_PTO)) {
                continue;
            }
            EAT_PacketSentManagerAddLost(sentManager, packet, false);
            probeNum--;
            connection->packetSender.pendingTimerTransmissionCount++;
        }

        if (probeNum == 0) {
            break;
        }
    }

    EAT_EncryptionLevel level = EAT_PktNumSpaceToEncryptionLevel(space);
    while (probeNum > 0) {
        EAT_SenderMaybeSendPingAtLevel(&connection->packetSender, level);
        probeNum--;
    }
}

bool EAT_ConnInsertToStreamHandleIdMap(EAT_Connection *connection, uint32_t streamHandleId, EAT_Stream *stream)
{
    EAT_Vector streamHandleIdKey = {
        .length = sizeof(uint32_t),
        .buffer = &streamHandleId,
    };
    PlatMutexLock(&connection->streamHandleIdMapMutex);
    if (!EAT_HashMapInsert(&connection->streamHandleIdMap, streamHandleIdKey, stream, NULL)) {
        PlatMutexUnlock(&connection->streamHandleIdMapMutex);
        return false;
    }
    PlatMutexUnlock(&connection->streamHandleIdMapMutex);

    return true;
}

bool EAT_ConnInsertToStreamIdMap(EAT_Connection *connection, uint64_t streamId, EAT_Stream *stream)
{
    EAT_Vector streamIdKey = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&connection->streamIdMapMutex);
    if (!EAT_HashMapInsert(&connection->streamIdMap, streamIdKey, stream, NULL)) {
        PlatMutexUnlock(&connection->streamIdMapMutex);
        return false;
    }
    PlatMutexUnlock(&connection->streamIdMapMutex);

    return true;
}

void EAT_ConnRemoveFromStreamHandleIdMap(EAT_Connection *connection, uint32_t streamHandleId)
{
    EAT_Vector streamHandleIdKey = {
        .length = sizeof(uint32_t),
        .buffer = &streamHandleId,
    };
    PlatMutexLock(&connection->streamHandleIdMapMutex);
    if (EAT_HashMapRemove(&connection->streamHandleIdMap, streamHandleIdKey) == NULL) {
        EAT_LOG_WARN("Failed to remove stream from streamHandleIdMap");
    }
    PlatMutexUnlock(&connection->streamHandleIdMapMutex);
}

void EAT_ConnRemoveFromStreamIdMap(EAT_Connection *connection, uint64_t streamId)
{
    EAT_Vector streamIdKey = {
        .length = sizeof(uint64_t),
        .buffer = &streamId,
    };
    PlatMutexLock(&connection->streamIdMapMutex);
    if (EAT_HashMapRemove(&connection->streamIdMap, streamIdKey) == NULL) {
        EAT_LOG_WARN("Failed to remove stream from streamIdMapMutex");
    }
    PlatMutexUnlock(&connection->streamIdMapMutex);
}

void EAT_ConnCreateStream(EAT_Connection *connection, uint32_t streamHandleId, const EAT_StreamConfig *streamConfig)
{
    EAT_ApiEventHandler *eventHandler = &connection->base.eat->eventHandler;

    EAT_Stream *stream = EAT_ConnFindStreamInStreamHandleIdMap(connection, streamHandleId);
    if (stream == NULL) {
        EAT_LOG_WARN("Failed to create stream, connection ID: %lu, streamHandleId: %u", EAT_GetConnSrcCid(connection),
            streamHandleId);
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, streamHandleId,
            EAT_ERROR_CODE_INVALID_STATE, "Failed to create stream");
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        EAT_LOG_WARN("Failed to create stream because connection is closed, connection ID: %lu, streamHandleId: %u",
            EAT_GetConnSrcCid(connection), streamHandleId);
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, streamHandleId,
            EAT_ERROR_CODE_INVALID_STATE, "Failed to create stream because connection is closed");
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return;
    }

    if (!EAT_StreamIdManagerCanCreateStream(&connection->bidirectionalStreamIdManager)) {
        EAT_LOG_WARN("Failed to create stream because self-created stream limit is reached, connection ID: %lu, "
                     "streamHandleId: %u",
            EAT_GetConnSrcCid(connection), streamHandleId);
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, streamHandleId,
            EAT_ERROR_CODE_INVALID_STATE, "Failed to create stream because self-created stream limit is reached");
        // Sends STREAMS_BLOCKED frames to notify the peer that new streams cannot be created
        EAT_SenderSetSendFlag(&connection->packetSender, EAT_SEND_FLAG_STREAMS_BLOCK);
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return;
    }

    uint64_t streamId = EAT_StreamIdManagerGetSelfCreatedStreamId(&connection->bidirectionalStreamIdManager);
    EAT_StreamAssignStreamId(stream, streamId);
    if (!EAT_ConnInsertToStreamIdMap(connection, streamId, stream)) {
        EAT_LOG_WARN("Failed to insert stream to streamIdMap, connection ID: %lu", EAT_GetConnSrcCid(connection));
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, streamHandleId, EAT_ERROR_CODE_OUT_OF_MEM,
            "Failed to insert stream to streamIdMap");
        EAT_ConnRemoveFromStreamHandleIdMap(connection, streamHandleId);
        EAT_StreamDestroy(stream);
        return;
    }

    HlistAddTail(&connection->activeStreamList, &stream->node);
    atomic_fetch_add(&connection->bidirectionalStreamIdManager.selfCreatedStreamCount, 1);
    EAT_LOG_DTL("Successfully creates stream, streamHandleId: %u, streamId: %lu", streamHandleId, streamId);
}

void EAT_ConnCreateQuicStream(
    EAT_Connection *connection, EAT_StreamParam *streamParam, const EAT_StreamConfig *streamConfig)
{
    EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(connection, streamParam->quicStreamId);
    if (stream == NULL) {
        EAT_LOG_WARN("Failed to create stream, connection ID: %lu, streamId: %lu", EAT_GetConnSrcCid(connection),
            streamParam->quicStreamId);
        EAT_StreamEventCallback(connection, NULL, streamParam, EAT_ERROR_CODE_INVALID_STATE, "Failed to create stream");
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        EAT_LOG_WARN("Failed to create QUIC stream because connection is closed, connection ID: %lu, streamId: %lu",
            EAT_GetConnSrcCid(connection), streamParam->quicStreamId);
        EAT_StreamEventCallback(connection, stream->userObject, streamParam, EAT_ERROR_CODE_INVALID_STATE,
            "Failed to create QUIC stream because connection is closed");
        EAT_ConnRemoveFromStreamIdMap(connection, stream->streamId);
        EAT_ConnRemoveFromStreamHandleIdMap(connection, stream->streamHandleId);
        EAT_StreamDestroy(stream);
        return;
    }

    bool isUnidirectionalStream = streamConfig->streamType == EAT_STREAM_TYPE_UNIDIRECTIONAL;
    // Determine if this is a unidirectional or bidirectional stream and check stream limits
    EAT_StreamIdManager *streamIdManager =
        isUnidirectionalStream ? &connection->unidirectionalStreamIdManager : &connection->bidirectionalStreamIdManager;

    // Add to active stream list
    HlistAddTail(&connection->activeStreamList, &stream->node);
    atomic_fetch_sub(&streamIdManager->selfCreatedStreamPending, 1);
    atomic_fetch_add(&streamIdManager->selfCreatedStreamCount, 1);

    // Check if stream limit is reached, Send STREAMS_BLOCKED frames to notify the peer when reach threshold.
    const char *streamType = isUnidirectionalStream ? "unidirectional" : "bidirectional";
    if (atomic_load(&streamIdManager->selfCreatedStreamCount) >= streamIdManager->selfCreatedStreamMaxCount) {
        EAT_SenderSetSendFlag(&connection->packetSender, isUnidirectionalStream ?
            EAT_SEND_FLAG_STREAMS_BLOCK_UNID : EAT_SEND_FLAG_STREAMS_BLOCK);
        EAT_LOG_INFO("threshold reached send STREAMS_BLOCK frames streamType: %s, selfCreatedStreamCount:%lu, "
            "selfCreatedStreamMaxCount:%lu.", streamType, atomic_load(&streamIdManager->selfCreatedStreamCount),
            streamIdManager->selfCreatedStreamMaxCount);
    }
    EAT_LOG_DTL("Successfully creates %s QUIC stream, streamHandleId: %u, streamId: %lu", streamType,
        streamParam->streamHandleId, streamParam->quicStreamId);
}

void EAT_ConnSendStream(
    EAT_Connection *connection, EAT_StreamParam *streamParam, uint8_t *data, uint64_t length, bool fin)
{
    EAT_Stream *stream = NULL;
    bool isQuicStream = streamParam->isQuicStream;
    if (isQuicStream) {
        stream = EAT_ConnFindStreamInStreamIdMap(connection, streamParam->quicStreamId);
    } else {
        stream = EAT_ConnFindStreamInStreamHandleIdMap(connection, streamParam->streamHandleId);
    }
    if (stream == NULL) {
        free(data);
        EAT_LOG_WARN("Failed to send stream data because stream doesn't exist, connection ID: %lu, %s: %lu",
            EAT_GetConnSrcCid(connection), isQuicStream ? "streamId" : "streamHandleId",
            isQuicStream ? streamParam->quicStreamId : (uint64_t)streamParam->streamHandleId);
        EAT_StreamEventCallback(connection, NULL, streamParam, EAT_ERROR_CODE_INVALID_STATE,
            "Failed to send stream data because stream doesn't exist");
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        free(data);
        EAT_LOG_WARN("Failed to send stream data because connection is closed, connection ID: %lu, %s: %lu",
            EAT_GetConnSrcCid(connection), isQuicStream ? "streamId" : "streamHandleId",
            isQuicStream ? streamParam->quicStreamId : (uint64_t)streamParam->streamHandleId);
        EAT_StreamEventCallback(connection, stream->userObject, streamParam, EAT_ERROR_CODE_INVALID_STATE,
            "Failed to send stream data because connection is closed");
        // No need to reduce |dataBuffered| if connection is closed
        return;
    }

    if (!EAT_StreamSaveStreamData(stream, data, length, fin)) {
        // Reduces |dataBuffered| if stream failed to save data
        (void)atomic_fetch_sub(&stream->sendBuffer.dataBuffered, length);
        free(data);
        EAT_LOG_WARN("Failed to save stream data, connection ID: %lu", EAT_GetConnSrcCid(connection));
        EAT_StreamEventCallback(
            connection, stream->userObject, streamParam, EAT_ERROR_CODE_INVALID_STATE, "Failed to save stream data");
        return;
    }
}

void EAT_ConnResetStream(EAT_Connection *connection, EAT_StreamParam *streamParam, uint64_t appError)
{
    EAT_Stream *stream = NULL;
    bool isQuicStream = streamParam->isQuicStream;
    if (isQuicStream) {
        stream = EAT_ConnFindStreamInStreamIdMap(connection, streamParam->quicStreamId);
    } else {
        stream = EAT_ConnFindStreamInStreamHandleIdMap(connection, streamParam->streamHandleId);
    }

    if (stream == NULL) {
        EAT_LOG_WARN("Failed to reset stream because stream doesn't exist, connection ID: %lu, %s: %lu",
            EAT_GetConnSrcCid(connection), isQuicStream ? "streamId" : "streamHandleId",
            isQuicStream ? streamParam->quicStreamId : (uint64_t)streamParam->streamHandleId);
        EAT_StreamEventCallback(connection, NULL, streamParam, EAT_ERROR_CODE_INVALID_STATE,
            "Failed to reset stream because stream doesn't exist");
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        EAT_LOG_WARN("Failed to reset stream because connection is closed, connection ID: %lu, %s: %lu",
            EAT_GetConnSrcCid(connection), isQuicStream ? "streamId" : "streamHandleId",
            isQuicStream ? streamParam->quicStreamId : (uint64_t)streamParam->streamHandleId);
        EAT_StreamEventCallback(connection, stream->userObject, streamParam, EAT_ERROR_CODE_INVALID_STATE,
            "Failed to reset stream because connection is closed");
        return;
    }

    uint64_t errorCode = streamParam->isQuicStream ? appError : EAT_STREAM_CANCELLED;
    EAT_StreamReset(stream, errorCode);
}

void EAT_ConnShutdownStream(
    EAT_Connection *connection, uint64_t streamId, EAT_QuicStreamShutdown shutdown, uint64_t appError)
{
    EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(connection, streamId);
    if (stream == NULL) {
        EAT_LOG_WARN("Failed to shutdown stream because stream doesn't exist, connection ID: %lu, streamId: %lu",
            EAT_GetConnSrcCid(connection), streamId);
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        EAT_LOG_WARN("Failed to shutdown stream because connection is closed, connection ID: %lu, streamId: %lu",
            EAT_GetConnSrcCid(connection), streamId);
        return;
    }

    EAT_StreamShutdown(stream, shutdown, appError);
}

void EAT_ConnStreamCanRead(EAT_Connection *connection, EAT_StreamParam *streamParam)
{
    EAT_Stream *stream = NULL;
    bool isQuicStream = streamParam->isQuicStream;
    if (isQuicStream) {
        stream = EAT_ConnFindStreamInStreamIdMap(connection, streamParam->quicStreamId);
    } else {
        stream = EAT_ConnFindStreamInStreamHandleIdMap(connection, streamParam->streamHandleId);
    }
    if (stream == NULL) {
        EAT_LOG_WARN("Failed to read stream data because stream doesn't exist, connection ID: %lu, %s: %lu",
            EAT_GetConnSrcCid(connection), isQuicStream ? "streamId" : "streamHandleId",
            isQuicStream ? streamParam->quicStreamId : (uint64_t)streamParam->streamHandleId);
        return;
    }

    EAT_StreamOnCanCommitData(stream);
}

void EAT_ConnOnStreamClosed(EAT_Connection *connection, EAT_Stream *stream)
{
    EAT_LOG_DTL("Closes and destroys the stream, stream ID: %lu", stream->streamId);

    EAT_ConnRemoveFromStreamHandleIdMap(connection, stream->streamHandleId);
    EAT_ConnRemoveFromStreamIdMap(connection, stream->streamId);

    HlistDel(&connection->activeStreamList, &stream->node);

    EAT_StreamIdManagerOnStreamClosed(EAT_StreamIdManagerIsUnidirectional(stream->streamId)
                                          ? &connection->unidirectionalStreamIdManager
                                          : &connection->bidirectionalStreamIdManager,
        stream->streamId);

    EAT_ApiEventHandler *eventHandler = &connection->base.eat->eventHandler;
    if (eventHandler->onStreamEvent != NULL) {
        eventHandler->onStreamEvent(connection->base.eat, eventHandler->user, stream->streamHandleId,
            EAT_ERROR_CODE_STREAM_CLOSED, "Stream is closed");
    }
    if (eventHandler->onQuicStreamEvent != NULL) {
        eventHandler->onQuicStreamEvent(connection->base.eat, stream->userObject, stream->streamId,
            EAT_ERROR_CODE_STREAM_CLOSED, "Stream is closed");
    }

    EAT_StreamDestroy(stream);
}

void EAT_ConnSendDatagram(EAT_Connection *connection, DatagramItem *dataGramItem)
{
    if ((connection == NULL) || (dataGramItem == NULL)) {
        return;
    }

    if (EAT_ConnIsClosed(connection)) {
        EAT_LOG_WARN("conn:%lu just free data gram item since connection closed", EAT_GetConnSrcCid(connection));
        free((void *)dataGramItem);
        return;
    }
    HlistAddTail(&connection->datagramList, &dataGramItem->node);
    EAT_SenderDatagram(&connection->packetSender);
}

void EAT_ConnSetDefaultEncryptionLevel(EAT_Connection *connection, EAT_EncryptionLevel level)
{
    EAT_LOG_DTL("conn:%lu set encryption level to %d", EAT_GetConnSrcCid(connection), (int)level);
    EAT_SenderSetEncryptionLevel(&connection->packetSender, level);
}

bool EAT_ConnFillTransportParameters(EAT_Connection *connection, EAT_TransportParameters *param)
{
    param->flags = 0U;
    param->maxIdleTimeoutMs = connection->base.config.transportParametersLocal.maxIdleTimeoutMs;
    param->isSet.maxIdleTimeoutMs = 1U;
    param->initialMaxData = connection->base.config.transportParametersLocal.initialMaxData;
    param->isSet.initialMaxData = 1U;
    param->activeConnectionIdLimit = EAT_CONNECTION_ID_ACTIVE_COUNT;
    param->isSet.activeConnectionIdLimit = 1U;
    param->isSet.maxUdpPayloadSize = 1U;
    param->maxUdpPayloadSize = EAT_MaxUdpPayloadSize(connection, connection->base.config.mtu);
    connection->base.config.transportParametersLocal.maxUdpPayloadSize = param->maxUdpPayloadSize;

    param->isSet.initialMaxStreamDataBidiLocal = 1U;
    param->initialMaxStreamDataBidiLocal =
        connection->base.config.transportParametersLocal.initialMaxStreamDataBidiLocal;
    param->isSet.initialMaxStreamDataBidiRemote = 1U;
    param->initialMaxStreamDataBidiRemote =
        connection->base.config.transportParametersLocal.initialMaxStreamDataBidiRemote;
    param->isSet.initialMaxStreamDataUni = 1U;
    param->initialMaxStreamDataUni = connection->base.config.transportParametersLocal.initialMaxStreamDataUni;
    param->isSet.initialMaxStreamsBidi = 1U;
    param->initialMaxStreamsBidi = connection->base.config.transportParametersLocal.initialMaxStreamsBidi;
    param->isSet.initialMaxStreamsUni = 1U;
    param->initialMaxStreamsUni = connection->base.config.transportParametersLocal.initialMaxStreamsUni;

    param->isSet.ackDelayExponent = 1U;
    param->ackDelayExponent = connection->base.config.transportParametersLocal.ackDelayExponent;
    param->isSet.maxAckDelay = 1U;
    param->maxAckDelay = connection->base.config.transportParametersLocal.maxAckDelay;

    param->isSet.initialSourceConnectionId = 1U;
    param->initialSourceConnectionIdLength = connection->srcCid->length;
    if (param->initialSourceConnectionIdLength != 0U) {
        if (memcpy_s(param->initialSourceConnectionId, EAT_CID_MAX_LEN, connection->srcCid->data,
                param->initialSourceConnectionIdLength) != EOK) {
            return false;
        }
    }
    if (connection->base.role == EAT_SERVER) {
        param->isSet.originalDestinationConnectionId = 1U;
        param->originalDestinationConnectionIdLength = connection->originDestCid->length;
        if (param->originalDestinationConnectionIdLength != 0U) {
            if (memcpy_s(param->originalDestinationConnectionId, EAT_CID_MAX_LEN, connection->originDestCid->data,
                    param->originalDestinationConnectionIdLength) != EOK) {
                return false;
            }
        }
    }
    return true;
}

 static bool EAT_SetMaxPayloadSizeOnRecvTpParams(EAT_Connection *connection, EAT_TransportParameters *param)
{
    uint16_t udpPayloadSize = EAT_MaxUdpPayloadSize(connection, connection->base.config.mtu);
    if (param->isSet.maxUdpPayloadSize == 0U) {
        connection->mtuDiscovery.maxUdpPayloadSize = EAT_MIN(EAT_MAX_UDP_PAYLOAD_SIZE, udpPayloadSize);
        return true;
    }
    if ((param->maxUdpPayloadSize != 0LLU) &&
        (param->maxUdpPayloadSize >= EAT_MIN_UDP_PAYLOAD_SIZE) &&
        (param->maxUdpPayloadSize <= EAT_MAX_UDP_PAYLOAD_SIZE)) {
        connection->base.transportParametersRemote.maxUdpPayloadSize = param->maxUdpPayloadSize;
        connection->base.transportParametersRemote.isSet.maxUdpPayloadSize = 1U;
        uint16_t maxPayload = EAT_MIN((uint16_t)param->maxUdpPayloadSize, udpPayloadSize);
        if (connection->base.config.enableDiscoverMtu) {
            connection->mtuDiscovery.maxUdpPayloadSize = maxPayload;
            connection->mtuDiscovery.mtu = EAT_MIN_UDP_PAYLOAD_SIZE;
        } else {
            EAT_SenderSetMaxPacketLen(&connection->packetSender, maxPayload);
        }
        return true;
    }
    return false;
}

static bool EAT_ConnUpdateIdleTimeout(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if ((param->isSet.maxIdleTimeoutMs == 1U) && (param->maxIdleTimeoutMs != 0ULL)) {
        connection->base.transportParametersRemote.maxIdleTimeoutMs = param->maxIdleTimeoutMs;
        connection->base.transportParametersRemote.isSet.maxIdleTimeoutMs = 1U;
        uint64_t minTimeout = EAT_MIN(
            (uint64_t)connection->base.config.transportParametersLocal.maxIdleTimeoutMs, param->maxIdleTimeoutMs);
        uint64_t effectiveTimeout = (minTimeout > UINT32_MAX) ? UINT32_MAX : minTimeout;
        connection->base.config.keepAliveTimeoutMs = (uint32_t)effectiveTimeout;
        if (!connection->base.eat->enableOutOfBand) {
            connection->base.config.keepAliveIntervalMs = EAT_MIN(connection->base.config.keepAliveTimeoutMs /
                EAT_KEEP_ALIVE_FREQUENCY, EAT_DEFAULT_KEEP_ALIVE_INTERVAL_MS);
        }
        EAT_LOG_DTL("Transport parameters update keepAliveTimeoutMs to:%u, keepAliveIntervalMs to:%u.",
                    connection->base.config.keepAliveTimeoutMs, connection->base.config.keepAliveIntervalMs);
    }
    return true;
}

static bool EAT_ConnUpdateMaxData(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if ((param->isSet.initialMaxData == 1U) && (param->initialMaxData != 0LLU)) {
        connection->base.transportParametersRemote.initialMaxData = param->initialMaxData;
        connection->base.transportParametersRemote.isSet.initialMaxData = 1U;
        EAT_SenderUpdateSendWindow(&connection->packetSender, param->initialMaxData);
    }
    return true;
}

static bool EAT_ConnUpdateActiveConnectionIdLimit(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if ((param->isSet.activeConnectionIdLimit == 1U) && (param->activeConnectionIdLimit != 0LLU)) {
        connection->base.transportParametersRemote.activeConnectionIdLimit = param->activeConnectionIdLimit;
        connection->base.transportParametersRemote.isSet.activeConnectionIdLimit = 1U;
    } else {
        connection->base.transportParametersRemote.activeConnectionIdLimit = EAT_CONNECTION_ID_ACTIVE_COUNT;
    }
    return true;
}

static bool EAT_ConnSetMaxPayloadSize(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (EAT_SetMaxPayloadSizeOnRecvTpParams(connection, param) == false) {
        EAT_LOG_ERR("param->maxUdpPayloadSize < EAT_MIN_UDP_PAYLOAD_SIZE(1280)");
        return false;
    }
    return true;
}

static bool EAT_ConnUpdateStreamData(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (param->isSet.initialMaxStreamDataBidiLocal == 1U) {
        connection->base.transportParametersRemote.initialMaxStreamDataBidiLocal = param->initialMaxStreamDataBidiLocal;
        connection->base.transportParametersRemote.isSet.initialMaxStreamDataBidiLocal = 1U;
        EAT_LOG_DTL("Transport parameters update initialMaxStreamDataBidiLocal to:%lu.",
                    connection->base.transportParametersRemote.initialMaxStreamDataBidiLocal);
    }
    if (param->isSet.initialMaxStreamDataBidiRemote == 1U) {
        connection->base.transportParametersRemote.initialMaxStreamDataBidiRemote =
            param->initialMaxStreamDataBidiRemote;
        connection->base.transportParametersRemote.isSet.initialMaxStreamDataBidiRemote = 1U;
        EAT_LOG_DTL("Transport parameters update initialMaxStreamDataBidiRemote to:%lu.",
                    connection->base.transportParametersRemote.initialMaxStreamDataBidiRemote);
    }
    if (param->isSet.initialMaxStreamDataUni == 1U) {
        connection->base.transportParametersRemote.initialMaxStreamDataUni = param->initialMaxStreamDataUni;
        connection->base.transportParametersRemote.isSet.initialMaxStreamDataUni = 1U;
        EAT_LOG_DTL("Transport parameters update initialMaxStreamDataUni to:%lu.",
                    connection->base.transportParametersRemote.initialMaxStreamDataUni);
    }
    if (param->isSet.initialMaxStreamsBidi == 1U) {
        connection->base.transportParametersRemote.initialMaxStreamsBidi = param->initialMaxStreamsBidi;
        connection->base.transportParametersRemote.isSet.initialMaxStreamsBidi = 1U;
        connection->bidirectionalStreamIdManager.selfCreatedStreamMaxCount =
            (param->initialMaxStreamsBidi > EAT_MAX_INITIAL_STREAMS) ? EAT_MAX_INITIAL_STREAMS
                                                                     : param->initialMaxStreamsBidi;
        connection->bidirectionalStreamIdManager.maxIncomingStreamCount =
            connection->base.config.transportParametersLocal.initialMaxStreamsBidi;
        EAT_LOG_DTL(
            "Transport parameters BidiStreams update selfCreatedStreamMaxCount to:%lu, maxIncomingStreamCount to:%lu.",
            connection->bidirectionalStreamIdManager.selfCreatedStreamMaxCount,
            connection->bidirectionalStreamIdManager.maxIncomingStreamCount);
    }
    if (param->isSet.initialMaxStreamsUni == 1U) {
        connection->base.transportParametersRemote.initialMaxStreamsUni = param->initialMaxStreamsUni;
        connection->base.transportParametersRemote.isSet.initialMaxStreamsUni = 1U;
        connection->unidirectionalStreamIdManager.selfCreatedStreamMaxCount =
            (param->initialMaxStreamsUni > EAT_MAX_INITIAL_STREAMS) ? EAT_MAX_INITIAL_STREAMS
                                                                    : param->initialMaxStreamsUni;
        connection->unidirectionalStreamIdManager.maxIncomingStreamCount =
            connection->base.config.transportParametersLocal.initialMaxStreamsUni;
        EAT_LOG_DTL(
            "Transport parameters UniStreams update selfCreatedStreamMaxCount to:%lu, maxIncomingStreamCount to:%lu.",
            connection->unidirectionalStreamIdManager.selfCreatedStreamMaxCount,
            connection->unidirectionalStreamIdManager.maxIncomingStreamCount);
    }
    return true;
}

static bool EAT_ConnValidateSourceCid(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (param->isSet.initialSourceConnectionId == 0U) {
        EAT_LOG_ERR("Peer didn't provide the initial source CID in TP");
        return false;
    }
    if (connection->protocol == EAT_PROTOCOL_URMA) {
        if ((connection->dstCid->length != param->initialSourceConnectionIdLength) ||
            (memcmp(connection->dstCid->data, param->initialSourceConnectionId,
                    param->initialSourceConnectionIdLength) != 0)) {
            EAT_LOG_ERR("Initial source CID from TP doesn't match");
            return false;
        }
    } else if (connection->protocol == EAT_PROTOCOL_QUIC) {
        if (param->initialSourceConnectionIdLength > EAT_CID_MAX_LEN) {
            EAT_LOG_ERR("conn:%lu invalid initialSourceConnectionIdLength %u exceeds max %u",
                EAT_GetConnSrcCid(connection), param->initialSourceConnectionIdLength, EAT_CID_MAX_LEN);
            return false;
        }
        connection->dstCid->length = param->initialSourceConnectionIdLength;
        (void)memcpy_s(connection->dstCid->data, EAT_CID_MAX_LEN, param->initialSourceConnectionId,
            param->initialSourceConnectionIdLength);
    }
    return true;
}

static bool EAT_ConnValidateOriginalDestCid(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (connection->base.role == EAT_CLIENT) {
        if (param->isSet.originalDestinationConnectionId == 0U) {
            EAT_LOG_ERR("Server didn't provide the original destination CID in TP");
            return false;
        }
        if ((connection->originDestCid->length != param->originalDestinationConnectionIdLength) ||
            (memcmp(connection->originDestCid->data, param->originalDestinationConnectionId,
                param->originalDestinationConnectionIdLength) != 0)) {
            EAT_LOG_ERR("Original destination CID from TP doesn't match");
            return false;
        }
    }

    return true;
}

static bool EAT_ConnUpdateAckDelayData(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (param->isSet.ackDelayExponent == 1U) {
        if (param->ackDelayExponent > EAT_MAX_ACK_DELAY_EXPONENT) {
            EAT_LOG_ERR("Transport Parameters AckDelayExponent is invalid");
            return false;
        }
        connection->base.transportParametersRemote.ackDelayExponent = param->ackDelayExponent;
        connection->base.transportParametersRemote.isSet.ackDelayExponent = 1U;
    }
    if (param->isSet.maxAckDelay == 1U) {
        if (param->maxAckDelay >= EAT_MAX_VALUE_MAX_ACK_DELAY_MS) {
            EAT_LOG_ERR("Transport Parameters maxAckDelay is invalid");
            return false;
        }
        connection->base.transportParametersRemote.maxAckDelay = param->maxAckDelay;
        connection->base.transportParametersRemote.isSet.maxAckDelay = 1U;
        connection->packetSender.sentManager.rtt.maxAckDelay = param->maxAckDelay;
    }
    return true;
}

static bool CheckTpLimitAndMark(uint64_t resumed, uint64_t server, bool isResumedSet,
                                bool isServerSet, const char *fieldName)
{
    if (isResumedSet && isServerSet && resumed > server) {
        EAT_LOG_WARN("0-RTT %s limit exceeded: resumed=%" PRIu64 ", server=%" PRIu64,
            fieldName, resumed, server);
        return true;
    }
    return false;
}

/**
 * @brief Validate early transport parameters limits (RFC 9000 Section 7.4.1)
 *
 * Called when 0-RTT key is installed but 0-RTT data is not yet rejected.
 * Compare resumed TP (from resume_tp_str) with server's real TP.
 * If resumed limits exceed server's new limits, mark as exceeded.
 * RFC 9000: "A client MUST stop sending 0-RTT data if the server's new TP limits are smaller."
 *
 * @param connection Connection to check
 * @param remoteTp Server's real transport parameters (just received)
 * @return true if validation passes, false if 0-RTT limits exceeded (caller handles closure)
 */
static bool EAT_ConnValidateEarlyTransportParamsLimits(EAT_Connection* connection, EAT_TransportParameters* remoteTp)
{
    EAT_TransportParameters resumedTp = {0};
    // Only validate when 0-RTT key was installed (resume_tp_str exists) and not yet rejected
    if (connection->base.config.resume_tp_str == NULL || connection->earlyDataRejected) {
        return true;
    }
    if (!EAT_TransportParametersParseFromString(&resumedTp, connection->base.config.resume_tp_str)) {
        EAT_LOG_DTL("Failed to re-parse resume_tp_str for compatibility check");
        return true;
    }

    if (CheckTpLimitAndMark(resumedTp.initialMaxData, remoteTp->initialMaxData,
        resumedTp.isSet.initialMaxData, remoteTp->isSet.initialMaxData, "flow control")) {
        connection->earlyDataFlowControlExceeded = true;
    }
    if (CheckTpLimitAndMark(resumedTp.initialMaxStreamDataBidiLocal, remoteTp->initialMaxStreamDataBidiLocal,
        resumedTp.isSet.initialMaxStreamDataBidiLocal, remoteTp->isSet.initialMaxStreamDataBidiLocal,
        "bidi local stream data")) {
        connection->earlyDataStreamLimitExceeded = true;
    }
    if (CheckTpLimitAndMark(resumedTp.initialMaxStreamDataBidiRemote, remoteTp->initialMaxStreamDataBidiRemote,
        resumedTp.isSet.initialMaxStreamDataBidiRemote, remoteTp->isSet.initialMaxStreamDataBidiRemote,
        "bidi remote stream data")) {
        connection->earlyDataStreamLimitExceeded = true;
    }
    if (CheckTpLimitAndMark(resumedTp.initialMaxStreamDataUni, remoteTp->initialMaxStreamDataUni,
        resumedTp.isSet.initialMaxStreamDataUni, remoteTp->isSet.initialMaxStreamDataUni, "uni stream data")) {
        connection->earlyDataStreamLimitExceeded = true;
    }
    if (CheckTpLimitAndMark(resumedTp.initialMaxStreamsBidi, remoteTp->initialMaxStreamsBidi,
        resumedTp.isSet.initialMaxStreamsBidi, remoteTp->isSet.initialMaxStreamsBidi, "bidi streams")) {
        connection->earlyDataStreamsLimitExceeded = true;
    }
    if (CheckTpLimitAndMark(resumedTp.initialMaxStreamsUni, remoteTp->initialMaxStreamsUni,
        resumedTp.isSet.initialMaxStreamsUni, remoteTp->isSet.initialMaxStreamsUni, "uni streams")) {
        connection->earlyDataStreamsLimitExceeded = true;
    }

    if (connection->earlyDataFlowControlExceeded || connection->earlyDataStreamLimitExceeded ||
        connection->earlyDataStreamsLimitExceeded) {
        return false;
    }

    return true;
}

bool EAT_ConnOnReceiveTransportParameters(EAT_Connection *connection, EAT_TransportParameters *param)
{
    if (connection == NULL || param == NULL) {
        return false;
    }

    if (connection->protocol == EAT_PROTOCOL_QUIC && connection->earlyDataAttempted) {
        if (!EAT_ConnValidateEarlyTransportParamsLimits(connection, param)) {
            return false;
        }
    }

    // Update TP from server
    return EAT_ConnUpdateIdleTimeout(connection, param) &&
           EAT_ConnUpdateMaxData(connection, param) &&
           EAT_ConnUpdateActiveConnectionIdLimit(connection, param) &&
           EAT_ConnSetMaxPayloadSize(connection, param) &&
           EAT_ConnUpdateStreamData(connection, param) &&
           EAT_ConnValidateOriginalDestCid(connection, param) &&
           EAT_ConnValidateSourceCid(connection, param) &&
           EAT_ConnUpdateAckDelayData(connection, param);
}

void EAT_ConnRestoreOnHandshakeComplete(EAT_Connection *connection)
{
    connection->state.isConnected = 1U;
    connection->state.timeOfLastSentAck =
        EAT_MAX(connection->state.timeOfLastReceivedPacket, connection->state.timeOfLastSentPacket);
    EAT_ConnSetAckAlarm(connection);
}

bool EAT_ConnOnSelectAlpn(EAT_Connection *connection, const EAT_IoVec alpns[], uint32_t alpnCount, uint32_t *whichOne)
{
    if (connection->base.eat->eventHandler.onSelectAlpn == NULL) {
        // if user doesn't set onSelectAlpn, select the first alpn by default.
        *whichOne = 0;
        return true;
    }

    EAT_ErrorCode err = connection->base.eat->eventHandler.onSelectAlpn(
        connection->base.eat, connection->base.eat->eventHandler.user, alpns, alpnCount, whichOne);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        if (err == EAT_ERROR_CODE_CONFLICT_TPGN) {
            EAT_ConnTearDown(
                connection, true, false, EAT_TRANSPORT_ERROR_CONFLICT_TPGN_ERROR, "tpgn is conflicted in server");
        } else {
            EAT_ConnTearDown(
                connection, true, false, EAT_TRANSPORT_ERROR_APPLICATION_ERROR, "alpn select failed in server");
        }
        return false;
    }
    if (*whichOne >= alpnCount) {
        EAT_ConnTearDown(
            connection, true, false, EAT_TRANSPORT_ERROR_APPLICATION_ERROR, "alpn select failed in server");
        return false;
    }
    return true;
}

void EAT_ConnOnHandshakeComplete(EAT_Connection *connection)
{
    connection->state.isConnected = 1U;
    if (connection->base.config.enableUpdateStats) {
        connection->base.eat->stats.connectionCompleteTime = EAT_CurrentTimeUs64();
        (void)memcpy_s(connection->base.eat->stats.srcCid, EAT_CID_MAX_LEN, connection->srcCid->data, EAT_CID_MAX_LEN);
        (void)memcpy_s(connection->base.eat->stats.dstCid, EAT_CID_MAX_LEN, connection->dstCid->data, EAT_CID_MAX_LEN);
    }
    EAT_LOG_DTL("conn:%lu handshake completed", EAT_GetConnSrcCid(connection));

    EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_HANDSHAKE_TIMEOUT);
    EAT_ConnSetKeepAliveAlarm(connection);

    connection->state.timeOfLastSentAck =
        EAT_MAX(connection->state.timeOfLastReceivedPacket, connection->state.timeOfLastSentPacket);
    EAT_ConnSetAckAlarm(connection);

    if (EAT_ConnIsServer(connection)) {
        // Server should send HANDSHAKE_DONE to signal confirmation of the handshake to the client.
        EAT_SenderSendHandShakeDone(&connection->packetSender);
        EAT_PacketSentManagerOnPacketSpaceDiscarded(&connection->packetSender.sentManager, EAT_PKT_NUM_SPC_INITIAL);
        EAT_PacketSentManagerOnPacketSpaceDiscarded(&connection->packetSender.sentManager, EAT_PKT_NUM_SPC_HANDSHAKE);
    } else {
        EAT_PacketSentManagerOnPacketSpaceDiscarded(&connection->packetSender.sentManager, EAT_PKT_NUM_SPC_INITIAL);

        if (connection->earlyDataAttempted) {
            bool isAccepted = (bool)SSL_early_data_accepted(connection->crypto.ssl);
            if (isAccepted && !connection->earlyDataRejected) {
                connection->earlyDataAccepted = true;
                if (connection->base.eat->eventHandler.onEarlyDataResult != NULL) {
                    connection->base.eat->eventHandler.onEarlyDataResult(
                        connection->base.eat, connection->base.eat->eventHandler.user, EAT_EARLY_DATA_RESULT_SUCCESS);
                }
            } else {
                connection->earlyDataAccepted = false;
                if (connection->base.eat->eventHandler.onEarlyDataResult != NULL) {
                    connection->base.eat->eventHandler.onEarlyDataResult(connection->base.eat,
                        connection->base.eat->eventHandler.user, EAT_EARLY_DATA_RESULT_SERVER_REJECT);
                }
            }
        }
    }
    // Only upward probe is supported now
    if (connection->base.config.enableDiscoverMtu) {
        if (connection->mtuDiscovery.maxUdpPayloadSize > EAT_DISCOVER_MTU_PRECISION + connection->mtuDiscovery.mtu) {
            EAT_DiscoverMtu(connection);
        }
    }
}

void EAT_ConnSendCryptoStreamData(EAT_Connection *connection)
{
    EAT_SenderSendCryptoStreamData(&connection->packetSender);
}

// IMPORTANT: According to RFC 9000, after receiving Retry:
// - Initial packets continue to use the ORIGINAL DCID for key derivation
// - Only Short header packets use the new DCID (server's SCID)
void EAT_ConnOnRetryReceived(EAT_Connection *connection, const uint8_t *newDcid, uint8_t newDcidLen)
{
    if (newDcid == NULL || newDcidLen < EAT_CID_MIN_LEN || newDcidLen > EAT_CID_MAX_LEN) {
        EAT_LOG_ERR("conn:%lu invalid new DCID len=%u", EAT_GetConnSrcCid(connection), newDcidLen);
        return;
    }
    // Reset Initial packet number space - clear all sent Initial packets
    EAT_PacketSentManager *sentManager = &connection->packetSender.sentManager;
    sentManager->unAckedPackets[EAT_PKT_NUM_SPC_INITIAL].start = 0;
    sentManager->unAckedPackets[EAT_PKT_NUM_SPC_INITIAL].end = 0;
    sentManager->unAckedPackets[EAT_PKT_NUM_SPC_INITIAL].presentCount = 0;
    sentManager->largestAckedPackets[EAT_PKT_NUM_SPC_INITIAL] = UINT64_MAX;
    sentManager->largestSentPackets[EAT_PKT_NUM_SPC_INITIAL] = 0;

    // Delete existing Initial crypto context
    Secret *initReadSecret = connection->crypto.readSecrets[EAT_ENCRYPTION_LEVEL_INITIAL];
    Secret *initWriteSecret = connection->crypto.writeSecrets[EAT_ENCRYPTION_LEVEL_INITIAL];
    if (initReadSecret != NULL) {
        if (initReadSecret->ctx != NULL) {
            EVP_AEAD_CTX_free(initReadSecret->ctx);
        }
        free(initReadSecret);
        connection->crypto.readSecrets[EAT_ENCRYPTION_LEVEL_INITIAL] = NULL;
    }
    if (initWriteSecret != NULL) {
        if (initWriteSecret->ctx != NULL) {
            EVP_AEAD_CTX_free(initWriteSecret->ctx);
        }
        free(initWriteSecret);
        connection->crypto.writeSecrets[EAT_ENCRYPTION_LEVEL_INITIAL] = NULL;
    }

    // Reset Initial crypto send buffer so ClientHello can be resent
    EAT_StreamSendBuffer *initSendBuffer = &connection->crypto.sendBuffer[EAT_ENCRYPTION_LEVEL_INITIAL];
    initSendBuffer->streamBytesConsumed = 0;

    // Regenerate Initial keys - this will use originDestCid (= dstCid = original DCID)
    if (EAT_CryptoGenInitialLevelSecret(&connection->crypto) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("conn:%lu failed to regenerate Initial keys after Retry", EAT_GetConnSrcCid(connection));
        EAT_ConnTearDown(
            connection, true, false, EAT_TRANSPORT_ERROR_INTERNAL_ERROR, "Failed to regenerate Initial keys");
        return;
    }
    // Reset handshake state
    connection->state.isConnectStart = 0;
    connection->state.isConnected = 0;

    // Retry invalidates 0-RTT: DCID change makes 0-RTT keys unusable,
    connection->earlyDataRejected = true;
    connection->earlyDataSentBytes = 0;
    EAT_ConnMarkAllStreamDataForRetransmit(connection);

    // Trigger re-sending Initial packet with token
    EAT_SenderSetSendFlag(&connection->packetSender, EAT_SEND_FLAG_CRYPTO);
}

void EAT_ConnMarkAllStreamDataForRetransmit(EAT_Connection* connection)
{
    if (connection == NULL) {
        return;
    }

    // When 0-RTT is rejected, mark all pending stream data for retransmission
    // The data will be resent via 1-RTT after handshake completes
    uint64_t totalRetransmitBytes = 0;
    EAT_Stream* stream = NULL;
    HLIST_FOR_EACH(stream, EAT_Stream, node, &connection->activeStreamList)
    {
        // Skip streams that have already been reset - no need to retransmit
        if (stream->streamSendFlags & EAT_STREAM_SEND_FLAG_RESET) {
            continue;
        }
        EAT_StreamSendBuffer* sendBuffer = &stream->sendBuffer;
        // Mark range [0, streamBytesConsumed) for retransmission
        // These bytes were sent at 0-RTT level and need to be resent at 1-RTT level
        if (sendBuffer->streamBytesConsumed > 0) {
            (void)EAT_RangeAdd(&sendBuffer->offsetsPendingRetransmit, 0, sendBuffer->streamBytesConsumed);
            totalRetransmitBytes += sendBuffer->streamBytesConsumed;
            EAT_LOG_DTL("stream %lu marked data [0, %lu) for retransmission after 0-RTT rejection",
                stream->streamId, sendBuffer->streamBytesConsumed);
            // Mark stream as having data to send
            stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_DATA;
            EAT_SenderSetSendFlag(&connection->packetSender, EAT_SEND_FLAG_STREAM);
        }
    }

    // Log total bytes to be retransmitted via 1-RTT
    if (totalRetransmitBytes > 0) {
        EAT_LOG_INFO("resend %" PRIu64 " bytes via 1-RTT after 0-RTT rejection", totalRetransmitBytes);
    }
}

bool EAT_ConnOnCryptoFrameLost(EAT_Connection *connection, const EAT_CryptoFrame *frame)
{
    return EAT_CryptoOnCryptoFrameLost(&connection->crypto, frame);
}

static void EAT_ConnCreateTimeWaitPacket(EAT_Connection *connection, const EAT_SerializedPacket *packet)
{
    if (packet->hasConnectionCloseFrame && packet->encryptedBuffer != NULL && packet->encryptedLen > 0 &&
        connection->base.role == EAT_SERVER) {
        if ((connection->timeWaitPkt = (uint8_t *)malloc(packet->encryptedLen)) != NULL) {
            (void)memcpy_s(
                connection->timeWaitPkt, packet->encryptedLen, packet->encryptedBuffer->buffer, packet->encryptedLen);
            connection->timeWaitPktLen = packet->encryptedLen;
        } else {
            connection->timeWaitPktLen = 0;
        }
    }
}

void EAT_ConnOnPacketSerialized(EAT_Connection *connection, const EAT_SerializedPacket *packet)
{
    EAT_ConnCreateTimeWaitPacket(connection, packet);
}

void EAT_ConnOnPacketSent(EAT_Connection *connection, const EAT_SerializedPacket *packet)
{
    if (packet->hasConnectionCloseFrame) {
        connection->state.isCloseFrameSent = 1U;
    }
    connection->state.timeOfLastSentPacket = packet->sentTime;
    if (connection->state.timeOfFirstSentPacketAfterRecv < connection->state.timeOfLastReceivedPacket) {
        connection->state.timeOfFirstSentPacketAfterRecv = connection->state.timeOfLastSentPacket;
    }

    // Track all 0-RTT sent bytes (STREAM, PING, ACK, etc.)
    // Exclude retransmitted packets to avoid duplicate counting
    if (packet->encryptLevel == EAT_ENCRYPTION_LEVEL_0_RTT && connection->earlyDataAttempted &&
        !packet->isRetransPacket) {
        connection->earlyDataSentBytes += packet->encryptedLen;
    }
}

void EAT_ConnOnPacketSentError(EAT_Connection *connection, const EAT_SerializedPacket *packet, EAT_ErrorCode error)
{
    if (packet->hasConnectionCloseFrame) {
        connection->state.isCloseFrameSent = 1U;
        connection->state.lastErrorCode = error;
    }
}

EAT_ErrorCode EAT_ConnOnReceivePackets(EAT_Connection *connection, EAT_Packet *packets[], uint32_t cnt)
{
    // inner module, no need to check the parameters, caller ensures that they are correct.
    if (connection->state.isClosedByPeer == 1U) {
        EAT_LOG_WARN("conn:%lu error state:%u", EAT_GetConnSrcCid(connection), connection->state.flags);
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    EAT_Packet *receivedPackets = NULL;
    EAT_Packet **receivedPacketsTail = &receivedPackets;
    for (uint32_t i = 0; i < cnt; ++i) {
        *receivedPacketsTail = packets[i];
        receivedPacketsTail = &packets[i]->next;
    }
    *receivedPacketsTail = NULL;
    EAT_ReceiverOnReceivePackets(&connection->packetReceiver, receivedPackets, receivedPacketsTail);
    connection->state.timeOfLastReceivedPacket = connection->roundStartTime;
    return EAT_ERROR_CODE_SUCCESS;
}

bool EAT_ConnOnPacketHeader(EAT_Connection *connection, const uint8_t *srcCid, uint8_t srcCidLen)
{
    if (connection->base.role != EAT_SERVER) {
        return true;
    }
    if (connection->originCid == NULL) {
        connection->dstCid->length = srcCidLen;
        if (connection->dstCid->length != 0) {
            int ret = memcpy_s(connection->dstCid->data, EAT_CID_MAX_LEN, srcCid, srcCidLen);
            if (ret != EOK) {
                EAT_LOG_ERR("error in memcpy_s, %d", ret);
                return false;
            }
        }

        // connection->srcCid set in EAT_ConnStartServerConnection, no need to copy
        connection->originCid = connection->dstCid;
        if (EAT_CryptoGenInitialLevelSecret(&connection->crypto) != EAT_ERROR_CODE_SUCCESS) {
            return false;
        }
    }

    // other checks here, return 0 when check failed
    return true;
}

void EAT_ConnOnAbnormalFrame(EAT_Connection *connection, EAT_FrameType frameType, const char *errorDetail)
{
    EAT_LOG_ERR(
        "conn:%lu receive abnormal frame %d detail error:%s", EAT_GetConnSrcCid(connection), frameType, errorDetail);
    connection->abnormalFrame = frameType;
    connection->state.lastErrorCode = EAT_ERROR_INVALID_FRAME;
    EAT_ConnTearDown(connection, true, false, EAT_TRANSPORT_ERROR_FRAME_ENCODING_ERROR, errorDetail);
}

static void EAT_ConnOnCryptoFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_CryptoFrame *cFrame = EAT_CryptoFrameCast(frame);
    EAT_CryptoOnCryptoFrame(&connection->crypto, cFrame, level);
}

static void EAT_ConnOnConnectionCloseFrame(
    EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_ConnectionCloseFrame *ccFrame = EAT_ConnectionCloseFrameCast(frame);
    // ccFrame->reasonPhrase maybe not end with '\0', so use a new memory
    char *reasonPhrase = NULL;
    if (ccFrame->reasonPhrase && ccFrame->reasonPhraseLength > 0) {
        reasonPhrase = malloc(ccFrame->reasonPhraseLength + 1);
        if (reasonPhrase) {
            if (memcpy_s(reasonPhrase, ccFrame->reasonPhraseLength + 1, ccFrame->reasonPhrase,
                    ccFrame->reasonPhraseLength) != EOK) {
                EAT_LOG_ERR("memcpy_s failed");
                free(reasonPhrase);
                reasonPhrase = NULL;
            } else {
                reasonPhrase[ccFrame->reasonPhraseLength] = '\0';
            }
        }
    }
    EAT_LOG_DTL("conn:%lu receive connection close with error %lu:%s", EAT_GetConnSrcCid(connection),
        ccFrame->errorCode, reasonPhrase ? reasonPhrase : "unknow");
    connection->state.lastErrorCode = EAT_ERROR_CODE_CLOSE_FROM_PEER;
    EAT_ConnTearDown(connection, false, false, ccFrame->errorCode, reasonPhrase);

    if (ccFrame->errorCode == EAT_TRANSPORT_ERROR_CONFLICT_TPGN_ERROR) {
        EAT_MaybeNotifyError(connection->base.eat, EAT_ERROR_CODE_CONFLICT_TPGN, "tpgn is conflicted in server");
    }
    if (reasonPhrase) {
        free(reasonPhrase);
        reasonPhrase = NULL;
    }
}

static void EAT_ConnOnDatagramFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_DatagramFrame *dgFrame = EAT_DatagramFrameCast(frame);
    if (connection->base.eat->eventHandler.onReceiveDatagram == NULL) {
        return;
    }
    connection->base.eat->eventHandler.onReceiveDatagram(
        connection->base.eat, connection->base.eat->eventHandler.user, dgFrame->payload, dgFrame->payloadLen);
}

static bool EAT_ConnOnAckFrameStart(EAT_Connection *conn, const EAT_AckFrame *ackFrame)
{
    EAT_ReceivedHeaderInfo *headerInfo = &conn->packetReceiver.lastHeader;
    EAT_EncryptionLevel level = EAT_PktTypeToEncryptionLevel(headerInfo->packetType);
    uint64_t largestReceivedPacketWithAck = EAT_ReceiverGetLargestReceivedPacketWithAck(&conn->packetReceiver, level);
    if (largestReceivedPacketWithAck != UINT64_MAX && headerInfo->packetNumber != UINT64_MAX &&
        headerInfo->packetNumber <= largestReceivedPacketWithAck) {
        EAT_LOG_DTL("received an old ack frame: ignoring");
        if (conn->base.config.updateRangeWithPeerKnowsLargestAck) {
            return false;
        }
    }

    uint64_t largestSentPacket = EAT_SenderGetLargestSentPacket(&conn->packetSender, level);
    if (largestSentPacket == UINT64_MAX || ackFrame->largestAcked > largestSentPacket) {
        EAT_LOG_WARN("try to ack the unsent packet %lu", ackFrame->largestAcked);
        EAT_ConnTearDown(conn, true, false, EAT_TRANSPORT_ERROR_FRAME_ENCODING_ERROR, "largestAcked is too high");
        return false;
    }

    EAT_PacketSentManagerOnAckFrameStart(&conn->packetSender.sentManager, level, ackFrame->largestAcked,
        ackFrame->ackDelay, conn->packetReceiver.lastReceivedPacketTime);
    return true;
}

static void EAT_ConnOnAckFrameRange(EAT_Connection *conn, const EAT_AckFrame *ackFrame)
{
    EAT_ReceivedHeaderInfo *headerInfo = &conn->packetReceiver.lastHeader;
    EAT_EncryptionLevel level = EAT_PktTypeToEncryptionLevel(headerInfo->packetType);
    uint64_t start = ackFrame->largestAcked - ackFrame->firstAckRange;
    uint64_t largest = ackFrame->largestAcked;

    if (ackFrame->ackRangeCount > EAT_MAX_NUMBER_ACK_RANGES) {
        return;
    }
    uint64_t ranges[ackFrame->ackRangeCount + 1][EAT_ACK_RANGE_COUNT];
    ranges[0][0] = start;
    ranges[0][1] = largest + 1;

    /*
     * example:
     * ACK ranges: {1,2,3,4} {8,9,10}
     * largestAcked=10, firstRange=2, gap = 2, rangeLength=3
     */
    for (uint64_t i = 0; i < ackFrame->ackRangeCount; i++) {
        largest = start - 1;                           // gap largest
        largest -= (ackFrame->ranges[i].gap + 1);      // next acked largest
        start = largest - ackFrame->ranges[i].length;  // next acked start

        ranges[i + 1][0] = start;
        ranges[i + 1][1] = largest + 1;
    }

    for (int32_t i = (int32_t)ackFrame->ackRangeCount; i >= 0; i--) {
        if (ranges[i][1] > ranges[i][0]) {
            EAT_PacketSentManagerOnAckRange(&conn->packetSender.sentManager, level, ranges[i][0], ranges[i][1],
                conn->packetReceiver.lastReceivedPacketTime);
        }
    }
}

static void EAT_ConnOnAckFrameEnd(EAT_Connection *conn, const EAT_AckFrame *ackFrame)
{
    EAT_ReceivedHeaderInfo *headerInfo = &conn->packetReceiver.lastHeader;
    EAT_EncryptionLevel level = EAT_PktTypeToEncryptionLevel(headerInfo->packetType);
    EAT_LOG_DTL("EAT_ConnOnAckFrameEnd: encryption %d ", (int)level);

    const EAT_AckECN *ecn = ackFrame->frame.frameType == EAT_FRAME_ACK_WITH_ECN ? &ackFrame->ackECN : NULL;
    EAT_PacketSentManagerOnAckFrameEnd(
        &conn->packetSender.sentManager, level, ecn, conn->packetReceiver.lastReceivedPacketTime, ackFrame->ackDelay);

    EAT_ReceiverSetLargestReceivedPacketWithAck(&conn->packetReceiver, level, headerInfo->packetNumber);
}

static void EAT_ConnOnAckFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_AckFrame *ackFrame = EAT_AckFrameCast(frame);
    EAT_LOG_DTL("process ack frame start, level %d, ack frame %s", (int)level, EAT_FrameDebugString(frame));
    if (!EAT_ConnOnAckFrameStart(connection, ackFrame)) {
        return;
    }

    EAT_LOG_DTL("process ack frame range, level=%d, largestAcked=%lu, firstAckRange=%lu", (int)level,
        ackFrame->largestAcked, ackFrame->firstAckRange);
    EAT_ConnOnAckFrameRange(connection, ackFrame);

    EAT_LOG_DTL("process ack frame end, level=%d, largestAcked=%lu, firstAckRange=%lu", (int)level,
        ackFrame->largestAcked, ackFrame->firstAckRange);
    EAT_ConnOnAckFrameEnd(connection, ackFrame);

    if (EAT_ConnIsPacingAlarmSet(connection)) {
        EAT_ConnCancelAlarm(connection, EAT_CONN_ALARM_PACING);
    }
}

static void EAT_ConnOnPingFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    connection->totalPingReceived++;
    EAT_LOG_DTL("receive ping frame");
}

static void EAT_ConnOnMaxDataFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_MaxDataFrame *mdFrame = EAT_MaxDataFrameCast(frame);
    EAT_SenderUpdateSendWindow(&connection->packetSender, mdFrame->maxDataSize);
    EAT_LOG_DTL("receive max data frame");
}

static void EAT_ConnOnDataBlockedFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_DataBlockedFrame *dbFrame = EAT_DataBlockedFrameCast(frame);
    EAT_LOG_DTL("receive data blocked frame, maxDataSize:%lu", dbFrame->maxDataSize);
    if (dbFrame->maxDataSize < connection->packetReceiver.recvWindow) {
        EAT_SenderSendMaxData(&connection->packetSender);
    }
}

static void EAT_ConnOnNewTokenFrame(EAT_Connection* connection, const EAT_Frame* frame, EAT_EncryptionLevel level)
{
    (void)level;
    EAT_NewTokenFrame* newTokenFrame = EAT_NewTokenFrameCast(frame);
    EAT_LOG_DTL("conn:%lu receive new token frame, length:%lu", EAT_GetConnSrcCid(connection), newTokenFrame->length);

    // Only client should receive NEW_TOKEN frame from server
    if (EAT_ConnIsServer(connection)) {
        EAT_LOG_ERR("conn:%lu server received new token frame.", EAT_GetConnSrcCid(connection));
        return;
    }

    // Free previous token if exists
    if (connection->token != NULL) {
        if (connection->tokenLen > 0) {
            (void)memset_s(connection->token, (size_t)connection->tokenLen, 0, (size_t)connection->tokenLen);
        }
        free(connection->token);
        connection->token = NULL;
        connection->tokenLen = 0;
    }

    // Save token for use in subsequent connection attempts
    connection->token = (uint8_t*)malloc((size_t)newTokenFrame->length);
    if (connection->token == NULL) {
        EAT_LOG_ERR("conn:%lu malloc failed for token, len:%lu", EAT_GetConnSrcCid(connection), newTokenFrame->length);
        return;
    }

    (void)memcpy_s(
        connection->token, (size_t)newTokenFrame->length, newTokenFrame->token, (size_t)newTokenFrame->length);
    connection->tokenLen = (uint32_t)newTokenFrame->length;

    EAT_LOG_DTL("conn:%lu saved token, len:%u", EAT_GetConnSrcCid(connection), connection->tokenLen);

    // Notify application about new token (for persistence)
    EAT* eat = connection->base.eat;
    if (eat->eventHandler.onNewToken != NULL) {
        eat->eventHandler.onNewToken(eat, eat->eventHandler.user, connection->token, connection->tokenLen);
    }
}

static void EAT_ConnOnHandshakeDoneFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_LOG_DTL("conn:%lu receive handshake done frame", EAT_GetConnSrcCid(connection));
    if (EAT_ConnIsServer(connection)) {
        EAT_LOG_ERR("conn:%lu server received handshake done frame.", EAT_GetConnSrcCid(connection));
        EAT_ConnTearDown(
            connection, true, false, EAT_TRANSPORT_ERROR_PROTOCOL_VIOLATION, "Server received handshake done frame.");
        return;
    }

    EAT_PacketSentManagerOnPacketSpaceDiscarded(&connection->packetSender.sentManager, EAT_PKT_NUM_SPC_INITIAL);
    EAT_PacketSentManagerOnPacketSpaceDiscarded(&connection->packetSender.sentManager, EAT_PKT_NUM_SPC_HANDSHAKE);
}

void EAT_ConnOnCanCreateNewOutgoingStream(EAT_Connection *connection, bool bidirectional)
{
    EAT_LOG_DTL("connection:%lu, can create new outgoing stream.", EAT_GetConnSrcCid(connection));
}

void EAT_ConnSendMaxStreams(EAT_Connection *connection, bool bidirectional, uint64_t maxStreams)
{
    EAT_SenderSetSendFlag(&connection->packetSender, bidirectional ?
        EAT_SEND_FLAG_MAX_STREAMS : EAT_SEND_FLAG_MAX_STREAMS_UNID);
}

static EAT_Stream *EAT_ConnCreateIncomingStream(EAT_Connection *connection, uint64_t streamId)
{
    EAT *eat = connection->base.eat;
    if (!eat->eventHandler.onStreamCreated && !eat->eventHandler.onQuicStreamCreated) {
        EAT_LOG_WARN("connection:%lu, onStreamCreated is NULL, reject to create incoming streamId:%lu",
            EAT_GetConnSrcCid(connection), streamId);
        return NULL;
    }

    if (!EAT_StreamIdManagerIsIncomingStream(streamId, connection->base.role == EAT_SERVER)) {
        EAT_LOG_DTL("connection:%lu, streamId %lu is not a incoming stream", EAT_GetConnSrcCid(connection), streamId);
        return NULL;
    }

    EAT_StreamConfig streamConfig = {};
    streamConfig.streamType =
        EAT_StreamIdManagerIsUnidirectional(streamId) ? EAT_STREAM_TYPE_UNIDIRECTIONAL : EAT_STREAM_TYPE_BIDIRECTIONAL;
    EAT_StreamIdManager *streamIdManager = (streamConfig.streamType == EAT_STREAM_TYPE_UNIDIRECTIONAL)
                                               ? &connection->unidirectionalStreamIdManager
                                               : &connection->bidirectionalStreamIdManager;
    if (!EAT_StreamIdManagerOnIncomingStream(streamIdManager, streamId)) {
        EAT_LOG_WARN("connection:%lu, StreamIdManager check failed for incoming streamId %lu",
            EAT_GetConnSrcCid(connection), streamId);
        return NULL;
    }

    uint32_t streamHandleId = atomic_fetch_add(&connection->nextStreamHandleId, 1);
    EAT_Stream *stream = EAT_StreamCreate(connection, streamHandleId, &streamConfig);
    if (!stream) {
        EAT_LOG_WARN("connection:%lu, failed to create stream for incoming streamId:%lu, streamHandleId:%u",
            EAT_GetConnSrcCid(connection), streamId, streamHandleId);
        return NULL;
    }
    EAT_StreamAssignStreamId(stream, streamId);
    EAT_SetQuicStreamDirectionOpt(stream, EAT_ConnIsClient(connection));
    if (!EAT_ConnInsertToStreamIdMap(connection, stream->streamId, stream)) {
        EAT_LOG_WARN("Failed to insert stream to streamIdMap, connection:%lu, streamId:%lu, streamHandleId:%u",
            EAT_GetConnSrcCid(connection), streamId, streamHandleId);
        EAT_StreamDestroy(stream);
        return NULL;
    }

    if (!EAT_ConnInsertToStreamHandleIdMap(connection, streamHandleId, stream)) {
        EAT_LOG_WARN("Failed to insert stream to streamHandleIdMap, connection:%lu, streamId:%lu, streamHandleId:%u",
            EAT_GetConnSrcCid(connection), streamId, streamHandleId);
        (void)EAT_ConnRemoveFromStreamIdMap(connection, streamId);
        EAT_StreamDestroy(stream);
        return NULL;
    }

    HlistAddTail(&connection->activeStreamList, &stream->node);

    if (eat->eventHandler.onStreamCreated != NULL) {
        eat->eventHandler.onStreamCreated(eat, eat->eventHandler.user, streamHandleId);
    }
    if (eat->eventHandler.onQuicStreamCreated != NULL) {
        eat->eventHandler.onQuicStreamCreated(eat, eat->eventHandler.user, streamId);
    }

    return stream;
}

static EAT_Stream *EAT_ConnGetOrCreateStream(EAT_Connection *connection, uint64_t streamId)
{
    EAT_Stream *stream = EAT_ConnFindStreamInStreamIdMap(connection, streamId);
    if (stream) {
        return stream;
    }

    return EAT_ConnCreateIncomingStream(connection, streamId);
}

static void EAT_ConnOnStreamFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(frame);
    EAT_Stream *stream = EAT_ConnGetOrCreateStream(connection, streamFrame->streamId);
    if (stream) {
        EAT_StreamOnStreamFrame(stream, streamFrame);
    }
}

static void EAT_ConnOnResetStreamFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_ResetStreamFrame *restStreamFrame = EAT_ResetStreamFrameCast(frame);
    EAT_Stream *stream = EAT_ConnGetOrCreateStream(connection, restStreamFrame->streamId);
    if (stream) {
        EAT_StreamOnResetStreamFrame(stream, restStreamFrame);
    }
}

static void EAT_ConnOnStopSendingFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_StopSendingFrame *stopSendingFrame = EAT_StopSendingFrameCast(frame);
    EAT_Stream *stream = EAT_ConnGetOrCreateStream(connection, stopSendingFrame->streamId);
    if (stream) {
        EAT_StreamOnStopSendingFrame(stream, stopSendingFrame);
    }
}

static void EAT_ConnOnMaxStreamDataFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_MaxStreamDataFrame *maxStreamDataFrame = EAT_MaxStreamDataFrameCast(frame);
    EAT_Stream *stream = EAT_ConnGetOrCreateStream(connection, maxStreamDataFrame->streamId);
    if (stream) {
        EAT_StreamOnMaxStreamDataFrame(stream, maxStreamDataFrame->maxData);
    }
}

static void EAT_ConnOnStreamDataBlockedFrame(
    EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_StreamDataBlockedFrame *streamDataBlockedFrame = EAT_StreamDataBlockedFrameCast(frame);
    EAT_Stream *stream = EAT_ConnGetOrCreateStream(connection, streamDataBlockedFrame->streamId);
    if (stream) {
        EAT_StreamOnDataBlockedFrame(stream, streamDataBlockedFrame->maxData);
    }
}

static void EAT_ConnOnMaxStreamsFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_MaxStreamsFrame *maxStreamsFrame = EAT_MaxStreamsFrameCast(frame);
    if (maxStreamsFrame->frame.frameType == EAT_FRAME_MAX_STREAMS) {
        EAT_StreamIdManagerUpdateMaxOutgoingStreams(
            &connection->bidirectionalStreamIdManager, maxStreamsFrame->maxStreamCount);
    } else {
        EAT_StreamIdManagerUpdateMaxOutgoingStreams(
            &connection->unidirectionalStreamIdManager, maxStreamsFrame->maxStreamCount);
    }
}

static void EAT_ConnOnStreamsBlockedFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    EAT_StreamsBlockedFrame *streamsBlockedFrame = EAT_StreamsBlockedFrameCast(frame);
    if (streamsBlockedFrame->frame.frameType == EAT_FRAME_STREAMS_BLOCKED) {
        EAT_StreamIdManagerOnStreamsBlockedFrame(
            &connection->bidirectionalStreamIdManager, streamsBlockedFrame->maxStreamCount);
    } else {
        EAT_StreamIdManagerOnStreamsBlockedFrame(
            &connection->unidirectionalStreamIdManager, streamsBlockedFrame->maxStreamCount);
    }
}

typedef struct EAT_FrameAction {
    EAT_FrameType frameType;
    void (*action)(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level);
} EAT_FrameAction;

static const EAT_FrameAction EAT_SUPPORTED_FRAME_ACTIONS[] = {
    {EAT_FRAME_PING, EAT_ConnOnPingFrame},
    {EAT_FRAME_ACK, EAT_ConnOnAckFrame},
    {EAT_FRAME_ACK_WITH_ECN, EAT_ConnOnAckFrame},
    {EAT_FRAME_CRYPTO, EAT_ConnOnCryptoFrame},
    {EAT_FRAME_RESET_STREAM, EAT_ConnOnResetStreamFrame},
    {EAT_FRAME_STOP_SENDING, EAT_ConnOnStopSendingFrame},
    {EAT_FRAME_STREAM, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_FIN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_LEN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_LEN_FIN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_OFF, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_OFF_FIN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_OFF_LEN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_STREAM_OFF_LEN_FIN, EAT_ConnOnStreamFrame},
    {EAT_FRAME_NEW_TOKEN, EAT_ConnOnNewTokenFrame},
    {EAT_FRAME_MAX_STREAM_DATA, EAT_ConnOnMaxStreamDataFrame},
    {EAT_FRAME_STREAM_DATA_BLOCKED, EAT_ConnOnStreamDataBlockedFrame},
    {EAT_FRAME_MAX_STREAMS, EAT_ConnOnMaxStreamsFrame},
    {EAT_FRAME_MAX_STREAMS_UNID, EAT_ConnOnMaxStreamsFrame},
    {EAT_FRAME_STREAMS_BLOCKED, EAT_ConnOnStreamsBlockedFrame},
    {EAT_FRAME_STREAMS_BLOCKED_UNID, EAT_ConnOnStreamsBlockedFrame},
    {EAT_FRAME_MAX_DATA, EAT_ConnOnMaxDataFrame},
    {EAT_FRAME_DATA_BLOCKED, EAT_ConnOnDataBlockedFrame},
    {EAT_FRAME_CONNECTION_CLOSE, EAT_ConnOnConnectionCloseFrame},
    {EAT_FRAME_CONNECTION_CLOSE_BY_APP, EAT_ConnOnConnectionCloseFrame},
    {EAT_FRAME_HANDSHAKE_DONE, EAT_ConnOnHandshakeDoneFrame},
    {EAT_FRAME_DATAGRAM, EAT_ConnOnDatagramFrame},
    {EAT_FRAME_DATAGRAM_WITH_LEN, EAT_ConnOnDatagramFrame},
};

static const EAT_FrameAction *g_frameActionLookupTable[EAT_FRAME_MAX_NUMBER];

/* frame common functions */
void EAT_ConnInitializeFrameHandler(void)
{
    if (g_frameActionLookupTable[0] != NULL) {
        return;
    }

    uint64_t size = sizeof(EAT_SUPPORTED_FRAME_ACTIONS) / sizeof(EAT_FrameAction);
    for (uint64_t i = 0; i < size; i++) {
        EAT_FrameType t = EAT_SUPPORTED_FRAME_ACTIONS[i].frameType;
        if (t >= EAT_FRAME_MAX_NUMBER) {
            continue;
        }
        g_frameActionLookupTable[t] = &EAT_SUPPORTED_FRAME_ACTIONS[i];
    }
}

bool EAT_ConnIsDecryptionKeyAvailable(EAT_Connection *connection, EAT_EncryptionLevel level)
{
    return connection->crypto.readSecrets[level] != NULL;
}

bool EAT_ConnIsEncryptionKeyAvailable(EAT_Connection *connection, EAT_EncryptionLevel level)
{
    return connection->crypto.writeSecrets[level] != NULL;
}

void EAT_ConnOnFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level)
{
    if (frame->frameType >= EAT_FRAME_MAX_NUMBER) {
        EAT_LOG_ERR("can not process unknown frame %d", (int)frame->frameType);
        return;
    }

    if (EAT_ConnIsClosed(connection) && !EAT_IsAckFrame(frame->frameType) &&
        (frame->frameType != EAT_FRAME_CONNECTION_CLOSE) && (frame->frameType != EAT_FRAME_CONNECTION_CLOSE_BY_APP)) {
        return;  // Ignore frame if we are closed.
    }

    const EAT_FrameAction *fa = g_frameActionLookupTable[frame->frameType];
    if (fa == NULL || fa->action == NULL) {
        EAT_LOG_ERR("there is no frame handler for frame %d", (int)frame->frameType);
        return;
    }

    if (frame->frameType != EAT_FRAME_PADDING) {
        EAT_LOG_DTL("on frame with type %d received", (int)frame->frameType);
    }

    fa->action(connection, frame, level);
}

bool EAT_ConnIsNeedToSendRetransFrames(EAT_Connection *connection)
{
    return connection->pktCountWithNoRetransFrames >= connection->maxPktCountWithNoRetransFrames;
}

void EAT_ConnResetPktNumWithNoRetransFrames(EAT_Connection *connection)
{
    connection->pktCountWithNoRetransFrames = 0;
}
