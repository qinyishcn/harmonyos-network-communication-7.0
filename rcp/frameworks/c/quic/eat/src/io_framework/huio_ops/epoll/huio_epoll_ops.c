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

#include <stdio.h>

#include "eat.h"
#include "huio_api_log.h"
#include "huio_api_epoll.h"

#define EAT_DEFAULT_MTU 1350
#define EAT_DEFAULT_ENABLE_DISCOVERY_MTU 1500

static EAT_ErrorCode HUIO_DataPathInitialize(EAT_DataPathConfig *config)
{
    if (config == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    uniform_config conf;
    conf.core_mask = config->coreMask;
    conf.mtu = config->mtu;
    conf.own_thread = config->ownThread;
    conf.worker_count = config->workerCount;

    if (config->logFunc == NULL) {
        uniform_io_log_set_switch(false);
    } else {
        uniform_io_log_set_api_level(config->level);
        uniform_io_log_set_output_func(config->logFunc);
    }

    if (conf.mtu == 0) {
        if (config->enableDiscoverMtu == false) {
            conf.mtu = EAT_DEFAULT_MTU;
        } else {
            conf.mtu = EAT_DEFAULT_ENABLE_DISCOVERY_MTU;
        }
        
    } 
    int ret = datapath_init_epoll(&conf);
    if (ret != 0) {
        return EAT_ERROR_CODE_FAILED;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode HUIO_DataPathUnInitialize()
{
    datapath_uninit_epoll();
    return EAT_ERROR_CODE_SUCCESS;
}

static void HUIO_FreeReceivedPacket(void *io, EAT_Packet *packet)
{
    free_recv_pkt_epoll((uniform_recv_data *)packet);
}

static void HUIO_RecvHandler(void *client_context, uniform_recv_data *recv_data_chain)
{
    if (client_context == NULL || recv_data_chain == NULL) {
        return;
    }
    EAT_SocketConfig *config = (EAT_SocketConfig *)client_context;
    EAT_Packet *packets[MAX_RECV_BATCH_SIZE];
    uint32_t count = 0;
    uint32_t rcvd = 0;
    while (recv_data_chain != NULL) {
        packets[count++] = (EAT_Packet *)recv_data_chain;
        recv_data_chain = recv_data_chain->next;
    }
    if (config->callbacks.recvHandler != NULL) {
        rcvd = config->callbacks.recvHandler((EAT *)(config->eat), packets, count);
    }
    if (rcvd < (uint32_t)count) {
        for (uint32_t j = rcvd; j < (uint32_t)count; ++j) {
            HUIO_FreeReceivedPacket(config->eat, packets[j]);
        }
    }
}

static void HUIO_UnreachableHandler(void *client_context, uniform_addr *remote_addr)
{
    if (client_context == NULL || remote_addr == NULL) {
        return;
    }
    EAT_SocketConfig *config = (EAT_SocketConfig *)client_context;
    config->callbacks.unreachableHandler((EAT *)(config->eat), (EAT_Addr *)remote_addr);
}

const static udp_callbacks huio_callbacks = {
    .recv_callback = HUIO_RecvHandler,
    .recv_err_callback = HUIO_UnreachableHandler,
    .send_err_callback = HUIO_UnreachableHandler
};

static EAT_ErrorCode HUIO_CreateSocket(EAT_SocketConfig *config, void **newSocket)
{
    if (config == NULL || newSocket == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    uniform_udp_config cfg = {.local_addr = (uniform_addr *)config->localAddress,
        .remote_addr = (uniform_addr *)config->remoteAddress,
        .callbacks = huio_callbacks,
        .callback_context = config,
        .context_size = sizeof(EAT_SocketConfig),
        .worker_idx = config->workerIdx};

    void *socket = create_udp_socket_epoll(&cfg);
    if (socket == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }
    *newSocket = socket;
    if (config->localAddress == NULL) {
        config->localAddress = (EAT_Addr *)cfg.local_addr;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode HUIO_DeleteSocket(void *socket)
{
    int res = destroy_udp_socket_epoll((void *)socket);
    return res == 0 ? EAT_ERROR_CODE_SUCCESS : EAT_ERROR_CODE_FAILED;
}

static EAT_ErrorCode HUIO_DeriveServerSocketFromListenSocket(void *listenSocket, EAT_Route route, void **newSocket)
{
    if (listenSocket == NULL || newSocket == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    *newSocket = derive_udp_socket_epoll(listenSocket);
    if (*newSocket == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_Buffer *HUIO_AllocBuffer(void *io, uint16_t size)
{
    uniform_buffer *buffer = alloc_send_buffer_epoll(io, size);
    return (EAT_Buffer *)buffer;
}

static void HUIO_FreeBuffer(void *io, EAT_Buffer *buffer)
{
    if (buffer == NULL) {
        return;
    }
    free_send_buffer_epoll(io, (uniform_buffer *)buffer);
}

static EAT_ErrorCode HUIO_IoSend(void *io, EAT_Addr remoteAddr, EAT_Buffer *buffer, EAT_Ecn ecn)
{
    int ret = socket_send_epoll(io, (uniform_buffer *)buffer, (uniform_addr *)(&remoteAddr), (uint8_t)ecn);
    if (ret != 0) {
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode HUIO_IoFlush(void *io)
{
    int ret = flush_send_epoll(io);
    if (ret != 0) {
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static uint16_t HUIO_GetLocalPort(void *socket)
{
    return get_local_port_epoll(socket);
}

static uint16_t HUIO_GetMtu(void)
{
    return get_mtu_epoll();
}

static EAT_ErrorCode HUIO_AddExecutionContext(
    void *worker, void *context, bool (*execution_entry)(void *context, uint64_t timeout, uint64_t *next_timeout))
{
    if (add_execution_context(worker, context, execution_entry) != 0) {
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode HUIO_DelExecutionContext(void *worker, void *context)
{
    if (delete_execution_context(worker, context) != 0) {
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode HUIO_InitAndGetProcCtx(void **ctx, uint32_t procIndex)
{
    if (ctx == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    *ctx = get_proc_context_of_current_core_epoll(procIndex);
    if (*ctx != NULL) {
        return EAT_ERROR_CODE_SUCCESS;
    }
    return EAT_ERROR_CODE_FAILED;
}

static void HUIO_RunProcLoopSchedule(void *ctx)
{
    proc_context_run_loop_epoll(ctx);
}

static void HUIO_ProcCtxUnInit(void *ctx)
{
    put_proc_context_epoll(ctx);
}

void huio_epoll_constructor(void)
{
    static EAT_IoOps huio_ops = {
        .dataPathInitialize = HUIO_DataPathInitialize,
        .dataPathUnInitialize = HUIO_DataPathUnInitialize,
        .createSocket = HUIO_CreateSocket,
        .deleteSocket = HUIO_DeleteSocket,
        .deriveServerSocketFromListenSocket = HUIO_DeriveServerSocketFromListenSocket,
        .allocBuffer = HUIO_AllocBuffer,
        .freeBuffer = HUIO_FreeBuffer,
        .freeReceivedPacket = HUIO_FreeReceivedPacket,
        .ioSend = HUIO_IoSend,
        .ioFlush = HUIO_IoFlush,
        .getMtu = HUIO_GetMtu,
        .getLocalPort = HUIO_GetLocalPort,
        .getWorker = get_worker_epoll,
        .addExecutionContext = HUIO_AddExecutionContext,
        .deleteExecutionContext = HUIO_DelExecutionContext,
        .wakeupExecutionContext = wakeup_execution_context,
        .initAndGetProc = HUIO_InitAndGetProcCtx,
        .runProcLoopSchedule = HUIO_RunProcLoopSchedule,
        .unInitProc = HUIO_ProcCtxUnInit,
    };
    EAT_RegisterIoOps(EAT_IO_TYPE_SOCKET, &huio_ops);
}