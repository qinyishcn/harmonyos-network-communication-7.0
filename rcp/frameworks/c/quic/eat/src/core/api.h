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

#ifndef EAT_API_H_
#define EAT_API_H_

#ifdef __cplusplus
#include <atomic>
using std::atomic_uint;
#else
#include <stdatomic.h>
#endif

#include <stdint.h>

#include "eat.h"
#include "platform_mutex.h"
#include "hlist.h"
#include "network_quality_report.h"
#include "lock_free_queue.h"
#include "flex_cache.h"
#include "proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_RECV_QUEUE_SIZE 512
#define EAT_TASK_QUEUE_SIZE 128
#define EAT_LISTENER_QUEUE_SIZE 1024
#define EAT_RECV_QUEUE_SIZE_MAX 4096
#define EAT_STREAM_BUFFERED_DATA_THRESHOLD_MAX_BYTES (10ULL * 1024 * 1024)
#define EAT_STREAM_BUFFERED_DATA_THRESHOLD_MIN_BYTES (64ULL * 1024)

extern uint32_t g_eachListenerPktQueueSize;
extern uint32_t g_eachConnectionPktQueueSize;

typedef struct EAT_BaseConnection EAT_BaseConnection;
typedef struct EAT_Binding EAT_Binding;

void EAT_BindingReceive(EAT *eat, EAT_Packet *packets[], uint32_t cnt);

typedef struct EAT_State {
    union {
        uint32_t flags;
        struct {
            uint32_t isInitialized : 1;  // Initialize was called by app
            uint32_t isFinalized : 1;    // Finalize was called by app.
            uint32_t isClosed : 1;       // eat was closed
            uint32_t notifyClosed : 1;
        };
    };
} EAT_State;

// io handler
typedef struct EAT_IoHandler {
    EAT_Buffer *(*allocBuffer)(void *io, uint16_t size);
    void (*freeBuffer)(void *io, EAT_Buffer *buffer);
    void (*freeReceivedPacket)(void *io, EAT_Packet *packet);
    EAT_ErrorCode (*ioSend)(void *io, EAT_Addr remoteAddress, EAT_Buffer *buffer, EAT_Ecn ecn);
    EAT_ErrorCode (*ioFlush)(void *io);
    uint16_t (*getMtu)(void);
    void *io;
    EAT_Route route;
} EAT_IoHandler;

struct EAT {
    EAT_BaseConnection *conn;
    EAT_Binding *binding;

    EAT_Proto proto;

    // API context
    EAT_State state;
    EAT_Role role;
    EAT_Route route;
    EAT_HeadVersion headerVersion;
    EAT *listener;
    EAT_ApiEventHandler eventHandler;
    EAT_IoOps ioOps;
    EAT_IoHandler ioHandler;
    EAT_EventWakeHandler eventWakeHandler;
    uint64_t dstCid;
    uint64_t srcCid;
    uint64_t sendPacketNumber;
    uint64_t ackedPacketNumber;
    char *privateKeyString;
    char *certString;
    EAT_LockFreeQueue *taskQueue;
    EAT_LockFreeQueue *recvQueue;
    PlatMutex statsMutex;
    EAT_NetWorkStats stats;
    bool lockFree;
    bool enableOutOfBand;
    uint16_t localPort;
    /* external fields used by other module */
    uint32_t tpgn;
    // 0: create 1: join
    uint8_t tpgnFlag;
    void *workLink;
    bool isSocketCreated;
    EAT_FlexCachePool *cachePool;
    bool isErrNotified;
    atomic_uint refcnt;
    bool enableBusyPoll;
};

typedef enum {
    EAT_API_TASK_INIT_CONN = 1,
    EAT_API_TASK_CLOSE_CONN = 2,
    EAT_API_TASK_SEND_DATAGRAM = 3,
    EAT_API_TASK_DELETE_SERVER = 4,
    EAT_API_TASK_STOP_LISTENER = 5,
    EAT_API_TASK_NETWORK_UNREACH = 6,
    EAT_API_TASK_CREATE_STREAM = 8,
    EAT_API_TASK_SEND_STREAM_DATA = 9,
    EAT_API_TASK_RESET_STREAM = 10,
    EAT_API_TASK_STREAM_CAN_READ = 11,
    EAT_API_TASK_CREATE_QUIC_STREAM = 12,
    EAT_API_TASK_SHUTDOWN_STREAM = 13,
} EAT_ApiTaskType;

typedef struct EAT_StreamParam {
    bool isQuicStream;
    union {
        // used when isQuicStream is false
        uint32_t streamHandleId;
        // used when isQuicStream is true
        uint64_t quicStreamId;
    };
} EAT_StreamParam;

typedef struct EAT_ApiTaskItem {
    EAT_ApiTaskType type;
    union {
        struct {
            EAT_Config config;
        } initContext;
        struct {
            EAT_StreamConfig streamConfig;
            EAT_StreamParam streamParam;
        } createStreamContext;
        struct {
            uint8_t *data;
            uint64_t length;
            bool fin;
            EAT_StreamParam streamParam;
        } streamDataContext;
        struct {
            EAT_StreamParam streamParam;
            uint64_t appError;
        } streamContext;
        struct {
            EAT_StreamParam streamParam;
            EAT_QuicStreamShutdown shutdown;
            uint64_t appError;
        } shutdownContext;
        struct {
            struct DatagramItem *dataGramItem;
        } datagramContext;
        struct {
            void *eat;
            uint8_t *terminatePacket;
            uint16_t terminatePacketLen;
        } server;
    } data;
} EAT_ApiTaskItem;

typedef struct EAT_InitIoConfig {
    EAT_HeadVersion headerVersion;
    EAT_SavedState savedState;
    UB_Config ubConfig;
    int32_t workerIdx;
} EAT_InitIoConfig;

static inline void EAT_FillInitIoConfig(EAT_InitIoConfig *config,
    const EAT_HeadVersion *headerVersion, const EAT_SavedState *savedState, const UB_Config *ubConfig)
{
    config->headerVersion = *headerVersion;
    config->ubConfig = *ubConfig;
    if (savedState != NULL) {
        config->savedState = *savedState;
    }
    config->workerIdx = 0;
}

static inline void EAT_ProcessReceive(EAT *eat)
{
    uint32_t size = eat->role == EAT_LISTENER ? g_eachListenerPktQueueSize : g_eachConnectionPktQueueSize;
    if (size > EAT_RECV_QUEUE_SIZE_MAX) {
        size = EAT_RECV_QUEUE_SIZE_MAX;
    }
    EAT_Packet *packets[size];
    uint32_t cnt = EAT_LockFreeQueueDequeue(eat->recvQueue, (void **)packets, size);
    if (cnt > 0) {
        EAT_BindingReceive(eat, packets, cnt);
    }
}

EAT_ErrorCode EAT_ConnRestoreConnection(EAT *eat, const EAT_Config *config);

uint64_t EAT_GetConnSrcId(EAT_BaseConnection *conn);

EAT_ErrorCode EAT_InitIo(EAT *eat, const EAT_IoOps *ioOps, EAT_InitIoConfig *ioConfig);

/* this function will be automatically called before main */
void __attribute__((constructor)) EAT_ApiConstructor(void);

bool EAT_PostTask(EAT *eat, EAT_ApiTaskItem *item);

void EAT_FreePrivateKeyAndCert(EAT *eat);

static inline void EAT_MaybeNotifyError(EAT *eat, EAT_ErrorCode errCode, const char *errDetail)
{
    if (eat->isErrNotified) {
        return;
    }
    if (eat->eventHandler.onError != NULL) {
        eat->eventHandler.onError(eat, eat->eventHandler.user, errCode, errDetail);
    }
    eat->isErrNotified = true;
}

static inline void EAT_Get(EAT *eat)
{
#ifdef __cplusplus
    eat->refcnt.fetch_add(1);
#else
    atomic_fetch_add(&eat->refcnt, 1);
#endif
}

static inline void EAT_Put(EAT *eat)
{
#ifdef __cplusplus
    eat->refcnt.fetch_sub(1);
#else
    atomic_fetch_sub(&eat->refcnt, 1);
#endif
}

#ifdef __cplusplus
}
#endif

#endif
