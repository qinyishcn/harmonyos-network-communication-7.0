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
#include "connection.h"
#include "log.h"
#include "clock.h"
#include "proto_provider.h"
#include "generic_proto.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_PROTO

// guarantee at least 100 ms to process
#define EAT_LOOP_TIME_GUARANTEE 100000LLU

typedef struct EAT_InternalState {
    uint8_t isConnected : 1;
    uint8_t isClosedByLocal : 1;
    uint8_t isClosedByPeer : 1;
} EAT_InternalState;

static void EAT_UpdateSession(EAT *eat)
{
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);

    // Memory consumption of deleted not used api.
    if (conn->crypto.session.update) {
        // Notify the application about the new session
        bool sessionNotified = false;
        if (eat->eventHandler.onNewSession != NULL) {
            sessionNotified = eat->eventHandler.onNewSession(eat, conn->crypto.session.data, conn->crypto.session.len);
        } else if (eat->eventHandler.onNewSessionWithUserObj != NULL) {
            sessionNotified = eat->eventHandler.onNewSessionWithUserObj(
                eat, eat->eventHandler.user, conn->crypto.session.data, conn->crypto.session.len);
        }

        // If session was successfully handled by the application, clean up the memory
        if (sessionNotified) {
            // Clear sensitive data before freeing memory
            (void)memset_s(conn->crypto.session.data, conn->crypto.session.len, 0x0, conn->crypto.session.len);
            free(conn->crypto.session.data);
            conn->crypto.session.data = NULL;
            conn->crypto.session.len = 0;
        }
    }

    // Reset the update flag regardless of notification status
    conn->crypto.session.update = false;
}

static inline uint64_t EAT_GetNextProcessTime(const EAT *eat)
{
    return (eat->role != EAT_LISTENER) ? EAT_ConnNextProcessTime(EAT_ConnectionCast(eat->conn))
                                       : EAT_ListenerBindingNextProcessTime(eat->binding);
}

static EAT_INLINE uint64_t EAT_GetNextProcessDeltaUs(EAT *eat, uint64_t now)
{
    if (!EAT_LockFreeQueueEmpty(eat->taskQueue) || !EAT_LockFreeQueueEmpty(eat->recvQueue)) {
        return 0;
    }

    if (eat->conn == NULL && eat->role != EAT_LISTENER) {
        return EAT_LOOP_TIME_GUARANTEE;
    }

    uint64_t nextProcTime = EAT_GetNextProcessTime(eat);
    if (nextProcTime == UINT64_MAX) {
        return EAT_LOOP_TIME_GUARANTEE;
    }
    return nextProcTime > now ? nextProcTime - now : 0;
}

static inline void EAT_GetConnState(EAT_Connection *conn, EAT_InternalState *state)
{
    if (conn == NULL) {
        return;
    }
    state->isConnected = conn->state.isConnected;
    state->isClosedByLocal = conn->state.isClosedByLocal;
    state->isClosedByPeer = conn->state.isClosedByPeer;
}

static inline void EAT_ListenerRun(EAT *eat)
{
    if (eat->role == EAT_LISTENER && eat->binding != NULL) {
        EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(eat->binding, EAT_ListenerBinding, binding);
        EAT_TimerProcess(&listenerBinding->timeWaitTimer, eat->binding->roundStartTime);
        // check close
        if (listenerBinding->stopAccept && (EAT_BindingGetActiveServerNum(eat->binding) == 0)) {
            eat->state.notifyClosed = 1U;
        }
    }
}

static inline void EAT_UpdateStateNotifyClosed(EAT *eat)
{
    if (eat == NULL || eat->conn == NULL) {
        return;
    }

    // Close by app is processing and Connection Close Frame is sent
    // isCloseFrameSent or isClosedByPeer maybe set after Finalize and before DoFinalize
    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if ((eat->state.isClosed == 0U) && (connection->state.isClosedByApp == 1U) &&
        ((connection->state.isCloseFrameSent == 1U) || (connection->state.isClosedByPeer == 1U))) {
        eat->state.notifyClosed = 1U;
    }
}

static inline void EAT_SetRoundStartTime(EAT *eat, uint64_t now)
{
    if (eat->conn != NULL) {
        EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
        conn->roundStartTime = now;
    }
    if (eat->binding != NULL) {
        eat->binding->roundStartTime = now;
    }
}

static void EAT_ProcessStateChanged(EAT *eat, const EAT_InternalState *beforeState, const EAT_InternalState *afterState)
{
    // change state to connected
    if (beforeState->isConnected == 0U && afterState->isConnected == 1U) {
        // handshake success, notify app
        eat->eventHandler.onConnected(eat, eat->eventHandler.user);
        EAT_UpdateStats(EAT_ConnectionCast(eat->conn));
        if (eat->conn->config.enableUpdateStats && eat->conn->config.processStatsPeriodMs != 0) {
            EAT_ConnSetAlarm(EAT_ConnectionCast(eat->conn), EAT_CONN_ALARM_REPORT_STATS,
                EAT_CurrentTimeUs64() + EAT_MSTOUS(eat->conn->config.processStatsPeriodMs));
        }
    }

    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    // change state to closed
    if ((beforeState->isClosedByLocal == 0U && afterState->isClosedByLocal == 1U) ||
        (beforeState->isClosedByPeer == 0U && afterState->isClosedByPeer == 1U)) {
        // close triggered inner error or peer close, notify app an error
        if (eat->state.isFinalized == 0U) {
            EAT_MaybeNotifyError(eat, conn->state.lastErrorCode, conn->closeDetail);
        }
    }

    EAT_UpdateStateNotifyClosed(eat);
}

static bool EAT_NotifyClose(EAT *eat, EAT_Role callByRole)
{
    eat->state.isClosed = 1;
    if (eat->role == EAT_CLIENT || callByRole == EAT_LISTENER) {
        EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
        if (conn != NULL) {
            eat->dstCid = EAT_GetConnDstCid(conn);
            eat->srcCid = EAT_GetConnSrcCid(conn);
            eat->sendPacketNumber =
                EAT_ConnectionCast(eat->conn)->packetSender.nextPacketNumber[EAT_PKT_NUM_SPC_APP_DATA];
            eat->ackedPacketNumber =
                EAT_ConnectionCast(eat->conn)->packetSender.sentManager.largestAckedPackets[EAT_PKT_NUM_SPC_APP_DATA];
        }
        EAT_ConnDestroy(conn);
        eat->eventHandler.onClosed(eat, eat->eventHandler.user);
    } else if (eat->role == EAT_SERVER && callByRole == EAT_SERVER) {
        EAT_ApiTaskItem *item = (EAT_ApiTaskItem *)malloc(sizeof(EAT_ApiTaskItem));
        if (item == NULL) {
            EAT_LOG_FATAL("Create task error");
            EAT_MaybeNotifyError(eat, EAT_ERROR_CODE_OUT_OF_MEM, "task create failed");
            return true;
        }
        item->type = EAT_API_TASK_DELETE_SERVER;
        item->data.server.eat = eat;
        EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
        if (conn && conn->timeWaitPkt != NULL && conn->timeWaitPktLen > 0) {
            item->data.server.terminatePacket = conn->timeWaitPkt;
            item->data.server.terminatePacketLen = conn->timeWaitPktLen;
            conn->timeWaitPkt = NULL;
            conn->timeWaitPktLen = 0;
        } else {
            item->data.server.terminatePacket = NULL;
            item->data.server.terminatePacketLen = 0;
        }
        if (!EAT_PostTask(eat->listener, item)) {
            if (conn) {
                conn->timeWaitPkt = item->data.server.terminatePacket;
                conn->timeWaitPktLen = item->data.server.terminatePacketLen;
            }
            free(item);
            return false;
        }
    } else {
        EAT_LOG_FATAL("Unknow eat role %d to notify close call by %d ", (int)eat->role, (int)callByRole);
    }
    return true;
}

void EAT_ClearTasks(EAT *eat)
{
    while (true) {
        EAT_ApiTaskItem *item;
        uint32_t cnt = EAT_LockFreeQueueDequeue(eat->taskQueue, (void **)&item, 1);
        if (cnt == 0) {
            break;
        }

        switch (item->type) {
            case EAT_API_TASK_SEND_STREAM_DATA:
                free(item->data.streamDataContext.data);
                break;
            case EAT_API_TASK_SEND_DATAGRAM:
                free(item->data.datagramContext.dataGramItem);
                break;
            case EAT_API_TASK_DELETE_SERVER: {
                EAT *serverEat = (EAT *)item->data.server.eat;
                EAT_NotifyClose(serverEat, eat->role);
                break;
            }
            default:
                break;
        }
        free(item);
    }
    EAT_LockFreeQueueDestroy(eat->taskQueue);
}

static void EAT_InitConnTask(EAT *eat, EAT_ApiTaskItem *item)
{
    EAT_Connection *conn = EAT_ConnCreate(eat->role, eat, &item->data.initContext.config);
    if (conn == NULL) {
        EAT_MaybeNotifyError(eat, EAT_ERROR_CODE_OUT_OF_MEM, "close by local");
        return;
    }

    if (!eat->isSocketCreated) {
        EAT_InitIoConfig ioConfig = {0};
        EAT_FillInitIoConfig(&ioConfig,
            &conn->base.config.headerVersion, &conn->base.config.savedState, &conn->base.config.ubConfig);
        EAT_ErrorCode ret = EAT_InitIo(eat, &eat->ioOps, &ioConfig);
        if (ret != EAT_ERROR_CODE_SUCCESS) {
            EAT_MaybeNotifyError(eat, EAT_ERROR_CODE_FAILED, "fail to create socket");
            EAT_ConnDestroy(conn);
            free(conn);
            return;
        }
    }

    if (!EAT_ConnStartConnection(conn, EAT_QUIC_VERSION_LATEST)) {
        EAT_MaybeNotifyError(eat, EAT_ERROR_CODE_FAILED, "fail to start connecting");
        EAT_ConnDestroy(conn);
        free(conn);
        return;
    }

    if (conn->state.isClosedByLocal == 1 || conn->state.isClosedByPeer == 1) {
        EAT_MaybeNotifyError(
            eat, EAT_ERROR_CODE_FAILED, conn->state.isClosedByLocal == 1 ? "close by local" : "close by peer");
    }
    memory_barrier();
    eat->conn = &conn->base;
}

static void EAT_CloseConnTask(EAT *eat)
{
    if (eat->conn == NULL) {
        eat->state.notifyClosed = 1U;
        return;
    }
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    if ((conn->state.isConnectStart == 0U) || (conn->state.isClosedByLocal == 1U) ||
        (conn->state.isClosedByPeer == 1U)) {
        eat->state.notifyClosed = 1U;
    } else {
        EAT_ConnCloseConnection(conn, EAT_ERROR_CODE_SUCCESS, "application closed");
    }
}

static void EAT_DelServerTask(EAT *eat, EAT_ApiTaskItem *item)
{
    if (eat->role == EAT_LISTENER) {
        EAT *serverEat = (EAT *)item->data.server.eat;
        (void)EAT_BindingSetServerTimewait(eat->binding, serverEat->binding->originCid,
            serverEat->binding->originCidLen, item->data.server.terminatePacket, item->data.server.terminatePacketLen);
        serverEat->state.notifyClosed = 1U;
        EAT_NotifyClose(serverEat, eat->role);
    }
}

void EAT_ProcessTasks(EAT *eat)
{
    EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
    EAT_ApiTaskItem *tasks[EAT_TASK_QUEUE_SIZE];
    uint32_t cnt = EAT_LockFreeQueueDequeue(eat->taskQueue, (void **)tasks, EAT_TASK_QUEUE_SIZE);
    for (uint32_t i = 0; i < cnt; ++i) {
        switch (tasks[i]->type) {
            case EAT_API_TASK_INIT_CONN:
                EAT_InitConnTask(eat, tasks[i]);
                EAT_FreePrivateKeyAndCert(eat);
                conn = EAT_ConnectionCast(eat->conn);
                break;
            case EAT_API_TASK_CLOSE_CONN:
                EAT_CloseConnTask(eat);
                break;
            case EAT_API_TASK_CREATE_STREAM:
                EAT_ConnCreateStream(conn, tasks[i]->data.createStreamContext.streamParam.streamHandleId,
                    &tasks[i]->data.createStreamContext.streamConfig);
                break;
            case EAT_API_TASK_CREATE_QUIC_STREAM:
                EAT_ConnCreateQuicStream(conn, &tasks[i]->data.createStreamContext.streamParam,
                    &tasks[i]->data.createStreamContext.streamConfig);
                break;
            case EAT_API_TASK_SEND_STREAM_DATA:
                EAT_ConnSendStream(conn, &tasks[i]->data.streamDataContext.streamParam,
                    tasks[i]->data.streamDataContext.data, tasks[i]->data.streamDataContext.length,
                    tasks[i]->data.streamDataContext.fin);
                break;
            case EAT_API_TASK_RESET_STREAM:
                EAT_ConnResetStream(conn, &tasks[i]->data.streamContext.streamParam,
                    tasks[i]->data.streamContext.appError);
                break;
            case EAT_API_TASK_SHUTDOWN_STREAM:
                EAT_ConnShutdownStream(conn, tasks[i]->data.shutdownContext.streamParam.quicStreamId,
                    tasks[i]->data.shutdownContext.shutdown, tasks[i]->data.shutdownContext.appError);
                break;
            case EAT_API_TASK_STREAM_CAN_READ:
                EAT_ConnStreamCanRead(conn, &tasks[i]->data.streamContext.streamParam);
                break;
            case EAT_API_TASK_SEND_DATAGRAM:
                EAT_ConnSendDatagram(conn, tasks[i]->data.datagramContext.dataGramItem);
                break;
            case EAT_API_TASK_STOP_LISTENER:
                if (eat->role == EAT_LISTENER) {
                    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(eat->binding, EAT_ListenerBinding, binding);
                    EAT_ListenerBindingStopAccept(listenerBinding);
                }
                break;
            case EAT_API_TASK_DELETE_SERVER:
                EAT_DelServerTask(eat, tasks[i]);
                break;
            case EAT_API_TASK_NETWORK_UNREACH:
                if (eat->role == EAT_LISTENER) {
                    EAT_LOG_WARN("The listener does not notify the error: network unreachable");
                } else {
                    EAT_MaybeNotifyError(eat, EAT_ERROR_CODE_NETWORK_UNREACHABLE, "network unreachable");
                }
                break;
            default:
                break;
        }
        free(tasks[i]);
    }
}

EAT_ErrorCode EAT_GenericPeriodicallyRun(EAT *eat, uint64_t currentTimeUs, uint64_t *timerUs)
{
    EAT_InternalState beforeState = {0};
    EAT_GetConnState(EAT_ConnectionCast(eat->conn), &beforeState);
    EAT_ProcessTasks(eat);

    EAT_SetRoundStartTime(eat, currentTimeUs);
    EAT_ProcessReceive(eat);
    EAT_ListenerRun(eat);

    EAT_Connection *connection = EAT_ConnectionCast(eat->conn);
    if (connection == NULL) {
        goto EXIT;
    }

    EAT_ConnProcessReceivedPackets(connection);
    EAT_ConnProcessExpiredTimer(connection);
    EAT_ConnFlushPackets(connection);

    EAT_InternalState afterState = {0};
    EAT_GetConnState(connection, &afterState);
    EAT_ProcessStateChanged(eat, &beforeState, &afterState);

    EAT_UpdateSession(eat);

EXIT:
    if (timerUs != NULL) {
        *timerUs = 0;
        if (!eat->enableBusyPoll) {
            *timerUs = EAT_GetNextProcessDeltaUs(eat, currentTimeUs);
        }
    }

    if (eat->state.notifyClosed == 1U && (atomic_load(&eat->refcnt) == 0)) {
        eat->state.notifyClosed = 0U;
        if (!EAT_NotifyClose(eat, eat->role)) {
            eat->state.notifyClosed = 1U;
            return EAT_ERROR_CODE_SUCCESS;
        }
        return EAT_ERROR_CODE_INVALID_STATE;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ProtoOps g_genericProtoOps = {
    .run = EAT_GenericPeriodicallyRun,
};

static void __attribute__((constructor)) EAT_GenericProtoConstructor(void)
{
    EAT_ConnInitializeFrameHandler();
    EAT_FrameInitialize();

    EAT_RegisterProtoOps(EAT_PROTO_GENERIC, &g_genericProtoOps);
}
