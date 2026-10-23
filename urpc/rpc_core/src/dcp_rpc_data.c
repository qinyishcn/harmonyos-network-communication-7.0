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

#include "dcp_rpc_data.h"

#include <stdio.h>

#include "nstackx_error.h"
#include "dcp_rpc_data_type.h"
#include "dcp_rpc_list.h"
#include "dcp_rpc_data_inner.h"
#include "dcp_rpc_compress.h"
#include "dcp_rpc_verification.h"

#include "urpc_tcp_adapter.h"

#include "dcp_rpc_time.h"
#include "nstackx_log.h"
#include "nstackx_timer.h"
#include "dcp_rpc_threadpool.h"

#include "securec.h"

#define TAG "NSTACKX_RPC_DATA"

#define URPC_VERSION_VALUE 2

static int32_t g_perfMode = 0;
static int32_t g_enableAnyCall = 0;

static int32_t g_urpcRetransSwitch = 0;
static int32_t g_urpcNeedRetrans = 0;
static int32_t g_urpcSessionId = -1;

#define RESEND_COUNT 10
#define TEN_MILLISECOND 10000
#define SECONE_TO_USEC 1000000
#define EXTRA_THREAD_POLL_US 100000

#define RTT_OLD_PERCENT 0.85
#define RTT_NEW_PERCENT 0.15

#define MTU_SIZE 1460
#define DATA_LEN_1MTU  (MTU_SIZE * 1)     /* 1460 */
#define DATA_LEN_8MTU  (MTU_SIZE * 8)     /* 11680 */
#define DATA_LEN_16MTU (MTU_SIZE * 16)    /* 23360 */
#define DATA_LEN_32MTU (MTU_SIZE * 32)    /* 46720 */
#define DATA_LEN_64MTU (MTU_SIZE * 64)    /* 93440 */
#define DATA_LEN_MAX   (0xFFFFFFFF)       /* 0xFFFFFFFF */

#define LEN_STAGE_ONE_RTT 3000
#define LEN_STAGE_TWO_RTT 12168
#define LEN_STAGE_THREE_RTT 15328
#define LEN_STAGE_FOUR_RTT 18560
#define LEN_STAGE_FIVE_RTT 21000
#define LEN_STAGE_SIX_RTT 22000

#define LENGTH_RANGE_NUM 6
static RpcDataRtt g_rpcRtt[LENGTH_RANGE_NUM] = {
    {1, DATA_LEN_1MTU, 0},
    {DATA_LEN_1MTU, DATA_LEN_8MTU, 0},
    {DATA_LEN_8MTU, DATA_LEN_16MTU, 0},
    {DATA_LEN_16MTU, DATA_LEN_32MTU, 0},
    {DATA_LEN_32MTU, DATA_LEN_64MTU, 0},
    {DATA_LEN_64MTU, DATA_LEN_MAX, 0},
};

static uint32_t g_standardRtt[LENGTH_RANGE_NUM] = {
    LEN_STAGE_ONE_RTT,
    LEN_STAGE_TWO_RTT,
    LEN_STAGE_THREE_RTT,
    LEN_STAGE_FOUR_RTT,
    LEN_STAGE_FIVE_RTT,
    LEN_STAGE_SIX_RTT
};

// OpCode
#define     URPC_REQ       0
#define     URPC_RESP      1
#define     URPC_HEARTBEAT_REQ      2
#define     URPC_HEARTBEAT_RESP   3
#define     URPC_MEASUREMENT_REQ   4
#define     URPC_MEASUREMENT_RESP   5

// Flag
#define  URPC_PROTO_FLAG_EXT_HDR_OC     0x01
#define  URPC_PROTO_FLAG_EXT_HDR_DEP    0x02
#define  URPC_PROTO_FLAG_EXT_HDR_ACCEL  0x04
#define  URPC_PROTO_FLAG_EXT_HDR_FRAG   0x08
#define  URPC_PROTO_FLAG_EXT_HDR_BATCH  0x0F
#define  URPC_PROTO_FLAG_EXT_HDR_COMPRESS  0x10
#define  URPC_PROTO_FLAG_RENDEZVOUS        0x20
#define  URPC_PROTO_FLAG_REQ_SESSIONLESS   0x40
#define  URPC_PROTO_FLAG_EXT_HDR_STREAM   (1UL<<14)
#define  URPC_PROTO_FLAG_EXT_HDR_FRAGMENT   (1UL<<13)
#define  URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY    (1UL<<12)
#define  URPC_PROTO_FLAG_EXT_HDR_CONTROL     (1UL << 11)

// hash m
#define M  249997

#define URPC_WORKTHREAD_MAX_NUMBER 100
#define URPC_HEADER_RESERVE_NUM 11
#define URPC_HEADER_TOTAL_SIZE 64

typedef struct {
    uint8_t version;
    uint8_t opCode;
    uint16_t flag;
    uint32_t reqSeqNum : 24;
    uint32_t errCode : 8;
    uint32_t dstSessionID;
    uint32_t dataLen;
} UrpcBaseHeader;

typedef struct {
    uint32_t functionID;
} UrpcRequestHeader;

typedef struct {
    uint32_t reserve[URPC_HEADER_RESERVE_NUM];
} UrpcExtendHeader;

typedef struct {
    uint32_t reserve : 24;
    uint32_t method : 8;
    uint32_t originDataLen;
} UrpcCompressHeader;

typedef struct {
    uint16_t batchSize;
    uint16_t batchID;
} UrpcBatchHeader;

typedef struct {
    uint32_t index : 24;
    uint32_t isLast : 1;
    uint32_t isRaw : 1;
    uint32_t reserve : 6;
} UrpcStreamHeader;

typedef struct {
    uint32_t index : 24;
    uint32_t isLast : 1;
    uint32_t reserve : 7;
    uint32_t totalSize;
    uint32_t offset;
} UrpcFragmentHeader;

typedef struct {
    uint32_t opCode : 4;
    uint32_t errcode : 4;
    uint32_t workerId : 24;
    uint32_t offset;
    uint64_t tokenId; /* Token ID uniquely identifies a consistent fragment request,
                         The current token id is the concatenation of session and RSN */
} UrpcConsistencyHeader;

enum ControlOpCode {
    CONTROL_OPCODE_CANCEL,
    CONTROL_OPCODE_MAX
};

typedef struct {
    uint32_t opCode : 8;
    uint32_t reserved : 24;
} UrpcControlHeader;

typedef struct {
    uint32_t status;
    pthread_mutex_t mutexLock;
} UrpcThreadMutexLock;

static UrpcThreadMutexLock g_urpcThreadLock;

typedef struct {
    MutexList sendRequestIdList;
    MutexList responseStreamList;
    MutexList requestStreamList;
} UrpcStreamList;
static UrpcStreamList g_urpcStreamList;

#define URPC_SPLICE_FLAG_LEN 100
#define URPC_UINT64_BIT_NUM 64
typedef struct {
    uint32_t isUsed;
    int32_t requestId;
    uint32_t isDone;
    uint32_t totalSize;
    uint32_t usedSize;
    uint8_t *buffer;
    uint64_t timeCount;
    uint64_t spliceFlag[URPC_SPLICE_FLAG_LEN];
} UrpcRawData;

static uint32_t g_urpcResourceInit = 0;

static uint8_t g_keepRun = 1;
static sem_t g_workSem;
static uint32_t g_taskCount = 0;

static pthread_t g_urpcExtraPid = INVALID_TID;
static int32_t g_urpcRunStatus = 1;
static int32_t g_urpcDestroying = 0;

static MethodInfo g_methodHead;
// reply callback function list header
static MutexList g_replyCallbackListHead;
static MutexList g_notifyCallbackListHead;

typedef struct {
    uint32_t isUse;
    int32_t serviceId;
    int32_t requestId;
    uint32_t totalSendSize;
    uint32_t sendOffset;
    uint32_t totalRecvSize;
    uint32_t recvOffset;
    uint64_t timeCount;
} UrpcProgressData;

#define URPC_MESSAGE_MAX_LEN (1 * 1024 * 1024)
#define URPC_MESSAGE_TOTAL_MAX_LEN (2 * 1024 * 1024 * 1024U)

static uint64_t g_urpcTimeCount = 0;

#define URPC_RECV_BUFFER_NUMBER 20

static UrpcThreadMutexLock g_urpcProgressLock;
static UrpcProgressData g_urpcProgressData[URPC_RECV_BUFFER_NUMBER];

static UrpcRawData *g_recvRawData = NULL;

#define URPC_FUNCTION_ID_MAX 0xFFFF
static UrpcFunctionInfo *g_urpcFuncInfo = NULL;
static uint32_t g_urpcFuncNum = 0;

static TransInterface g_transInterface = {
    UrpcTcpListen,
    NULL,
    UrpcTcpConnect,
    UrpcTcpClose,
    UrpcTcpSend,
};

static RpcDataNode *AllocRpcDataNode(uint32_t reqDataSize)
{
    RpcDataNode *node = calloc(1, sizeof(RpcDataNode));
    if (node == NULL) {
        return NULL;
    }

    node->bufLen = reqDataSize;

    if (reqDataSize == 0) {
        node->buffer = NULL;
        return node;
    }

    node->buffer = calloc(1, reqDataSize);
    if (node->buffer == NULL) {
        free(node);
        return NULL;
    }

    return node;
}

// Create the Reply Callback node.
static ReplyCallbackNode *AllocReplyCallbackNode(void)
{
    ReplyCallbackNode *node = calloc(1, sizeof(ReplyCallbackNode));
    if (node == NULL) {
        return NULL;
    }
    return node;
}

// BKDRHash
static uint32_t ComputeFunctionID(const char *str)
{
    if (str == NULL) {
        return URPC_FUNCTION_ID_MAX;
    }

#ifdef BUILD_WITH_UNITRANS
    (void)M;
    uint32_t index;
    if (g_urpcFuncNum == 0 || g_urpcFuncInfo == NULL) {
        LOGI(TAG, "funcinfo is invalid %u", g_urpcFuncNum);
        return URPC_FUNCTION_ID_MAX;
    }
    for (index = 0; index < g_urpcFuncNum; index++) {
        if (strcmp(str, g_urpcFuncInfo[index].name) == 0) {
            LOGD(TAG, "service name is %s id is %u", str, g_urpcFuncInfo[index].functionID);
            return g_urpcFuncInfo[index].functionID;
        }
    }
    LOGI(TAG, "call name is not ok");
    return URPC_FUNCTION_ID_MAX;
#else
    uint32_t seed = 131; /* 31 131 1313 13131 131313 etc.. */
    uint32_t hash = 0;
    int32_t value;
    char *temp = (char *)str;
    while (*temp) {
        value = (int32_t)(*temp);
        hash = hash * seed + (uint32_t)value;
        temp++;
    }
    hash = hash % M;
    LOGD(TAG, "service name is %s id is %u.", str, hash);
    return hash;
#endif
}

ConnectCallback g_clientConnCallBack = {NULL, NULL, NULL, NULL};
ConnectCallback g_serverConnCallBack = {NULL, NULL, NULL, NULL};

static void UrpcClearProgressDataBySessionId(int32_t sessionId)
{
    int32_t index;
    UrpcProgressData *progressData = NULL;

    if (g_urpcProgressLock.status == 0 || PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        progressData = &g_urpcProgressData[index];
        if (progressData->isUse == 1 && progressData->serviceId == sessionId) {
            if (memset_s(progressData, sizeof(UrpcProgressData), 0, sizeof(UrpcProgressData)) != 0) {
                LOGE(TAG, "memset_s error");
            }
        }
    }

    if (g_urpcProgressLock.status == 0 || PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }
}

static UrpcProgressData *GetUsedProgressData(int32_t requestId)
{
    int32_t index;
    UrpcProgressData *progressData;

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        progressData = &g_urpcProgressData[index];
        if (progressData->isUse == 1) {
            if (progressData->requestId == requestId) {
                return &g_urpcProgressData[index];
            }
        }
    }

    return NULL;
}

static int32_t GetOldProgressData(void)
{
    int32_t index;
    int32_t oldIndex = 0;
    uint64_t timeCount = g_urpcProgressData[0].timeCount;
    UrpcProgressData *progressData = NULL;

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        progressData = &g_urpcProgressData[index];
        if (timeCount > progressData->timeCount) {
            timeCount = progressData->timeCount;
            oldIndex = index;
        }
    }

    if (memset_s(&g_urpcProgressData[oldIndex], sizeof(UrpcProgressData), 0, sizeof(UrpcProgressData)) != 0) {
        return NSTACKX_EFAILED;
    }

    return oldIndex;
}

static UrpcProgressData *GetNewProgressData(int32_t requestId)
{
    int32_t index;
    int32_t unuseIndex = -1;

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        if (g_urpcProgressData[index].isUse == 0) {
            unuseIndex = index;
            break;
        }
    }

    if (unuseIndex == -1) {
        unuseIndex = GetOldProgressData();
        LOGI(TAG, "all progress data is used, requestId %d clean %d", requestId, unuseIndex);
    }
    (void)memset_s(&g_urpcProgressData[unuseIndex], sizeof(UrpcProgressData), 0, sizeof(UrpcProgressData));
    g_urpcProgressData[unuseIndex].isUse = 1;
    g_urpcProgressData[unuseIndex].requestId = requestId;
    g_urpcProgressData[unuseIndex].timeCount = g_urpcTimeCount;
    g_urpcTimeCount++;

    return &g_urpcProgressData[unuseIndex];
}

static void AddProgressData(int32_t requestId, uint32_t totalSize)
{
    if (PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }
    UrpcProgressData *progressData = GetUsedProgressData(requestId);
    if (progressData == NULL) {
        progressData = GetNewProgressData(requestId);
        progressData->totalSendSize = totalSize;
    }
    LOGI(TAG, "requestId %d get progress data success.", requestId);
    if (PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

static void UrpcUpdateSendProgressData(int32_t requestId, uint32_t len, uint32_t index)
{
    (void)index;
    if (g_urpcProgressLock.status == 0 || PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    UrpcProgressData *progressData = GetUsedProgressData(requestId);
    if (progressData != NULL) {
        if (progressData->sendOffset + len < progressData->totalSendSize) {
            progressData->sendOffset = progressData->sendOffset + len;
        } else {
            progressData->sendOffset = progressData->totalSendSize;
            LOGI(TAG, "send success. requestId %d, totalSendSize %d.", requestId, progressData->totalSendSize);
        }
    } else {
        LOGE(TAG, "get progress data failed. requestId %d.", requestId);
    }

    if (g_urpcProgressLock.status == 0 || PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

static void UrpcUpdateRecvProgressData(RpcDataNode *node)
{
    if (g_urpcProgressLock.status == 0 || PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    UrpcProgressData *progressData = GetUsedProgressData(node->requestId);
    if (progressData != NULL) {
        progressData->totalRecvSize = node->totalSize;
        if (progressData->recvOffset + node->bufLen <=  progressData->totalRecvSize) {
            progressData->recvOffset = progressData->recvOffset + node->bufLen;
        } else {
            progressData->recvOffset = progressData->totalRecvSize;
        }
    } else {
        LOGE(TAG, "get progress  requestId %d", node->requestId);
    }

    if (g_urpcProgressLock.status == 0 || PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

static void UpdateProgressDataOffset(int32_t requestId, uint32_t offset)
{
    if (PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    UrpcProgressData *progressData = GetUsedProgressData(requestId);
    if (progressData != NULL) {
        progressData->sendOffset = offset;
    }

    if (PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

int32_t UrpcGetProgressStat(int32_t requestId, UrpcTransProgress *stat)
{
    int32_t ret;
    UrpcProgressData *progressData = NULL;

    if (stat == NULL) {
        LOGE(TAG, "invalid para");
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }

    progressData = GetUsedProgressData(requestId);
    if (progressData == NULL) {
        stat->requestId = requestId;
        LOGE(TAG, "get progress data failed requestId %d", requestId);
        ret = NSTACKX_EFAILED;
    } else {
        stat->requestId = progressData->requestId;
        stat->requestTotalSize = progressData->totalSendSize;
        stat->requestTxSize = progressData->sendOffset;
        stat->responseTotalSize = progressData->totalRecvSize;
        stat->responseRxSize = progressData->recvOffset;
        ret = NSTACKX_EOK;
    }

    if (PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }

    return ret;
}

void UrpcClearProgressStat(int32_t requestId)
{
    UrpcProgressData *progressData = NULL;

    if (g_urpcProgressLock.status == 0 || PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    progressData = GetUsedProgressData(requestId);
    if (progressData != NULL) {
        if (memset_s(progressData, sizeof(UrpcProgressData), 0, sizeof(UrpcProgressData)) != 0) {
            LOGE(TAG, "memset_s error");
        }
        LOGI(TAG, "clear progress stat requestId %d.", requestId);
    } else {
        LOGI(TAG, "requestId %d progress data has clean.", requestId);
    }

    if (g_urpcProgressLock.status == 0 || PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }
}

void UrpcPrintProgressDataOnError(int32_t requestId, int32_t errCode)
{
    if (PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }
    UrpcProgressData *progressData = GetUsedProgressData(requestId);
    if (progressData != NULL) {
        LOGE(TAG,
            "requestId %d has error. errcode %d totalSendSize %u sendOffset %u totalRecvSize %u recvOffset %u",
            requestId,
            errCode,
            progressData->totalSendSize,
            progressData->sendOffset,
            progressData->totalRecvSize,
            progressData->recvOffset);
    }
    if (PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }
}

static bool IsRawDataSendCompletely(int32_t requestId)
{
    bool sendFinish = false;
    if (PthreadMutexLock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return sendFinish;
    }
    UrpcProgressData *progressData = GetUsedProgressData(requestId);
    if (progressData != NULL && progressData->sendOffset == progressData->totalSendSize) {
        sendFinish = true;
    }
    if (PthreadMutexUnlock(&g_urpcProgressLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }
    return sendFinish;
}

static bool IsRawDataRecvCompletely(UrpcRawData *rawData)
{
    if (rawData->isDone == 1 && rawData->usedSize == rawData->totalSize) {
        return true;
    }
    return false;
}

static bool IsSliceRepeated(UrpcRawData *rawData, uint32_t index)
{
    if (index >= URPC_UINT64_BIT_NUM * URPC_SPLICE_FLAG_LEN) {
        return false;
    } else if (rawData->spliceFlag[index / URPC_UINT64_BIT_NUM] & (1ULL << (index % URPC_UINT64_BIT_NUM))) {
        return true;
    }
    rawData->spliceFlag[index / URPC_UINT64_BIT_NUM] |= 1ULL << (index % URPC_UINT64_BIT_NUM);
    return false;
}

static void UrpcResetRawData(UrpcRawData *rawData)
{
    if (rawData == NULL) {
        return;
    }

    if (rawData->buffer != NULL) {
        free(rawData->buffer);
        rawData->buffer = NULL;
    }

    (void)memset_s(rawData, sizeof(UrpcRawData), 0, sizeof(UrpcRawData));
    LOGI(TAG, "resume raw data success, requestId: %d.", rawData->requestId);
    rawData->requestId = -1;
}

static int32_t GetOldRawDataIndex()
{
    int32_t index;
    int32_t oldIndex = 0;
    uint64_t timeCount = g_recvRawData[0].timeCount;
    UrpcRawData *rawData = NULL;

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        rawData = &g_recvRawData[index];
        if (timeCount > rawData->timeCount) {
            timeCount = rawData->timeCount;
            oldIndex = index;
        }
    }

    UrpcResetRawData(&g_recvRawData[oldIndex]);

    return oldIndex;
}

static UrpcRawData *GetRecvRawData(int32_t requestId, uint32_t totalSize)
{
    if (totalSize > URPC_MESSAGE_TOTAL_MAX_LEN) {
        LOGE(TAG, "receive raw data total size %u is too big.", totalSize);
        return NULL;
    }
    int32_t index;
    int32_t unuseIndex = -1;

    UrpcRawData *rawData;

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        rawData = &g_recvRawData[index];
        if (rawData->isUsed == 1) {
            if (rawData->requestId == requestId) {
                LOGD(TAG, "get used raw data index %d, requestId: %d.", index, requestId);
                return &g_recvRawData[index];
            }
        } else {
            if (unuseIndex == -1) {
                unuseIndex = index;
            }
        }
    }

    if (unuseIndex == -1) {
        unuseIndex = GetOldRawDataIndex();
        LOGI(TAG, "all raw data list is used requestId %d and clean old index %d", requestId, unuseIndex);
    }

    g_recvRawData[unuseIndex].isUsed = 1;
    g_recvRawData[unuseIndex].requestId = requestId;
    g_recvRawData[unuseIndex].isDone = 0;
    g_recvRawData[unuseIndex].buffer = calloc(1, totalSize);
    if (g_recvRawData[unuseIndex].buffer == NULL) {
        LOGI(TAG, "malloc failed for raw data index %d", unuseIndex);
        g_recvRawData[unuseIndex].isUsed = 0;
        return NULL;
    }
    g_recvRawData[unuseIndex].totalSize = totalSize;
    g_recvRawData[unuseIndex].usedSize = 0;
    g_recvRawData[unuseIndex].timeCount = g_urpcTimeCount;
    g_urpcTimeCount++;
    LOGI(TAG, "requestId %d get unused raw data index %d.", requestId, unuseIndex);

    return &g_recvRawData[unuseIndex];
}

static void UrpcUninitRequestSem(RpcRequestIdNode *node, int32_t index)
{
    int32_t i;

    for (i = 0; i < index; i++) {
        SemDestroy(&(node->sem[i]));
        LOGE(TAG, "Sem uninit index %d", i);
    }
}

static void UrpcReinitRequestIdNode(RpcRequestIdNode *node)
{
    int32_t index;
    int32_t semValue;
    sem_t *sem = NULL;

    if (node == NULL) {
        return;
    }

    node->post = 0;
    node->status = 0;

    for (index = 0; index < URPC_SEM_TYPE_MAX; index++) {
        sem = &(node->sem[index]);
        SemGetValue(sem, &semValue);
        while (semValue != 0) {
            LOGI(TAG, "sem %d value is %d.", index, semValue);
            if (semValue > 0) {
                SemWait(sem);
            } else {
                SemPost(sem);
            }
            SemGetValue(sem, &semValue);
        }
    }
}

static RpcRequestIdNode *UrpcGetUsedRequestIdNode(int32_t requestId)
{
    bool isFind = false;
    RpcRequestIdNode *node = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return NULL;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;

    while (temp != head) {
        node = (RpcRequestIdNode *)temp;
        if (node->requestId == requestId) {
            isFind = true;
            break;
        }
        temp = temp->next;
    }

    if (isFind) {
        UrpcReinitRequestIdNode(node);
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return NULL;
    }

    if (isFind == false) {
        return NULL;
    }

    return node;
}

static void ReportErrorByNotify(int32_t requestId, int32_t errCode)
{
    ReplyCallbackNode *node = NULL;
    int32_t ret = ReplyCallbackListFind(&g_notifyCallbackListHead, &node, requestId);
    if (ret == NSTACKX_EOK) {
        if (node->notify != NULL) {
            node->notify(requestId, errCode, node->arg);
        }
        free(node);
        return;
    }
    ret = ReplyCallbackListFind(&g_replyCallbackListHead, &node, requestId);
    if (ret == NSTACKX_EOK) {
        if (node->callBack != NULL) {
            node->callBack(NULL, 0, node->arg, requestId, errCode);
        }
        free(node);
    }
}

static int32_t UrpcAddRequestIdNode(int32_t requestId, uint32_t dataType)
{
    int32_t ret;
    int32_t index;

    RpcRequestIdNode *node = NULL;

    if (dataType == URPC_DATA_TYPE_COMMON) {
        return NSTACKX_EOK;
    }

    node = UrpcGetUsedRequestIdNode(requestId);
    if (node != NULL) {
        LOGI(TAG, "requestId %d node is exist.", requestId);
        return NSTACKX_EOK;
    }

    node = calloc(1, sizeof(RpcRequestIdNode));
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    node->requestId = requestId;
    node->dataType = dataType;

    for (index = 0; index < URPC_SEM_TYPE_MAX; index++) {
        if (SemInit(&(node->sem[index]), 0, 0) != 0) {
            LOGE(TAG, "requestId sem SemInit error index %d", index);
            UrpcUninitRequestSem(node, index);
            free(node);
            return NSTACKX_EFAILED;
        }
    }

    node->semNum = URPC_SEM_TYPE_MAX;

    ret = MutexListAddNode(&g_urpcStreamList.sendRequestIdList, &node->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "send request id list add node fail");
        free(node);
        return ret;
    }

    return NSTACKX_EOK;
}

static RpcRequestIdNode* UrpcGetRequestIdNode(int32_t requestId)
{
    bool isFind = false;
    RpcRequestIdNode *node = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock failed");
        return NULL;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *curNode = head->next;

    while (curNode != head) {
        node = (RpcRequestIdNode *)curNode;
        if (node->requestId == requestId) {
            isFind = true;
            break;
        }
        curNode = curNode->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return NULL;
    }

    if (isFind == false) {
        return NULL;
    }

    return node;
}

static void UrpcSempostRequestId(int32_t requestId, int32_t status, int32_t repeat)
{
    bool isFind = false;
    int32_t index;
    RpcRequestIdNode *node = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;

    while (temp != head) {
        node = (RpcRequestIdNode *)(void *)temp;
        if (node->requestId == requestId) {
            isFind = true;
            break;
        }
        temp = temp->next;
    }

    if (isFind) {
        LOGI(TAG, "sem post %d requestId %d old status %d status %d.", node->post, node->requestId, node->status,
            status);
        if (node->post == 0 || repeat) {
            node->status = status;
            node->post = 1;
            for (index = 0; index < URPC_SEM_TYPE_MAX; index++) {
                SemPost(&(node->sem[index]));
            }
        }
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return;
    }

    return;
}

static void UrpcSempostAllRequestId(int32_t status)
{
    int32_t index;
    RpcRequestIdNode *node = NULL;

    if (g_urpcStreamList.sendRequestIdList.size == 0) {
        return;
    }

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;
    while (temp != head) {
        node = (RpcRequestIdNode *)temp;
        LOGI(TAG, "sem post %d requestId %d old status %d status %d.", node->post, node->requestId, node->status,
            status);
        node->status = status;
        node->post = 1;
        for (index = 0; index < URPC_SEM_TYPE_MAX; index++) {
            SemPost(&(node->sem[index]));
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return;
    }

    return;
}

void UrpcDeleteNotifyCbByRequestId(int32_t requestId)
{
    ReplyCallbackNode *cbNode = NULL;

    if (PthreadMutexLock(&g_notifyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread notify list mutex lock error");
        return;
    }

    List *head = &g_notifyCallbackListHead.head;
    List *tempNode = head->next;

    while (tempNode != head) {
        cbNode = (ReplyCallbackNode *)tempNode;
        tempNode = tempNode->next;
        if (cbNode->requestId == requestId) {
            LOGI(TAG, "delete notify callback success with requestId %d.", requestId);
            g_notifyCallbackListHead.size--;
            ListRemoveNode(&cbNode->list);
            free(cbNode);
            break;
        }
    }

    if (PthreadMutexUnlock(&g_notifyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread notify  list mutex unlock error");
        return;
    }
}

static void *UrpcExtraThread(void *arg)
{
    ReplyCallbackNode *replyNode = NULL;
    struct timespec nowTime;
    uint32_t spendTime;
 
    SetThreadName("UrpcThread");
 
    LOGI(TAG, "create extra success.");
 
    while (g_urpcRunStatus == 1) {
        /* check callback timeout */
        if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex lock error");
            return NULL;
        }
 
        List *head = &g_replyCallbackListHead.head;
        List *temp = head->next;
        while (temp != head) {
            replyNode = (ReplyCallbackNode *)temp;
            temp = temp->next;
            ClockGetTime(CLOCK_MONOTONIC, &nowTime);
            spendTime = GetTimeDiffMs(&nowTime, &replyNode->startTime);
            if (spendTime >= replyNode->timeOut) {
                int32_t reqId = replyNode->requestId;
                void *cbArg = replyNode->arg;
                ReplyCallBack cb = replyNode->callBack;
                ListRemoveNode(&replyNode->list);
                g_replyCallbackListHead.size--;
                free(replyNode);

                if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
                    LOGE(TAG, "pthread mutex unlock error");
                    return NULL;
                }

                if (!g_urpcDestroying && cb != NULL) {
                    UrpcPrintProgressDataOnError(reqId, URPC_RETURN_TIMEOUT);
                    cb(NULL, 0, cbArg, reqId, URPC_RETURN_TIMEOUT);
                    UrpcClearProgressStat(reqId);
                    UrpcDeleteNotifyCbByRequestId(reqId);
                    LOGE(TAG, "requestId %d timeout.", reqId);
                    UrpcDeleteRequestIdNode(reqId);
                } else {
                    UrpcDeleteNotifyCbByRequestId(reqId);
                    UrpcDeleteRequestIdNode(reqId);
                }

                if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
                    LOGE(TAG, "pthread mutex lock error");
                    return NULL;
                }
                head = &g_replyCallbackListHead.head;
                temp = head->next;
            }
        }
 
        if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex unlock error");
            return NULL;
        }
 
        (void)usleep(EXTRA_THREAD_POLL_US);
    }

    LOGI(TAG, "extra exit success.");
 
    (void)arg;
    return NULL;
}

static void UrpcInitExtraThread(void)
{
    int32_t ret;
    g_urpcRunStatus = 1;
    ret = PthreadCreate(&g_urpcExtraPid, NULL, UrpcExtraThread, NULL);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "create urpc main thread failed");
        return;
    }
}
 
static void UrpcDeInitExtraThread(void)
{
    if (g_urpcExtraPid == INVALID_TID) {
        return;
    }

    (void)pthread_detach(g_urpcExtraPid);
    g_urpcExtraPid = INVALID_TID;
}

static int32_t UrpcAddRequestCallback(int32_t serviceId, int32_t requestId, ReplyCallBack replyCallBack,
    void *callBackArg, uint32_t timeOut)
{
    int32_t ret;
    ReplyCallbackNode *replyNode = NULL;
    MutexList *replyListHead = &g_replyCallbackListHead;

    if (replyCallBack == NULL) {
        return NSTACKX_EOK;
    }

    UrpcDeleteReplyCbByRequestId(requestId);

    replyNode = AllocReplyCallbackNode();
    if (replyNode == NULL) {
        LOGE(TAG, "reply callback calloc failed");
        return NSTACKX_EFAILED;
    }
    replyNode->requestId = requestId;
    replyNode->sessionId = serviceId;
    ClockGetTime(CLOCK_MONOTONIC, &replyNode->startTime);
    replyNode->timeOut = timeOut;
    replyNode->arg = callBackArg;
    replyNode->callBack = replyCallBack;
    replyNode->notify = NULL;
    ret = MutexListAddNode(replyListHead, &replyNode->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "reply callback list add node fail");
        free(replyNode);
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexLock(&g_urpcThreadLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (g_urpcExtraPid == INVALID_TID) {
        UrpcInitExtraThread();
    }
    if (PthreadMutexUnlock(&g_urpcThreadLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "reply callback list add node success.");

    return NSTACKX_EOK;
}

static int32_t UrpcAddNotifyCallback(int32_t sessionId, int32_t requestId, NotifyCallBack notifyCallBack,
    void *callBackArg)
{
    int32_t ret;
    ReplyCallbackNode *replyNode = NULL;
    MutexList *replyListHead = &g_notifyCallbackListHead;

    if (notifyCallBack == NULL) {
        return NSTACKX_EOK;
    }

    UrpcDeleteNotifyCbByRequestId(requestId);

    replyNode = AllocReplyCallbackNode();
    if (replyNode == NULL) {
        LOGE(TAG, "notify callback calloc failed");
        return NSTACKX_EFAILED;
    }
    replyNode->sessionId = sessionId;
    replyNode->requestId = requestId;
    replyNode->arg = callBackArg;
    replyNode->callBack = NULL;
    replyNode->notify = notifyCallBack;
    ret = MutexListAddNode(replyListHead, &replyNode->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "reply callback list add node fail");
        free(replyNode);
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "notify callback list add node success");

    return NSTACKX_EOK;
}

static void UrpcClearSendlistByRequestId(int32_t sessionId, int32_t requestId)
{
    int32_t count = 0;
    RpcDataNode *node = NULL;
    RpcDataList *dataList = GetDataListByServiceId(sessionId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed.", sessionId);
        return;
    }

    if (PthreadMutexLock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    List *head = &dataList->sendBlockList.head;
    List *temp = head->next;

    while (temp != head) {
        node = (RpcDataNode *)(void *)temp;
        temp = temp->next;
        if (node->requestId == requestId) {
            count++;
            ListRemoveNode(&node->list);
            dataList->sendBlockList.size--;
            FreeDataNode(node);
        }
    }

    if (PthreadMutexUnlock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    LOGI(TAG, "clear %d send node with sessionId %d and requestId %d.", count, sessionId, requestId);
}

int32_t UrpcSendStreamStartNode(UrpcCallBuffer *callBuffer, ReplyCallBack replyCallBack, void *callBackArg)
{
    int32_t ret;
    RpcDataNode *node = NULL;

    if (callBuffer == NULL || callBuffer->funcName == NULL) {
        LOGE(TAG, "invalid paras.");
        return NSTACKX_EFAILED;
    }

    if (callBuffer->totalSize > (uint32_t)URPC_MESSAGE_TOTAL_MAX_LEN) {
        LOGE(TAG, "totalsize %u is too big", callBuffer->totalSize);
        return NSTACKX_EFAILED;
    }

    int32_t serviceId = callBuffer->serviceId;
    int32_t requestId = callBuffer->requestId;
    /* clear remained datanode of last request because continuous transmit may use same requestid */
    UrpcClearSendlistByRequestId(serviceId, requestId);

    ret = UrpcAddRequestCallback(serviceId, requestId, replyCallBack, callBackArg, callBuffer->timeOut);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    AddProgressData(requestId, callBuffer->totalSize);

    ret = UrpcAddRequestIdNode(requestId, callBuffer->dataType);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    if (callBuffer->dataType == URPC_DATA_TYPE_IOSTREAM) {
        return NSTACKX_EOK;
    }

    RpcDataList *dataList = GetDataListByServiceId(serviceId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed.", serviceId);
        return NSTACKX_EFAILED;
    }

    node = AllocRpcDataNode(0);
    if (node == NULL) {
        LOGE(TAG, "alloc rpc start data node failed");
        return NSTACKX_ENOMEM;
    }

    uint32_t functionId = ComputeFunctionID(callBuffer->funcName);
    ret = InitRpcDataNodeWithBuffer(node, serviceId, functionId, callBuffer);
    if (ret != NSTACKX_EOK) {
        FreeDataNode(node);
        LOGE(TAG, "clone rpc request failed");
        return ret;
    }

    node->requestId = requestId;
    node->priority = callBuffer->priority;

    ret = MutexListAddNode(&dataList->sendBlockList, &node->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "recv list add node fail");
        FreeDataNode(node);
        return ret;
    }

    LOGI(TAG, "add stream start node success.");

    return ret;
}

int32_t UrpcSendStreamData(UrpcCallBuffer *callBuffer, uint32_t isLast)
{
    int32_t ret;
    int32_t serviceId;
    uint32_t funcId;
    RpcDataNode *node = NULL;

    if (callBuffer == NULL) {
        LOGE(TAG, "null paras.");
        return NSTACKX_EFAILED;
    }

    if (callBuffer->len > (uint32_t)URPC_MESSAGE_MAX_LEN) {
        LOGE(TAG, "buffer size %u is too big", callBuffer->len);
        return NSTACKX_EFAILED;
    }

    serviceId = callBuffer->serviceId;
    RpcDataList *dataList = GetDataListByServiceId(serviceId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed.", serviceId);
        return NSTACKX_EFAILED;
    }
    node = AllocRpcDataNode(callBuffer->len);
    if (node == NULL) {
        LOGE(TAG, "alloc rpc stream data node failed");
        return NSTACKX_ENOMEM;
    }

    funcId = ComputeFunctionID(callBuffer->funcName);
    ret = InitRpcDataNodeWithBuffer(node, serviceId, funcId, callBuffer);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "init rpc data failed");
        FreeDataNode(node);
        return ret;
    }

    node->isResume = callBuffer->isResume;
    node->requestId = callBuffer->requestId;
    node->isLast = isLast;

    ret = MutexListAddNode(&dataList->sendBlockList, &node->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "recv list add node fail");
        FreeDataNode(node);
        return ret;
    }

    return NSTACKX_EOK;
}

int32_t UrpcDeleteRequestIdNode(int32_t requestId)
{
    RpcRequestIdNode *node = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return NSTACKX_EFAILED;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;
    while (temp != head) {
        node = (RpcRequestIdNode *)temp;
        if (node->requestId == requestId) {
            ListRemoveNode(&node->list);
            FreeRequestIdNode(node);
            g_urpcStreamList.sendRequestIdList.size--;
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "requestId %d delete node success current size is %u.", requestId,
        g_urpcStreamList.sendRequestIdList.size);

    return NSTACKX_EOK;
}

static RpcDataNode *UrpcGetResponseNode(int32_t requestId)
{
    bool isFind = false;
    RpcDataNode *dataNode = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.responseStreamList.lock) != 0) {
        LOGE(TAG, "responseStreamList mutex lock error");
        return NULL;
    }

    List *head = &g_urpcStreamList.responseStreamList.head;
    List *temp = head->next;

    while (temp != head) {
        dataNode = (RpcDataNode *)(void *)temp;
        if (dataNode->requestId == requestId) {
            isFind = true;
            ListRemoveNode(&dataNode->list);
            g_urpcStreamList.responseStreamList.size--;
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.responseStreamList.lock) != 0) {
        LOGE(TAG, "responseStreamList mutex unlock error");
        if (isFind == true) {
            FreeDataNode(dataNode);
        }
        return NULL;
    }

    if (isFind == false) {
        return NULL;
    }

    return dataNode;
}

int32_t UrpcGetResponseData(int32_t requestId, uint8_t **buffer, uint32_t *dataLen, uint32_t timeOut, uint32_t *isLast)
{
    int32_t ret = NSTACKX_EOK;
    RpcDataNode *dataNode = NULL;

    if (buffer == NULL || dataLen == NULL || isLast == NULL) {
        return NSTACKX_EFAILED;
    }

    *isLast = 0;
    RpcRequestIdNode *node = UrpcGetRequestIdNode(requestId);
    if (node == NULL) {
        LOGE(TAG, "node is NULL.");
        return NSTACKX_EFAILED;
    } else {
        LOGI(TAG, "start to wait requestId %d response timeOut %u ms.", requestId, timeOut);
        SemTimedWaitExcludeEintr(&(node->sem[URPC_SEM_TYPE_RESPONSE]), timeOut);
        LOGI(TAG, "start to wait requestId %d response done.", requestId);
    }

    dataNode = UrpcGetResponseNode(requestId);
    if (dataNode == NULL) {
        if (node->status == 0) {
            UrpcPrintProgressDataOnError(requestId, URPC_RETURN_TIMEOUT);
            UrpcClearProgressStat(requestId);
            node->status = URPC_RETURN_TIMEOUT;
        }
        LOGE(TAG, "dataNode is NULL and status is %d.", node->status);
        if (node->status == URPC_RETURN_RETRANS_REQ) {
            if (IsRawDataSendCompletely(requestId)) {
                node->status = URPC_RETURN_RETRANS_RESP;
            }
            UrpcPrintProgressDataOnError(requestId, node->status);
            UrpcClearProgressStat(requestId);
        } else {
            UrpcDeleteNotifyCbByRequestId(requestId);
            if (node->status != URPC_RETURN_PAUSE_REQ) {
                int32_t status = node->status;
                (void)UrpcDeleteRequestIdNode(requestId);
                return status;
            } else if (IsRawDataSendCompletely(requestId)) {
                node->status = URPC_RETURN_PAUSE_RESP;
            }
        }

        return node->status;
    }

    *buffer = dataNode->buffer;
    *dataLen = dataNode->bufLen;
    if (dataNode->dataType == URPC_DATA_TYPE_COMMON) {
        /* delete requestid in sendRequestIdList */
        ret = UrpcDeleteRequestIdNode(requestId);
    } else if (dataNode->dataType == URPC_DATA_TYPE_STREAM) {
        if (dataNode->isLast == 1) {
            *isLast = 1;
            /* delete requestid in sendRequestIdList */
            ret = UrpcDeleteRequestIdNode(requestId);
        }
    } else if (dataNode->dataType == URPC_DATA_TYPE_IOSTREAM) {
        ret = UrpcDeleteRequestIdNode(requestId);
    }
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "delete requestId %d in sendRequestIdList error", requestId);
    }

    free(dataNode);

    UrpcDeleteNotifyCbByRequestId(requestId);

    UrpcClearProgressStat(requestId);

    LOGI(TAG, "get response data success.");

    return NSTACKX_EOK;
}

int32_t UrpcGetRequestData(int32_t requestId, uint8_t **buffer, uint32_t *dataLen, uint32_t *isLast)
{
    int32_t find = 0;
    RpcDataNode *dataNode = NULL;

    if (buffer == NULL || dataLen == NULL || isLast == NULL) {
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexLock(&g_urpcStreamList.requestStreamList.lock) != 0) {
        LOGE(TAG, "requestStreamList mutex lock error");
        return NSTACKX_EFAILED;
    }

    List *head = &g_urpcStreamList.requestStreamList.head;
    List *temp = head->next;

    while (temp != head) {
        dataNode = (RpcDataNode *)(void *)temp;
        if (dataNode->requestId == requestId) {
            ListRemoveNode(&dataNode->list);
            g_urpcStreamList.requestStreamList.size--;
            find = 1;
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.requestStreamList.lock) != 0) {
        LOGE(TAG, "requestStreamList mutex unlock error");
        if (find == 1) {
            FreeDataNode(dataNode);
        }
        return NSTACKX_EFAILED;
    }

    if (find == 0) {
        LOGE(TAG, "has no request of requestId %d", requestId);
        return NSTACKX_EFAILED;
    }

    *buffer = dataNode->buffer;
    *dataLen = dataNode->bufLen;

    if (dataNode->isLast) {
        *isLast = 1;
    } else {
        *isLast = 0;
    }

    free(dataNode);

    LOGI(TAG, "get request data success.");

    return NSTACKX_EOK;
}

static int32_t DComputeCallWithBuffer(UrpcCallBuffer *callBuffer,
    ReplyCallBack replyCallBack, void *callBackArg)
{
    int32_t ret;
    int32_t serviceId;
    int32_t requestId;
    RpcDataNode *node = NULL;

    if (callBuffer == NULL || callBuffer->buffer == NULL) {
        return NSTACKX_EFAILED;
    }

    serviceId = callBuffer->serviceId;
    requestId = callBuffer->requestId;

    AddProgressData(requestId, callBuffer->totalSize);

    RpcDataList *rpcDataList = GetDataListByServiceId(serviceId);
    if (rpcDataList == NULL) {
        LOGE(TAG, "get sessionId %d failed.", serviceId);
        return NSTACKX_EFAILED;
    }

    node = AllocRpcDataNode(callBuffer->len);
    if (node == NULL) {
        LOGE(TAG, "alloc rpc data node failed");
        return NSTACKX_ENOMEM;
    }

    uint32_t funcId = ComputeFunctionID(callBuffer->funcName);
    ret = InitRpcDataNodeWithBuffer(node, serviceId, funcId, callBuffer);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "clone rpc request failed");
        FreeDataNode(node);
        return NSTACKX_EFAILED;
    }

    node->requestId = requestId;

    ret = UrpcAddRequestIdNode(requestId, callBuffer->dataType);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "UrpcAddRequestIdNode failed");
        FreeDataNode(node);
        return NSTACKX_EFAILED;
    }

    ret = MutexListAddNode(&rpcDataList->sendBlockList, &node->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "recv list add node fail");
        FreeDataNode(node);
        return NSTACKX_EFAILED;
    }

    ret = UrpcAddRequestCallback(serviceId, requestId, replyCallBack, callBackArg, callBuffer->timeOut);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    return requestId;
}

int32_t DComputeCallBuffer(UrpcCallBuffer *callBuffer, ReplyCallBack replyCallBack,
    void *callBackArg)
{
    if (callBuffer == NULL || callBuffer->buffer == NULL || callBuffer->funcName == NULL) {
        LOGE(TAG, "callBuffer is invalid");
        return NSTACKX_EFAILED;
    }

    if (callBuffer->len > URPC_MESSAGE_MAX_LEN) {
        LOGE(TAG, "buffer size %u is too big", callBuffer->len);
        return NSTACKX_EFAILED;
    }

    return DComputeCallWithBuffer(callBuffer, replyCallBack, callBackArg);
}


static void InsertMethod(MethodInfo *methodInfo)
{
    MethodInfo *temp = g_methodHead.next;
    MethodInfo *last;

    if (temp == NULL) {
        g_methodHead.next = methodInfo;
        return;
    }

    while (temp) {
        if (temp->serviceInfo.functionID == methodInfo->serviceInfo.functionID) {
            temp->serviceInfo.func = methodInfo->serviceInfo.func;
            temp->serviceInfo.arg = methodInfo->serviceInfo.arg;
            free((void *)methodInfo);
            return;
        }
        last = temp;
        temp = temp->next;
    }

    last->next = methodInfo;
}

static void DestroyMethod(void)
{
    MethodInfo *temp = g_methodHead.next;
    MethodInfo *node = NULL;

    while (temp) {
        node = temp;
        temp = temp->next;
        free(node);
    }

    g_methodHead.next = NULL;
}

int32_t DComputeRegisterHandler(DComputeServiceInfo *serviceInfo)
{
    MethodInfo *methodInfo;

    if (serviceInfo == NULL || serviceInfo->name == NULL || serviceInfo->func == NULL) {
        return NSTACKX_EFAILED;
    }

    methodInfo = (MethodInfo *)calloc(1, sizeof(MethodInfo));
    if (methodInfo == NULL) {
        LOGE(TAG, "calloc failed\n");
        return NSTACKX_EFAILED;
    }

    methodInfo->serviceInfo.functionID = ComputeFunctionID(serviceInfo->name);
    methodInfo->serviceInfo.func = serviceInfo->func;
    methodInfo->serviceInfo.arg = serviceInfo->arg;
    methodInfo->next = NULL;

    InsertMethod(methodInfo);

    return 0;
}

static void MakeRequestHeader(char *buffer, RpcDataNode *node, uint32_t datalen, CompressPolicy poly)
{
    uint16_t flag = 0;
    size_t headerLen = 0;
    UrpcBaseHeader *baseheader = (UrpcBaseHeader *)buffer;
    baseheader->version = URPC_VERSION_VALUE;
    baseheader->opCode = URPC_REQ;
    baseheader->reqSeqNum = (uint32_t)node->requestId;
    baseheader->dstSessionID = 0;
    baseheader->dataLen = datalen;

    headerLen = sizeof(UrpcBaseHeader);
    UrpcRequestHeader *reqHeader = (UrpcRequestHeader *)(buffer + headerLen);
    reqHeader->functionID = node->functionId;

    headerLen = headerLen + sizeof(UrpcRequestHeader);
    if (poly == COMPRESS) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_COMPRESS;
        UrpcCompressHeader *compressHd = (UrpcCompressHeader *)(buffer + headerLen);
        compressHd->originDataLen = node->bufLen;
        compressHd->method = 0;
        headerLen = headerLen + sizeof(UrpcCompressHeader);
    }

    if (node->isResume) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY;
        UrpcConsistencyHeader *consisHd = (UrpcConsistencyHeader *)(buffer + headerLen);
        consisHd->opCode = URPC_SEM_TYPE_RESPONSE;
        consisHd->workerId = node->workerId;
        consisHd->offset = node->offset;
        consisHd->tokenId = node->tokenId;
        headerLen = headerLen + sizeof(UrpcConsistencyHeader);
    }

    if (node->dataType == URPC_DATA_TYPE_STREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_STREAM;
        UrpcStreamHeader *streamHd = (UrpcStreamHeader *)(buffer + headerLen);
        streamHd->index = node->streamIndex;
        streamHd->isLast = node->isLast;
        streamHd->isRaw = 0;
    } else if (node->dataType == URPC_DATA_TYPE_IOSTREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_FRAGMENT;
        UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(buffer + headerLen);
        fragHd->index = node->streamIndex;
        fragHd->isLast = node->isLast;
        fragHd->totalSize = node->totalSize;
        fragHd->offset = node->offset;
    } else {
    }

    baseheader->flag = flag;
}

#ifndef BUILD_WITH_UNITRANS
static int32_t SendDoneListAdd(int32_t serviceId, int32_t msgId, uint32_t length)
{
    int32_t ret;
    RpcTimeNode *timeNode = NULL;

    if (msgId <= 0) {
        return NSTACKX_EFAILED;
    }

    timeNode = calloc(1, sizeof(RpcTimeNode));
    if (timeNode == NULL) {
        return NSTACKX_EFAILED;
    }

    (void)GetTimeOfDay(&timeNode->sendTime, NULL);
    timeNode->msgId = (uint32_t)msgId;
    timeNode->length = length;

    RpcDataList *dataList = GetDataListByServiceId(serviceId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed", serviceId);
        free(timeNode);
        return NSTACKX_EFAILED;
    }

    ret = MutexListAddNode(&dataList->sendDoneList, &timeNode->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "recv list add node fail");
        free(timeNode);
        return ret;
    }

    return ret;
}
#endif

static int32_t SendRequestNodeData(RpcDataNode *node)
{
    uint32_t dataLen = node->bufLen;
    CompressPolicy policy = GetCompressPolicy(dataLen);
    uint32_t headLen = (uint32_t)(sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader));
    if (policy != ORIGINAL) {
        if (dataLen != 0) {
            dataLen = AdaptiveCompressBound(dataLen);
            if (dataLen == 0) {
                LOGE(TAG, "compressBound fail");
                return NSTACKX_EFAILED;
            }
        }
    }

    uint32_t length = headLen + dataLen;

    char *sendData = (char *)calloc(1, length);
    if (sendData == NULL) {
        LOGE(TAG, "calloc fail");
        return NSTACKX_EFAILED;
    }

    uint32_t *temp = (uint32_t *)(sendData + headLen);
    if (dataLen != 0) {
        if (policy == ORIGINAL) {
            if (memcpy_s((void *)temp, dataLen, node->buffer, dataLen) != NSTACKX_EOK) {
                LOGE(TAG, "memcpy_s failed");
                free(sendData);
                return NSTACKX_EFAILED;
            }
        } else {
            int32_t compressLen = AdaptiveCompress((char *)node->buffer, (char *)temp, node->bufLen);
            if (compressLen <= 0) {
                LOGE(TAG, "compress failed");
                free(sendData);
                return NSTACKX_EFAILED;
            }
            dataLen = (uint32_t)compressLen;
            length = headLen + dataLen;
        }
    }
    MakeRequestHeader(sendData, node, dataLen, policy);

    UrpcAdapterSendInfo info = {
        .sessionId = node->serviceId,
        .requestId = node->requestId,
        .index = node->streamIndex,
        .data = sendData,
        .len = length,
        .fin = (node->isLast == 0) ? 0 : 1,
        .originDataLen = node->bufLen,
        .priority = node->priority
     };

    int32_t msgId = g_transInterface.Send(&info);
    /* do not check msgId for file retransmission, just print */
    if (msgId == URPC_TRANS_ERROR_CODE_SUCCESS) {
        LOGD(TAG, "sessionId %u send requestId %d index %u dataLen %u origin dataLen %u totalSize %u "
            "resume %u offset %u type %u msgId %d fin %d.",
            node->serviceId, node->requestId, node->streamIndex, dataLen, info.originDataLen,
            node->totalSize, node->isResume, node->offset, node->dataType, msgId, info.fin);
    } else if (msgId != URPC_TRANS_ERROR_CODE_EAGAIN) {
        LOGE(TAG, "sessionId %u send requestId %d index %u dataLen %u origin dataLen %u totalSize %u "
            "resume %u offset %u type %u msgId %d fin %d.",
            node->serviceId, node->requestId, node->streamIndex, dataLen, info.originDataLen,
            node->totalSize, node->isResume, node->offset, node->dataType, msgId, info.fin);
    }

#ifndef BUILD_WITH_UNITRANS
    if (msgId > 0) {
        (void)SendDoneListAdd(node->serviceId, msgId, length);
    }
#endif
    free(sendData);
    return msgId;
}

#ifndef BUILD_WITH_UNITRANS
/* just send a rpc data frame to detect rtt */
static int32_t SendRttNodeData(int32_t serviceId, uint32_t length)
{
    int32_t ret = URPC_TRANS_ERROR_CODE_EAGAIN;
    UrpcBaseHeader *header;
    uint32_t bufLen = (uint32_t)sizeof(UrpcBaseHeader) + length;
    char *sendData = (char *)calloc(1, bufLen);
    if (sendData == NULL) {
        return NSTACKX_EFAILED;
    }

    header = (UrpcBaseHeader *)sendData;
    header->opCode = URPC_MEASUREMENT_REQ;
    header->dataLen = length;

    UrpcAdapterSendInfo info = {
        .sessionId = serviceId,
        .fin = 0,
        .data = (void *)sendData,
        .len = (uint32_t)bufLen,
    };
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
        ret = g_transInterface.Send(&info);
    }
    LOGI(TAG, "send request success with size %u ret %d.", bufLen, ret);

    if (ret > 0) {
        (void)SendDoneListAdd(serviceId, ret, length);
    }
    free(sendData);
    return NSTACKX_EOK;
}
#endif

int32_t SendResponseData(UrpcCallBuffer *callBuffer)
{
    if (callBuffer == NULL) {
        return NSTACKX_EFAILED;
    }

    uint32_t length = callBuffer->len;
    uint8_t *buffer = (uint8_t *)(callBuffer->buffer);

    if (buffer == NULL || length == 0) {
        return NSTACKX_EOK;
    }

    CompressPolicy policy = GetCompressPolicy(length);
    size_t headerLen = sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader);
    uint32_t dataLen = length;
    size_t offset = sizeof(UrpcBaseHeader);
    uint16_t flag = 0;

    if (policy == COMPRESS) {
        dataLen = AdaptiveCompressBound(length);
        if (dataLen == 0) {
            LOGE(TAG, "compressBound fail");
            return NSTACKX_EFAILED;
        }
        flag |= URPC_PROTO_FLAG_EXT_HDR_COMPRESS;
    }

    char *sendData = (char *)calloc(1, headerLen + dataLen);
    if (sendData == NULL) {
        return NSTACKX_EFAILED;
    }
    char *temp = sendData + headerLen;
    if (policy == ORIGINAL) {
        if (memcpy_s((void *)temp, dataLen, buffer, length) != 0) {
            LOGE(TAG, "memcpy_s failed");
            free(sendData);
            return NSTACKX_EFAILED;
        }
    } else {
        int32_t compressLen = AdaptiveCompress((char *)buffer, temp, length);
        if (compressLen <= 0) {
            LOGE(TAG, "compress failed");
            free(sendData);
            return NSTACKX_EFAILED;
        }
        dataLen = (uint32_t)compressLen;
        UrpcCompressHeader *comHd = (UrpcCompressHeader *)(sendData + offset);
        comHd->method = 0;
        comHd->originDataLen = length;
        offset = offset + sizeof(UrpcCompressHeader);
    }

    if (callBuffer->dataType == URPC_DATA_TYPE_STREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_STREAM;
        UrpcStreamHeader *streamHd = (UrpcStreamHeader *)(sendData + offset);
        streamHd->index = callBuffer->streamIndex;
        streamHd->isLast = 0;
        streamHd->isRaw = 0;
    } else if (callBuffer->dataType == URPC_DATA_TYPE_IOSTREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_FRAGMENT;
        UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(sendData + offset);
        fragHd->index = callBuffer->streamIndex;
        fragHd->isLast = 0;
        fragHd->totalSize = callBuffer->totalSize;
        fragHd->offset = callBuffer->offset;
    } else {
    }

    UrpcBaseHeader *header = (UrpcBaseHeader *)sendData;
    header->opCode = URPC_RESP;
    header->version = 0;
    header->reqSeqNum = (uint32_t)callBuffer->requestId;
    header->dataLen = dataLen;
    header->flag = flag;

    UrpcAdapterSendInfo info = {
        .sessionId = callBuffer->serviceId,
        .requestId = callBuffer->requestId,
        .index = callBuffer->streamIndex,
        .fin = 0,
        .data = (void *)sendData,
        .len = dataLen + (uint32_t)headerLen
    };
    int32_t ret = URPC_TRANS_ERROR_CODE_EAGAIN;
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
        ret = g_transInterface.Send(&info);
    }
    LOGI(TAG, "sessionId %d send reply success with size %u msgId %d dataType %u index %u total size %u offset %u.",
        callBuffer->serviceId, dataLen, ret, callBuffer->dataType, callBuffer->streamIndex, callBuffer->totalSize,
        callBuffer->offset);

    free(sendData);
    return NSTACKX_EOK;
}

int32_t UrpcSendResponseFinish(UrpcCallBuffer *callBuffer)
{
    size_t headerLen = (uint32_t)(sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader));
    uint32_t offset = (uint32_t)sizeof(UrpcBaseHeader);
    uint16_t flag = 0;

    char *sendData = (char *)calloc(1, headerLen);
    if (sendData == NULL) {
        return NSTACKX_EFAILED;
    }

    if (callBuffer->dataType == URPC_DATA_TYPE_STREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_STREAM;
        UrpcStreamHeader *streamHd = (UrpcStreamHeader *)(sendData + offset);
        streamHd->index = callBuffer->streamIndex;
        streamHd->isLast = 1;
        streamHd->isRaw = 0;
    } else if (callBuffer->dataType == URPC_DATA_TYPE_IOSTREAM) {
        flag |= URPC_PROTO_FLAG_EXT_HDR_FRAGMENT;
        UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(sendData + offset);
        fragHd->index = callBuffer->streamIndex;
        fragHd->isLast = 1;
        fragHd->totalSize = callBuffer->totalSize;
        fragHd->offset = callBuffer->offset;
    } else {
    }

    UrpcBaseHeader *header = (UrpcBaseHeader *)sendData;
    header->opCode = URPC_RESP;
    header->version = 0;
    header->reqSeqNum = (uint32_t)callBuffer->requestId;
    header->dataLen = 0;
    header->flag = flag;

    UrpcAdapterSendInfo info = {
        .sessionId = callBuffer->serviceId,
        .requestId = callBuffer->requestId,
        .index = callBuffer->streamIndex,
        .fin = 0,
        .data = (void *)sendData,
        .len = (uint32_t)headerLen
    };
    int32_t ret = URPC_TRANS_ERROR_CODE_EAGAIN;
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
        ret = g_transInterface.Send(&info);
    }
    LOGI(TAG, "send finish response success msgId %d dataType %u index %u total size %u offset %u.",
        ret, callBuffer->dataType, callBuffer->streamIndex, callBuffer->totalSize, callBuffer->offset);

    free(sendData);
    return NSTACKX_EOK;
}

static bool IsSelectRemote(uint32_t funID, uint32_t length)
{
    int32_t i;
    MethodInfo *temp = g_methodHead.next;
    uint8_t find = 0;

    if (g_enableAnyCall == 0) {
        return true;
    }

    for (i = 0; i < LENGTH_RANGE_NUM; i++) {
        if (length >= g_rpcRtt[i].startLen && length < g_rpcRtt[i].endLen) {
            break;
        }
    }
    if (i == LENGTH_RANGE_NUM) {
        LOGE(TAG, "invalid length %u.", length);
        return false;
    }

    LOGI(TAG, "average rtt is %u g_standardRtt is %u.", g_rpcRtt[i].averageRtt, g_standardRtt[i]);
    if (g_rpcRtt[i].averageRtt < g_standardRtt[i]) {
        return true;
    }

    while (temp) {
        if (temp->serviceInfo.functionID == funID) {
            find = 1;
            break;
        }
        temp = temp->next;
    }

    if (find == 0) {
        return true;
    }

    return false;
}

static void ExcuteService(RpcDataNode *node, bool isRemote)
{
    int32_t ret = NSTACKX_EOK;
    MethodInfo *temp = g_methodHead.next;
    UrpcInParam inParam;
    UrpcOutParam outParam;
    UrpcCallBuffer callBuffer;

    while (temp) {
        if (temp->serviceInfo.functionID == node->functionId) {
            LOGI(TAG, "excute service %u.", temp->serviceInfo.functionID);
            inParam.serviceId = node->serviceId;
            inParam.requestId = node->requestId;
            inParam.buffer = node->buffer;
            inParam.length = node->bufLen;

            outParam.length = 0;
            outParam.buffer = NULL;
            temp->serviceInfo.func(&inParam, &outParam, temp->serviceInfo.arg);
            if (memset_s(&callBuffer, sizeof(UrpcCallBuffer), 0, sizeof(UrpcCallBuffer)) != 0) {
                LOGE(TAG, "memse_s failed");
            }
            if (isRemote) {
                callBuffer.serviceId = node->serviceId;
                callBuffer.requestId = node->requestId;
                callBuffer.buffer = outParam.buffer;
                callBuffer.dataType = URPC_DATA_TYPE_COMMON;
                callBuffer.len = outParam.length;
                callBuffer.streamIndex = 0;
                callBuffer.totalSize = 0;
                callBuffer.offset = 0;
                ret = SendResponseData(&callBuffer);
            }
            if (outParam.buffer != NULL) {
                free(outParam.buffer);
            }
            break;
        }
        temp = temp->next;
    }

    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "send reply failed");
    }
}

static void UrpcDestroyStreamList(void)
{
    DestroyRequestIdMutexList(&g_urpcStreamList.sendRequestIdList);
    DestroyMutexList(&g_urpcStreamList.responseStreamList, 1);
    DestroyMutexList(&g_urpcStreamList.requestStreamList, 1);
}

static int32_t UrpctickSendNode(RpcDataList *dataList, RpcDataNode *node)
{
    bool isRemote;
    int32_t ret = NSTACKX_EOK;
    int32_t result;

    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    isRemote = IsSelectRemote(node->functionId, node->bufLen);
    if (g_enableAnyCall) {
        LOGI(TAG, "select remote value %d.", isRemote);
    }
    if (isRemote) {
        ret = SendRequestNodeData(node);
        if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            result = MutexListAddNode(&dataList->sendBlockList, &node->list, 1);
            if (result != NSTACKX_EOK) {
                LOGE(TAG, "send list add node fail");
                FreeDataNode(node);
                return NSTACKX_EFAILED;
            }
        } else {
            FreeDataNode(node);
        }
    } else {
        ExcuteService(node, false);
#ifndef BUILD_WITH_UNITRANS
        ret = SendRttNodeData(node->serviceId, node->bufLen);
#endif
        FreeDataNode(node);
    }

    return ret;
}

static RpcDataNode *UrpcGetSendNode(RpcDataList *dataList, int32_t requestId)
{
    bool isFind = false;
    RpcDataNode *dataNode = NULL;
    if (dataList == NULL) {
        return NULL;
    }

    if (PthreadMutexLock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NULL;
    }

    List *head = &dataList->sendBlockList.head;
    List *temp = head->next;

    while (temp != head) {
        dataNode = (RpcDataNode *)(void *)temp;
        if (dataNode->requestId == requestId) {
            ListRemoveNode(&dataNode->list);
            dataList->sendBlockList.size--;
            isFind = true;
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }

    if (isFind == false) {
        return NULL;
    }

    return dataNode;
}

int32_t DComputeTickCalls(int32_t sessionId, int32_t requestId)
{
    int32_t ret;
    RpcDataNode *node;
    RpcDataList *dataList = GetDataListByServiceId(sessionId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed.", sessionId);
        return NSTACKX_EFAILED;
    }

    for (;;) {
        node = UrpcGetSendNode(dataList, requestId);
        if (node == NULL) {
            break;
        }
        ret = UrpctickSendNode(dataList, node);
        if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            return ret;
        }
    }

    return NSTACKX_EOK;
}

void UrpcRemoveDataNode(int32_t sessionId, int32_t requestId)
{
    RpcDataNode *node;
    RpcDataList *dataList = GetDataListByServiceId(sessionId);
    if (dataList == NULL) {
        LOGE(TAG, "get data list failed, sessionId %d", sessionId);
        return;
    }

    if (PthreadMutexLock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex lock failed");
        return;
    }

    List *head = &dataList->sendBlockList.head;
    List *temp = head->next;
    while (temp != head) {
        node = (RpcDataNode *)(void *)temp;
        if (node->requestId == requestId) {
            ListRemoveNode(&node->list);
            dataList->sendBlockList.size--;
            FreeDataNode(node);
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&dataList->sendBlockList.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
    }
}

static int32_t UrpcSpliceOneRawData(MutexList *mutexList, UrpcRawData *rawData, RpcDataNode *node)
{
    int32_t ret;
    RpcDataNode *newNode;

    LOGI(TAG, "sessionId %d requestId %d recv raw length %u.", node->serviceId, node->requestId, rawData->totalSize);

    newNode = AllocRpcDataNode(0);
    if (newNode == NULL) {
        return NSTACKX_ENOMEM;
    }

    newNode->serviceId = node->serviceId;
    newNode->requestId = node->requestId;
    newNode->functionId = node->functionId;
    newNode->dataType = URPC_DATA_TYPE_IOSTREAM;
    newNode->buffer = rawData->buffer;
    newNode->bufLen = rawData->totalSize;
    rawData->buffer = NULL;

    ret = MutexListAddNode(mutexList, &newNode->list, 0);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "add data to list failed");
        FreeDataNode(newNode);
    }

    UrpcResetRawData(rawData);

    return NSTACKX_EOK;
}

static int32_t UrpcSpliceRawDataByReq(MutexList *mutexList, UrpcRawData *rawData, RpcDataNode *node)
{
    int32_t ret;
    RpcDataNode *tempNode;

    LOGI(TAG, "sessionId %d requestId %d recv raw length %u.", node->serviceId, node->requestId, rawData->totalSize);

    tempNode = AllocRpcDataNode(0);
    if (tempNode == NULL) {
        return NSTACKX_ENOMEM;
    }

    tempNode->serviceId = node->serviceId;
    tempNode->requestId = node->requestId;
    tempNode->functionId = node->functionId;
    tempNode->dataType = URPC_DATA_TYPE_IOSTREAM;
    tempNode->bufLen = rawData->totalSize;
    tempNode->buffer = rawData->buffer;
    rawData->buffer = NULL;

    /* check callback, callback execute first */
    ReplyCallbackNode *callbackNode ;
    ret = ReplyCallbackListFind(&g_replyCallbackListHead, &callbackNode, node->requestId);
    if (ret == NSTACKX_EOK) {
        ret = callbackNode->callBack(tempNode->buffer, tempNode->bufLen, callbackNode->arg, node->requestId,
            URPC_RETURN_SUCCESS);
        if (ret != NSTACKX_EOK) {
            LOGI(TAG, "callBack execute failed");
        }
        UrpcClearProgressStat(node->requestId);
        UrpcDeleteNotifyCbByRequestId(node->requestId);

        FreeDataNode(tempNode);
        free(callbackNode);
    } else if (UrpcGetRequestIdNode(node->requestId) != NULL) {
        ret = MutexListAddNode(mutexList, &tempNode->list, 0);
        if (ret != NSTACKX_EOK) {
            LOGE(TAG, "add data to list failed");
            FreeDataNode(tempNode);
        }

        UrpcSempostRequestId(node->requestId, URPC_RETURN_SUCCESS, 0);
    } else {
        FreeDataNode(tempNode);
    }

    UrpcResetRawData(rawData);

    return NSTACKX_EOK;
}


int32_t DComputeTickHandlers(void)
{
    uint8_t isEmpty;
    RpcDataNode *node;
    RpcDataList *dataListHead = GetDataListHead();
    if (dataListHead == NULL) {
        LOGE(TAG, "get data list head failed");
        return NSTACKX_EINVAL;
    }

    if (IsThreadPoolStart()) {
        return NSTACKX_EOK;
    }

    RpcDataList *temp = dataListHead->next;
    while (temp) {
        if (temp->recvBlockList.size == 0) {
            temp = temp->next;
            continue;
        }
        if (SwapRecvBlockListHead(&temp->recvBlockList, &isEmpty, &temp->innerRecvBlockHead) != NSTACKX_EOK) {
            LOGE(TAG, "Swap receive block list head error:transId");
            return NSTACKX_EINVAL;
        }

        if (isEmpty == true) {
            temp = temp->next;
            continue;
        }

        while (!ListIsEmpty(&temp->innerRecvBlockHead)) {
            node = (RpcDataNode *)ListPopFront(&temp->innerRecvBlockHead);
            if (node == NULL) {
                LOGE(TAG, "get a null node");
                continue;
            }

            LOGI(TAG, "find nodeid %d.", node->serviceId);
            ExcuteService(node, true);

            FreeDataNode(node);
            node = NULL;
        }
        temp = temp->next;
    }

    return NSTACKX_EOK;
}

static int32_t UrpcInitRecvBuffer(void)
{
    g_urpcProgressLock.status = 0;
    if (PthreadMutexInit(&g_urpcProgressLock.mutexLock, NULL) != 0) {
        LOGE(TAG, "PthreadMutexInit error");
        return NSTACKX_EFAILED;
    }
    g_urpcProgressLock.status = 1;

    if (memset_s(g_urpcProgressData, sizeof(g_urpcProgressData), 0, sizeof(g_urpcProgressData)) != 0) {
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t UrpcInitRawDataList(void)
{
    int32_t index;
    UrpcRawData *temp = NULL;
    g_recvRawData = (UrpcRawData *)calloc(URPC_RECV_BUFFER_NUMBER, sizeof(UrpcRawData));
    if (g_recvRawData == NULL) {
        return NSTACKX_EFAILED;
    }

    for (index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        temp = &g_recvRawData[index];
        temp->isUsed = 0;
        temp->requestId = -1;
    }

    return NSTACKX_EOK;
}

static void UrpcDeInitRawDataList(void)
{
    UrpcRawData *temp = NULL;
    for (int32_t index = 0; index < URPC_RECV_BUFFER_NUMBER; index++) {
        temp = &g_recvRawData[index];
        if (temp->buffer != NULL) {
            free(temp->buffer);
            temp->buffer = NULL;
        }
    }
    free(g_recvRawData);
    g_recvRawData = NULL;
}

static int32_t RpcClientOnConnected(int32_t sessionId, int32_t result)
{
    (void)AddDataList(sessionId);
    if (g_clientConnCallBack.onConnected) {
        (void)g_clientConnCallBack.onConnected(sessionId, result, g_clientConnCallBack.arg);
    }

    if (g_urpcRetransSwitch != 0 && g_urpcNeedRetrans == 1) {
        UrpcSempostAllRequestId(URPC_RETURN_RETRANS_REQ);
        g_urpcNeedRetrans = 0;
    }

    if (g_urpcSessionId != -1) {
        CleanDataList(g_urpcSessionId);
    }
    g_urpcSessionId = sessionId;

    return NSTACKX_EOK;
}

static int32_t RpcClientOnDisconnected(int32_t sessionId, int32_t errorCode)
{
    g_urpcNeedRetrans = 1;
    UrpcClearProgressDataBySessionId(sessionId);
    if (g_clientConnCallBack.onDisconnected) {
        return g_clientConnCallBack.onDisconnected(sessionId, errorCode, g_clientConnCallBack.arg);
    }

    return NSTACKX_EOK;
}

static int32_t RpcServerOnConnected(int32_t sessionId, int32_t result)
{
    (void)AddDataList(sessionId);
    if (g_serverConnCallBack.onConnected) {
        (void)g_serverConnCallBack.onConnected(sessionId, result, g_serverConnCallBack.arg);
    }

    return NSTACKX_EOK;
}

static int32_t RpcServerOnDisconnected(int32_t sessionId, int32_t errorCode)
{
    UrpcClearProgressDataBySessionId(sessionId);
    if (g_serverConnCallBack.onDisconnected) {
        return g_serverConnCallBack.onDisconnected(sessionId, errorCode, g_serverConnCallBack.arg);
    }

    return NSTACKX_EOK;
}

static int32_t InvokeCallback(int32_t requestId, uint8_t *buffer, uint32_t len)
{
    int32_t ret;
    ReplyCallbackNode *node ;

    ret = ReplyCallbackListFind(&g_replyCallbackListHead, &node, requestId);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (node->callBack != NULL) {
        LOGI(TAG, "requestId %d start to excute callBack.", requestId);
        ret = node->callBack(buffer, len, node->arg, requestId, URPC_RETURN_SUCCESS);
        LOGI(TAG, "requestId %d end to excute callBack.", requestId);
        UrpcClearProgressStat(requestId);
        UrpcDeleteNotifyCbByRequestId(requestId);
    } else {
        LOGI(TAG, "callBack function is null");
    }

    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "callback function running failed");
        free(node);
        return NSTACKX_EFAILED;
    }
    
    free(node);
    return NSTACKX_EOK;
}

static void ResolveStreamHeader(RpcDataNode *node, const char *data, size_t offset)
{
    UrpcBaseHeader *header = (UrpcBaseHeader *)data;

    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_STREAM) {
        UrpcStreamHeader *streamHd = (UrpcStreamHeader *)(data + offset);
        node->isRaw = streamHd->isRaw;
        node->dataType = URPC_DATA_TYPE_STREAM;
        if (streamHd->isLast) {
            node->isLast = 1;
        }
        node->streamIndex = streamHd->index;
    } else if (header->flag & URPC_PROTO_FLAG_EXT_HDR_FRAGMENT) {
        UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(data + offset);
        node->streamIndex = fragHd->index;
        node->isLast = fragHd->isLast;
        node->totalSize = fragHd->totalSize;
        node->offset = fragHd->offset;
        node->isRaw = 1;
        node->dataType = URPC_DATA_TYPE_IOSTREAM;
    } else {
        node->dataType = URPC_DATA_TYPE_COMMON;
    }

    LOGD(TAG, "receive response raw %u dataType %u requestId %d index %u total size %u offset %u last %u.",
        node->isRaw, node->dataType, node->requestId, node->streamIndex, node->totalSize, node->offset, node->isLast);
}

static int32_t ResolveResponseFragData(RpcDataNode *node, uint8_t *buffer, uint32_t dataLen)
{
    int32_t ret = NSTACKX_EOK;

    UrpcRawData *rawData = GetRecvRawData(node->requestId, node->totalSize);
    if (rawData == NULL) {
        return NSTACKX_EFAILED;
    }
    if (node->bufLen != 0) {
        if (rawData->totalSize != node->totalSize) {
            LOGE(TAG, "requestId %u totalSize error, first totalSize %u frag totalSize %u",
                node->requestId, rawData->totalSize, node->totalSize);
            return NSTACKX_EFAILED;
        }
        if (memcpy_s(rawData->buffer + node->offset, rawData->totalSize - node->offset,
            buffer, dataLen) != NSTACKX_EOK) {
            LOGE(TAG, "memcpy_s error");
            return NSTACKX_EFAILED;
        }
    }
    if (!IsSliceRepeated(rawData, node->streamIndex)) {
        rawData->usedSize = rawData->usedSize + node->bufLen;
        UrpcUpdateRecvProgressData(node);
    }
    if (node->isLast) {
        rawData->isDone = 1;
    }

    if (IsRawDataRecvCompletely(rawData)) {
        ret = UrpcSpliceRawDataByReq(&g_urpcStreamList.responseStreamList, rawData, node);
    }

    return ret;
}

static int32_t ResolveResponseCompleteData(RpcDataNode *node, uint8_t *buffer, uint32_t dataLen)
{
    int32_t ret = NSTACKX_EOK;
    int32_t requestId = node->requestId;

    ReplyCallbackNode *callbackNode;
    ret = ReplyCallbackListFind(&g_replyCallbackListHead, &callbackNode, requestId);
    if (ret == NSTACKX_EOK) {
        ret = UrpcDeleteRequestIdNode(requestId);
        if (ret != NSTACKX_EOK) {
            LOGE(TAG, "delete requestId %d in sendRequestIdList error", requestId);
        }
        ret = callbackNode->callBack(buffer, node->bufLen, callbackNode->arg,
            requestId, URPC_RETURN_SUCCESS);
        if (ret != NSTACKX_EOK) {
            LOGI(TAG, "callBack execute failed");
        }

        free(callbackNode);
        FreeDataNode(node);
        return NSTACKX_EOK;
    } else {
        if (dataLen != 0) {
            if (memcpy_s(node->buffer, node->bufLen, buffer, dataLen) != NSTACKX_EOK) {
                LOGE(TAG, "memcpy_s error");
                return NSTACKX_EFAILED;
            }
        }
        ret = MutexListAddNode(&g_urpcStreamList.responseStreamList, &node->list, 0);
        if (ret != NSTACKX_EOK) {
            LOGE(TAG, "add response stream list error");
            return NSTACKX_EFAILED;
        }

        UrpcSempostRequestId(requestId, URPC_RETURN_SUCCESS, 1);
    }

    return ret;
}

static int32_t ResolveResponseStreamData(int32_t serviceId, const char *data,
    uint8_t *buffer, uint32_t dataLen)
{
    int32_t ret = NSTACKX_EOK;
    size_t offset = 0;
    UrpcBaseHeader *header = (UrpcBaseHeader *)data;
    int32_t requestId = (int32_t)header->reqSeqNum;
    RpcDataNode *node = AllocRpcDataNode(dataLen);
    if (node == NULL) {
        return NSTACKX_ENOMEM;
    }
    node->serviceId = serviceId;
    node->requestId = requestId;
    offset = sizeof(UrpcBaseHeader);
    if ((header->flag & URPC_PROTO_FLAG_EXT_HDR_COMPRESS)) {
        offset = offset + sizeof(UrpcCompressHeader);
    }
    ResolveStreamHeader(node, data, offset);

    if (node->isRaw == 1) {
        if (node->offset + dataLen > node->totalSize ||
            node->offset > URPC_MESSAGE_TOTAL_MAX_LEN - dataLen) {
            LOGE(TAG, "requestId %u offset error, totalSize %u offset %u datalen %u",
                header->reqSeqNum, node->totalSize, node->offset, dataLen);
            ret = NSTACKX_EFAILED;
        } else {
            ret = ResolveResponseFragData(node, buffer, dataLen);
        }
        FreeDataNode(node);
    } else {
        ret = ResolveResponseCompleteData(node, buffer, dataLen);
        if (ret != NSTACKX_EOK) {
            FreeDataNode(node);
        }
    }

    return ret;
}

static int32_t ResolveResponseData(int32_t serviceId, const void *data, uint8_t *buffer,
    uint32_t dataLen)
{
    int32_t ret;
    char *temp = (char *)data;
    UrpcBaseHeader *header = (UrpcBaseHeader *)temp;

    RpcRequestIdNode *node = UrpcGetRequestIdNode((int32_t)header->reqSeqNum);
    if (((header->flag & URPC_PROTO_FLAG_EXT_HDR_STREAM) == 0 ||
        (header->flag & URPC_PROTO_FLAG_EXT_HDR_FRAGMENT) == 0) &&
        (node == NULL)) {
        LOGI(TAG, "requestId %u resolve common response data.", header->reqSeqNum);
        ret = InvokeCallback((int32_t)header->reqSeqNum, buffer, dataLen);
        if (ret != NSTACKX_EOK) {
            LOGE(TAG, "requestId %u invoke callback failed.", header->reqSeqNum);
            return NSTACKX_EFAILED;
        }
    } else {
        ret = ResolveResponseStreamData(serviceId, temp, buffer, dataLen);
        if (ret != NSTACKX_EOK) {
            LOGE(TAG, "resolve response stream data failed");
            return ret;
        }
    }

    return NSTACKX_EOK;
}

static void ProcessContinuousResponse(int32_t requestId, UrpcBaseHeader *baseHeader)
{
    bool isFind = false;
    RpcRequestIdNode *node = NULL;
    UrpcConsistencyHeader *header = (UrpcConsistencyHeader *)((char *)baseHeader + sizeof(UrpcBaseHeader));
    uint32_t opCode = header->opCode;
    uint32_t errCode = header->errcode;

    LOGI(TAG, "opCode %u errCode %u.", opCode, errCode);

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;
    while (temp != head) {
        node = (RpcRequestIdNode *)temp;
        if (node->requestId == requestId) {
            isFind = true;
            break;
        }
        temp = temp->next;
    }

    if (isFind) {
        int32_t status = (errCode != 0) ? URPC_RETURN_CONTINUOUS_ERROR : 0;
        LOGI(TAG, "sem post requestId %d opCode %u errCode %u.", node->requestId, opCode, errCode);

        if (opCode == URPC_SEM_TYPE_WORKERID) {
            node->workerId = header->workerId;
            node->tokenId = header->tokenId;
            node->status = status;
            SemPost(&(node->sem[URPC_SEM_TYPE_WORKERID]));
        } else if (opCode == URPC_SEM_TYPE_OFFSET) {
            node->offset = header->offset;
            node->status = status;
            SemPost(&(node->sem[URPC_SEM_TYPE_OFFSET]));
        } else {
            LOGI(TAG, "unknown type %u", opCode);
        }
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
        return;
    }

    return;
}

static int32_t ConvertErrCode(int32_t errCode)
{
    int32_t err;
    switch (errCode) {
        case URPC_SERVER_LIMIT_REQ:
            err = URPC_RETURN_LIMIT_REQ_NUMBER;
            break;
        case URPC_SERVER_LIMIT_FLOW_SIZE:
            err = URPC_RETURN_LIMIT_REQ_SIZE;
            break;
        case URPC_SERVER_BAD_REQUEST:
            err = URPC_RETURN_GATEWAY_BAD_REQUEST;
            break;
        case URPC_SERVER_BAD_GATEWAY:
            err = URPC_RETURN_GATEWAY_ERROR;
            break;
        case URPC_SERVER_BAD_UPSTREAM:
            err = URPC_RETURN_STREAM_ERROR;
            break;
        case URPC_SERVER_UPSTREAM_TIMEOUT:
            err = URPC_RETURN_STREAM_TIMEOUT;
            break;
        default:
            LOGI(TAG, "unknown errCode %u", errCode);
            err = URPC_RETURN_ERROR;
            break;
    }
    return err;
}

static bool ProcessSpecialResponse(UrpcBaseHeader *header)
{
    int32_t requestId = (int32_t)header->reqSeqNum;

    if (header->errCode != 0) {
        if (header->errCode == URPC_SERVER_CANCEL_DONE) {
            LOGI(TAG, "cancel done. requestId %u", header->reqSeqNum);
            return true;
        }

        LOGI(TAG, "process special response requestId %u errCode %u", header->reqSeqNum, header->errCode);
        int32_t status = ConvertErrCode(header->errCode);
        ReportErrorByNotify(requestId, status);

        UrpcSempostRequestId(requestId, status, 0);

        UrpcDeleteReplyCbByRequestId(requestId);

        return true;
    }

    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY) {
        ProcessContinuousResponse(requestId, header);
        return true;
    }
    return false;
}

static int32_t ProcessRpcResponse(int32_t serviceId, UrpcBaseHeader *header, const void *data)
{
    int32_t ret;
    char *temp = (char *)data;
    uint8_t *buffer = NULL;
    uint32_t headLen = (uint32_t)(sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader));
    CompressPolicy policy = ORIGINAL;
    uint32_t dataLen = header->dataLen;
    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_COMPRESS) {
        policy = COMPRESS;
        UrpcCompressHeader *comHeader = (UrpcCompressHeader *)(temp + sizeof(UrpcBaseHeader));
        dataLen = comHeader->originDataLen;
    }

    if (ProcessSpecialResponse(header)) {
        return NSTACKX_EOK;
    }

    if (dataLen != 0) {
        buffer = (uint8_t *)calloc(1, dataLen);
        if (buffer == NULL) {
            return NSTACKX_EFAILED;
        }
        temp = temp + headLen;

        if (policy == ORIGINAL) {
            if (memcpy_s(buffer, dataLen, temp, dataLen) != NSTACKX_EOK) {
                free(buffer);
                return NSTACKX_EFAILED;
            }
        } else { /* DECOMPRESS */
            if (AdaptiveDecompress(temp, (char *)buffer, header->dataLen, dataLen) != (int32_t)dataLen) {
                LOGE(TAG, "decompressed data size not equals to original");
                free(buffer);
                return NSTACKX_EFAILED;
            }
        }
    }
    LOGD(TAG, "receive response policy %u headLen %u requestId %u bufferSize %u", policy,
        headLen, header->reqSeqNum, header->dataLen);

    ret = ResolveResponseData(serviceId, data, buffer, dataLen);
    if (ret != NSTACKX_EOK) {
        if (buffer != NULL) {
            free(buffer);
        }
        LOGE(TAG, "resolve response data failed");
        return NSTACKX_EFAILED;
    }

    if (buffer != NULL) {
        free(buffer);
    }
    return NSTACKX_EOK;
}

static void SetWorkThreadName(uint32_t index)
{
    char name[MAX_THREAD_NAME_LEN] = {0};

    LOGI(TAG, "create work thread%u.", index);
    if (sprintf_s(name, sizeof(name), "%s%u", "work_thread_", index) < 0) {
        LOGE(TAG, "sprintf work thead name failed");
        return;
    }

    SetThreadName(name);
}

static int32_t DcpDoWork(RpcDataList *temp, uint32_t index)
{
    int32_t ret;
    RpcDataNode *node;
    List *curFront = NULL;
    uint8_t isPoped;

    if (temp->recvBlockList.size == 0) {
        return 1;
    }

    ret = MutexListPopFront(&temp->recvBlockList, &curFront, &isPoped);
    if (ret != NSTACKX_EOK || isPoped == NSTACKX_FALSE) {
        return 1;
    }

    node = (RpcDataNode *)curFront;
    ExcuteService(node, true);
    FreeDataNode(node);

    LOGI(TAG, "work thread%u execute service done", index);

    __sync_fetch_and_sub(&g_taskCount, 1);

    return 0;
}

static void *WorkThreadFunc(void *arg)
{
    int32_t ret;
    RpcDataList *temp = NULL;
    struct timespec startTime;
    struct timespec nowTime;
    uint32_t spendTime;
    ThreadPoolContext *context = GetThreadPoolContext();
    uint32_t timeOut = context->timeOut;
    ThreadArgs *paras = (ThreadArgs *)arg;
    uint32_t index = paras->index;
    uint32_t isCore = paras->isCore;
    free(arg);

    SetWorkThreadName(index);

    RpcDataList *dataListHead = GetDataListHead();
    if (dataListHead == NULL) {
        LOGE(TAG, "get data list head failed");
        return NULL;
    }

    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    while (g_keepRun) {
        temp = dataListHead->next;
        while (temp) {
            ret = DcpDoWork(temp, index);
            if (ret == 1) {
                temp = temp->next;
                continue;
            }
            ClockGetTime(CLOCK_MONOTONIC, &startTime);
            break;
        }

        if (isCore == 0) {
            ClockGetTime(CLOCK_MONOTONIC, &nowTime);
            spendTime = GetTimeDiffMs(&nowTime, &startTime);
            if (spendTime / NSTACKX_MILLI_TICKS > timeOut) {
                DestroyOneThread(index, spendTime, timeOut);
                return NULL;
            }
        }

        if (temp == NULL) {
            SemTimedWaitExcludeEintr(&g_workSem, DCP_DATA_SEMWAIT_TIMEOUT / NSTACKX_MICRO_TICKS);
        }
    }

    LOGI(TAG, "work thread%u exit.", index);

    return NULL;
}

static void ThreadResolve(void)
{
    int32_t ret;

    if (!IsThreadPoolStart()) {
        return;
    }

    __sync_fetch_and_add(&g_taskCount, 1);

    if (IsNeedNewThread(g_taskCount)) {
        ret = AddOneWorkThread(WorkThreadFunc, NULL, 0);
        if (ret != NSTACKX_EOK) {
            LOGI(TAG, "create work thread failed ret %d", ret);
        }
    } else {
        SemPost(&g_workSem);
        LOGI(TAG, "begin to sem post wordSem g_taskCount %u", g_taskCount);
    }
}

static int32_t ProcessStreamRequest(RpcDataList *dataList, RpcDataNode *node)
{
    int32_t ret = NSTACKX_EOK;

    LOGD(TAG, "stream request is raw %u last %u.", node->isRaw, node->isLast);
    if (node->isRaw == 1) {
        UrpcRawData *rawData = GetRecvRawData(node->requestId, node->totalSize);
        if (rawData == NULL) {
            return NSTACKX_EFAILED;
        }
        if (node->offset + node->bufLen > node->totalSize) {
            LOGE(TAG, "offset length %u is invalid", node->offset);
            return NSTACKX_EFAILED;
        }
        if (node->bufLen != 0) {
            if (memcpy_s(rawData->buffer + node->offset, rawData->totalSize - node->offset,
                node->buffer, node->bufLen) != NSTACKX_EOK) {
                LOGI(TAG, "memcpy_s failed");
                return NSTACKX_EFAILED;
            }
        }
        if (!IsSliceRepeated(rawData, node->streamIndex)) {
            rawData->usedSize = rawData->usedSize + node->bufLen;
        }
        if (node->isLast) {
            rawData->isDone = 1;
        }
        if (IsRawDataRecvCompletely(rawData)) {
            ret = UrpcSpliceOneRawData(&dataList->recvBlockList, rawData, node);
        }
        if (ret == NSTACKX_EOK) {
            FreeDataNode(node);
        }
    } else {
        // Callback triggered by the first stream packet, which is used to obtain requestId.
        // Other packets are placed in the list and wait for the get response.
        if (node->bufLen == 0 && node->isLast == 0) {
            ret = MutexListAddNode(&dataList->recvBlockList, &node->list, 0);
            if (ret != NSTACKX_EOK) {
                LOGI(TAG, "add recv block list failed");
                return NSTACKX_EFAILED;
            }
        } else {
            ret = MutexListAddNode(&g_urpcStreamList.requestStreamList, &node->list, 0);
            if (ret != NSTACKX_EOK) {
                LOGI(TAG, "add request stream list failed");
                return NSTACKX_EFAILED;
            }
        }
    }

    return ret;
}

static int32_t UrpcCalculateRequestOffset(int32_t requestId, uint32_t *offset)
{
    UrpcRawData *rawData = GetRecvRawData(requestId, 1);
    if (rawData == NULL) {
        return NSTACKX_EFAILED;
    }

    *offset = rawData->usedSize;
    return 0;
}

static int32_t SendContinuousRpcResponse(int32_t serviceId, uint32_t requestId, uint32_t opCode)
{
    int32_t ret;
    uint32_t errorCode = 0;
    uint32_t offset = 0;

    if (opCode == URPC_SEM_TYPE_OFFSET) {
        ret = UrpcCalculateRequestOffset((int32_t)requestId, &offset);
        if (ret != NSTACKX_EOK) {
            LOGI(TAG, "server get offset failed");
            errorCode = 1;
        }
    }

    char *sendData = (char *)calloc(1, URPC_HEADER_TOTAL_SIZE);
    if (sendData == NULL) {
        LOGE(TAG, "calloc fail");
        return NSTACKX_EFAILED;
    }

    UrpcBaseHeader *baseHeader = (UrpcBaseHeader *)sendData;
    baseHeader->opCode = URPC_RESP;
    baseHeader->version = 0;
    baseHeader->reqSeqNum = requestId;
    baseHeader->dataLen = 0;
    baseHeader->flag = URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY;

    UrpcConsistencyHeader *consisHd = (UrpcConsistencyHeader *)(sendData + sizeof(UrpcBaseHeader));
    consisHd->opCode = opCode;
    consisHd->errcode = errorCode;
    consisHd->workerId = 1;
    consisHd->offset = offset;
    consisHd->tokenId = 1;

    ret = URPC_TRANS_ERROR_CODE_EAGAIN;
    UrpcAdapterSendInfo info = {
        .sessionId = serviceId,
        .requestId = (int32_t)requestId,
        .fin = 0,
        .data = (void *)sendData,
        .len = URPC_HEADER_TOTAL_SIZE,
    };
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
        ret = g_transInterface.Send(&info);
    }
    LOGI(TAG, "send continuous response success with sessionId %u requestId %u opCode %u msgId %d.",
        serviceId, requestId, opCode, ret);

    free(sendData);

    return NSTACKX_EOK;
}

static int32_t ProcessContinuousRpcRequest(int32_t serviceId, UrpcBaseHeader *header)
{
    uint32_t opCode;

    if ((header->flag & URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY) == 0) {
        return 0;
    }

    size_t offset = sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader);
    UrpcConsistencyHeader *consisHeader = (UrpcConsistencyHeader *)((char *)header + offset);

    opCode = consisHeader->opCode;

    if (opCode == URPC_SEM_TYPE_WORKERID) {
        (void)SendContinuousRpcResponse(serviceId, header->reqSeqNum, opCode);
        return 1;
    } else if (opCode == URPC_SEM_TYPE_OFFSET) {
        (void)SendContinuousRpcResponse(serviceId, header->reqSeqNum, opCode);
        return 1;
    } else {
        return 0;
    }
}

static int32_t ProcessRpcRequest(int32_t serviceId, UrpcBaseHeader *header, const char *data)
{
    int32_t ret;
    bool isStream = false;
    RpcDataList *dataList = GetDataListByServiceId(serviceId);
    if (dataList == NULL) {
        return NSTACKX_EFAILED;
    }

    ret = ProcessContinuousRpcRequest(serviceId, header);
    if (ret) {
        LOGD(TAG, "process continue request success.");
        return 0;
    }
    UrpcRequestHeader *reqHeader = (UrpcRequestHeader*)data;
    CompressPolicy policy = ORIGINAL;
    uint32_t dataLen = header->dataLen;
    size_t headLen = sizeof(UrpcRequestHeader);
    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_COMPRESS) {
        policy = COMPRESS;
        UrpcCompressHeader *comHeader = (UrpcCompressHeader *)(data + headLen);
        dataLen = comHeader->originDataLen;
        headLen = headLen + sizeof(UrpcCompressHeader);
    }

    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY) {
        headLen = headLen + sizeof(UrpcConsistencyHeader);
    }

    RpcDataNode *node = AllocRpcDataNode(dataLen);
    if (node == NULL) {
        LOGI(TAG, "AllocRpcDataNode failed");
        return NSTACKX_ENOMEM;
    }

    if (header->flag & URPC_PROTO_FLAG_EXT_HDR_STREAM) {
        UrpcStreamHeader *streamHd = (UrpcStreamHeader *)(data + headLen);
        node->isRaw = 0;
        node->streamIndex = streamHd->index;
        node->isLast = streamHd->isLast;
        isStream = true;
    } else if (header->flag & URPC_PROTO_FLAG_EXT_HDR_FRAGMENT) {
        UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(data + headLen);
        node->streamIndex = fragHd->index;
        node->isLast = fragHd->isLast;
        node->totalSize = fragHd->totalSize;
        node->offset = fragHd->offset;
        node->isRaw = 1;
        isStream = true;
    } else {
    }

    node->serviceId = serviceId;
    node->requestId = (int32_t)header->reqSeqNum;
    node->functionId = reqHeader->functionID;

    LOGD(TAG, "sessionId %d function %u buffer size %u policy %u requestId %d isStream %d,"
        "index %u total size %u offset %u.",
        node->serviceId, node->functionId, dataLen, policy, node->requestId, isStream,
        node->streamIndex, node->totalSize, node->offset);
    const char *payload = data + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader);
    if (dataLen != 0) {
        if (policy == ORIGINAL) {
            if (memcpy_s(node->buffer, dataLen, payload, dataLen) != NSTACKX_EOK) {
                FreeDataNode(node);
                return NSTACKX_EFAILED;
            }
        } else { /* DECOMPRESS */
            ret = AdaptiveDecompress(payload, (char *)node->buffer, header->dataLen, dataLen);
            if (ret != (int32_t)dataLen) {
                LOGE(TAG, "decompressed data size :%d not equals to original:%d", ret, dataLen);
                FreeDataNode(node);
                return NSTACKX_EFAILED;
            }
        }
    }

    if (isStream) {
        ret = ProcessStreamRequest(dataList, node);
        if (ret != NSTACKX_EOK) {
            FreeDataNode(node);
            return ret;
        }
        return ret;
    }

    ret = MutexListAddNode(&dataList->recvBlockList, &node->list, 0);
    if (ret != NSTACKX_EOK) {
        FreeDataNode(node);
        return ret;
    }
    ThreadResolve();

    return ret;
}

static uint32_t RpcGetHeaderLen()
{
    size_t headLen = sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader);

    return (uint32_t)headLen;
}

static int32_t RpcMessageBoundary(const void *data, uint32_t len)
{
    UrpcBaseHeader *header = NULL;
    uint32_t headerLen = (uint32_t)sizeof(UrpcBaseHeader);
    uint32_t allHeaderLen;
    uint32_t payloadLen;

    if (len < headerLen) {
        LOGE(TAG, "invalid data with error len %u", len);
        return NSTACKX_EFAILED;
    }
    header = (UrpcBaseHeader *)data;
    payloadLen = header->dataLen;
    if (payloadLen > URPC_MESSAGE_MAX_LEN) {
        LOGE(TAG, "receive response data size %u is too big.", payloadLen);
        return NSTACKX_EFAILED;
    }
    allHeaderLen = RpcGetHeaderLen();
    if (len != allHeaderLen + payloadLen) {
        LOGE(TAG, "invalid data len %u head len %u payload len %u", len, allHeaderLen, payloadLen);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t RpcOnRecieved(int32_t serviceId, const void *data, uint32_t len)
{
    int32_t ret;
    void *temp = NULL;
    uint32_t allHeaderLen;

    if (g_urpcDestroying) {
        return NSTACKX_EOK;
    }

    if (data == NULL || len == 0) {
        LOGI(TAG, "data is null or len is zero %u", len);
        return NSTACKX_EFAILED;
    }

    ret = RpcMessageBoundary(data, len);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    temp = (void *)data;
    UrpcBaseHeader *header = (UrpcBaseHeader *)temp;
    allHeaderLen = RpcGetHeaderLen();
    LOGD(TAG, "recv len is %u, allheadLen is %u dataLen is %u opcode %u.", len, allHeaderLen,
        header->dataLen, header->opCode);

    if (header->opCode == URPC_MEASUREMENT_REQ) {
        LOGI(TAG, "recv frame to detect rtt");
        ret = NSTACKX_EOK;
    } else if (header->opCode == URPC_RESP) {
        (void)ProcessRpcResponse(serviceId, header, temp);
        ret = NSTACKX_EOK;
    } else if (header->opCode == URPC_REQ) {
        char *payload = (char *)temp + sizeof(UrpcBaseHeader);
        ret = ProcessRpcRequest(serviceId, header, payload);
    } else {
        LOGI(TAG, "recv unknown frame version %u opcode %u flag:%u seq:%u", header->version, header->opCode,
            header->flag, header->reqSeqNum);
        ret = NSTACKX_EOK;
    }

    return ret;
}

static int32_t RpcOnSendSuccess(int32_t sessionId, int32_t requestId, uint32_t len, uint32_t index)
{
    LOGD(TAG, "send success. sessionId %d requestId %d dataLen %u index %u.", sessionId, requestId, len, index);
    UrpcUpdateSendProgressData(requestId, len, index);
    return NSTACKX_EOK;
}


static bool UrpcFindRawRequestId(int32_t requestId)
{
    bool isFind = false;
    RpcRequestIdNode *node = NULL;

    if (PthreadMutexLock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex lock error");
        return true;
    }

    List *head = &g_urpcStreamList.sendRequestIdList.head;
    List *temp = head->next;

    while (temp != head) {
        node = (RpcRequestIdNode *)(void *)temp;
        if (node->requestId == requestId) {
            if (node->post == 0) {
                isFind = true;
            }
            break;
        }
        temp = temp->next;
    }

    if (PthreadMutexUnlock(&g_urpcStreamList.sendRequestIdList.lock) != 0) {
        LOGE(TAG, "sendRequestIdList mutex unlock error");
    }

    return isFind;
}

static bool UrpcFindNotRawRequestId(int32_t requestId)
{
    ReplyCallbackNode *temp = NULL;
    List *list;
    bool isFound = false;
    MutexList *mutexList = &g_replyCallbackListHead;

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        return true;
    }

    if (mutexList->size == 0) {
        (void)PthreadMutexUnlock(&mutexList->lock);
        return false;
    }

    list = (&mutexList->head)->next;
    do {
        temp = (ReplyCallbackNode *)(void *)list;
        list = list->next;
    } while (temp->requestId != requestId && list != &mutexList->head);

    if (temp->requestId == requestId) {
        isFound = true;
    }

    (void)PthreadMutexUnlock(&mutexList->lock);

    return isFound;
}

bool UrpcFindRequestId(int32_t requestId)
{
    if (UrpcFindRawRequestId(requestId)) {
        return true;
    } else {
        return UrpcFindNotRawRequestId(requestId);
    }
}

/* update rpc rtt  0~1k  1k~50k 50k~100k   0.9*old+0.1*new */
static void UpdateRpcRtt(RpcTimeNode *timeNode, struct timeval now)
{
    int i;
    uint32_t rtt;
    uint32_t length = timeNode->length;

    if (now.tv_sec > timeNode->sendTime.tv_sec) {
        rtt = (uint32_t)((now.tv_sec - timeNode->sendTime.tv_sec) * SECONE_TO_USEC +
            now.tv_usec - timeNode->sendTime.tv_usec);
    } else if (now.tv_sec == timeNode->sendTime.tv_sec) {
        rtt = (uint32_t)(now.tv_usec - timeNode->sendTime.tv_usec);
    } else {
        return;
    }

    for (i = 0; i < LENGTH_RANGE_NUM - 1; i++) {
        if (length >= g_rpcRtt[i].startLen && length < g_rpcRtt[i].endLen) {
            break;
        }
    }

    /* old*0.9 + new*0.1 */
    g_rpcRtt[i].averageRtt = (g_rpcRtt[i].averageRtt == 0) ? rtt :
        ((uint32_t)(g_rpcRtt[i].averageRtt * RTT_OLD_PERCENT + rtt * RTT_NEW_PERCENT));
    LOGI(TAG, "length is %u rtt is %u index %d averageRtt %u", length, rtt, i, g_rpcRtt[i].averageRtt);
}

static int32_t OldRpcOnSendSuccess(int32_t serviceId, int32_t requestId, uint32_t len, uint32_t index)
{
    (void)requestId;
    (void)len;
    (void)index;
    uint32_t msgId = 0;
    struct timeval now;
    List *curFront = NULL;
    uint8_t isPoped;
    RpcTimeNode *timeNode = NULL;
    int32_t ret;

    (void)GetTimeOfDay(&now, NULL);

    RpcDataList *dataList = GetDataListByServiceId(serviceId);
    if (dataList == NULL) {
        LOGE(TAG, "get sessionId %d failed", serviceId);
        return NSTACKX_EFAILED;
    }
    if (dataList->sendDoneList.size == 0) {
        return NSTACKX_EOK;
    }

    ret = MutexListPopFront(&dataList->sendDoneList, &curFront, &isPoped);
    if (ret != NSTACKX_EOK || isPoped == NSTACKX_FALSE) {
        LOGE(TAG, "Pop sendDoneList head error");
        return NSTACKX_EFAILED;
    }

    timeNode = (RpcTimeNode *)(void *)curFront;

    while (timeNode->msgId <= msgId) {
        if (timeNode->msgId < msgId) {
            free(timeNode);
            ret = MutexListPopFront(&dataList->sendDoneList, &curFront, &isPoped);
            if (ret != NSTACKX_EOK || isPoped == NSTACKX_FALSE) {
                LOGE(TAG, "Pop sendDoneList head error");
                return NSTACKX_EFAILED;
            }
            timeNode = (RpcTimeNode *)curFront;
        } else if (timeNode->msgId == msgId) {
            /* calc rtt */
            UpdateRpcRtt(timeNode, now);
            free(timeNode);
            return NSTACKX_EOK;
        }
    }

    if (timeNode->msgId > msgId) {
        ret = MutexListAddNode(&dataList->sendDoneList, &timeNode->list, 1);
        if (ret != NSTACKX_EOK) {
            free(timeNode);
            return ret;
        }
    }

    return NSTACKX_EOK;
}

int32_t UrpcOnGetFragLen(const void *buf, size_t len)
{
    if (buf == NULL || len < URPC_HEADER_TOTAL_SIZE) {
        return -EAGAIN;
    }

    UrpcBaseHeader *header = (UrpcBaseHeader *)buf;
    if (header->dataLen > (uint32_t)INT32_MAX - (uint32_t)URPC_HEADER_TOTAL_SIZE) {
        return -EINVAL;
    }

    return (int32_t)(header->dataLen + URPC_HEADER_TOTAL_SIZE);
}

const TransCallback CLIENT_TRANS_CALLBACK = {
    RpcClientOnConnected,
    RpcClientOnDisconnected,
    RpcOnRecieved,
    RpcOnSendSuccess,
    UrpcOnProofVerify,
    UrpcOnGetFragLen
};

const TransCallback SERVER_TRANS_CALLBACK = {
    RpcServerOnConnected,
    RpcServerOnDisconnected,
    RpcOnRecieved,
    OldRpcOnSendSuccess,
    UrpcOnProofVerify,
    UrpcOnGetFragLen
};

static int32_t UrpcInitStreamList(void)
{
    int32_t ret;

    ret = MutexListInit(&g_urpcStreamList.sendRequestIdList, RPC_STREAM_LIST_SIZE);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    ret = MutexListInit(&g_urpcStreamList.responseStreamList, RPC_STREAM_LIST_SIZE);
    if (ret != NSTACKX_EOK) {
        MutexListDestory(&g_urpcStreamList.sendRequestIdList);
        return NSTACKX_EFAILED;
    }
    ret = MutexListInit(&g_urpcStreamList.requestStreamList, RPC_STREAM_LIST_SIZE);
    if (ret != NSTACKX_EOK) {
        MutexListDestory(&g_urpcStreamList.sendRequestIdList);
        MutexListDestory(&g_urpcStreamList.responseStreamList);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t UrpcCallbackListInit(void)
{
    int32_t ret;

    ret = ReplyCallbackListInit(&g_replyCallbackListHead);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "can not Init reply callback list head");
        return ret;
    }

    ret = ReplyCallbackListInit(&g_notifyCallbackListHead);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "can not Init notify callback list head");
        return ret;
    }

    return NSTACKX_EOK;
}

static void UrpcCallbackDeleteAll(void)
{
    LOGI(TAG, "reply call size %u notify size %u.", g_replyCallbackListHead.size, g_notifyCallbackListHead.size);
    UrpcCallbackListDeleteAll(&g_replyCallbackListHead);
    UrpcCallbackListDeleteAll(&g_notifyCallbackListHead);
}

static int32_t UrpcResourceInit(void)
{
    int32_t ret;

    if (g_urpcResourceInit == 1) {
        LOGI(TAG, "resource has init.");
        return NSTACKX_EOK;
    }

    g_urpcTimeCount = 0;

    ret = RpcListInit();
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    ret = UrpcCallbackListInit();
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "can not Init reply callback list head");
        return ret;
    }

    g_urpcThreadLock.status = 0;
    if (PthreadMutexInit(&g_urpcThreadLock.mutexLock, NULL) != 0) {
        LOGE(TAG, "PthreadMutexInit error");
        UrpcCallbackDeleteAll();
        return NSTACKX_EFAILED;
    }
    g_urpcThreadLock.status = 1;

    ret = UrpcInitRecvBuffer();
    if (ret != NSTACKX_EOK) {
        UrpcCallbackDeleteAll();
        g_urpcThreadLock.status = 0;
        PthreadMutexDestroy(&g_urpcThreadLock.mutexLock);
        g_urpcProgressLock.status = 0;
        PthreadMutexDestroy(&g_urpcProgressLock.mutexLock);
        LOGE(TAG, "init recv buffer failed");
        return ret;
    }

    ret = UrpcInitRawDataList();
    if (ret != NSTACKX_EOK) {
        UrpcCallbackDeleteAll();
        g_urpcThreadLock.status = 0;
        PthreadMutexDestroy(&g_urpcThreadLock.mutexLock);
        g_urpcProgressLock.status = 0;
        PthreadMutexDestroy(&g_urpcProgressLock.mutexLock);
        LOGE(TAG, "init raw data list failed");
        return ret;
    }

    ret = UrpcInitStreamList();
    if (ret != NSTACKX_EOK) {
        UrpcCallbackDeleteAll();
        g_urpcThreadLock.status = 0;
        PthreadMutexDestroy(&g_urpcThreadLock.mutexLock);
        g_urpcProgressLock.status = 0;
        PthreadMutexDestroy(&g_urpcProgressLock.mutexLock);
        return NSTACKX_EFAILED;
    }

    g_urpcResourceInit = 1;
    g_urpcDestroying = 0;
    g_urpcRunStatus = 1;

    LOGI(TAG, "resource init success.");

    return ret;
}

static void InitAdapterInfo(UrpcConnectInfo *info, UrpcAdapterInfo *adapterInfo)
{
    adapterInfo->ipInfo = &info->ipInfo;
    adapterInfo->isMultipath = info->isMultipath;
    adapterInfo->isReconnect = info->isReconnect;
    adapterInfo->protocol = info->protocol;
    UrpcProofInfo *proofInfo = UrpcGetProofInfo();
    adapterInfo->keyPath = proofInfo->keyPath;
    adapterInfo->certPath = proofInfo->certPath;
    adapterInfo->tlsSwitch = info->tlsSwitch;
}

int32_t DComputeConnect(UrpcConnectInfo *info)
{
    int32_t ret;
    LOGI(TAG, NSTACK_URPC_VERSION);

    if (info == NULL) {
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "protocol is %d.", info->protocol);

    ret = UrpcInitProofInfo(&info->proofInfo);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "connect init proof failed");
        return NSTACKX_EFAILED;
    }

    ret = UrpcResourceInit();
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "resource init failed");
        UrpcDeinitProofInfo();
        return NSTACKX_EFAILED;
    }

    g_clientConnCallBack.onConnected = info->callBack.onConnected;
    g_clientConnCallBack.onDisconnected = info->callBack.onDisconnected;
    g_clientConnCallBack.onProofVerify = info->callBack.onProofVerify;
    g_clientConnCallBack.arg = info->callBack.arg;

    UrpcAdapterInfo adapterInfo = {};
    InitAdapterInfo(info, &adapterInfo);
    return g_transInterface.Connect(&adapterInfo, CLIENT_TRANS_CALLBACK);
}

int32_t DComputeListen(UrpcConnectInfo *info)
{
    int32_t ret;

    LOGI(TAG, NSTACK_URPC_VERSION);

    if (info == NULL) {
        return NSTACKX_EFAILED;
    }

    ret = UrpcInitProofInfo(&info->proofInfo);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "listen init proof failed");
        return NSTACKX_EFAILED;
    }

    ret = UrpcResourceInit();
    if (ret != NSTACKX_EOK) {
        UrpcDeinitProofInfo();
        LOGI(TAG, "resource init failed");
        return NSTACKX_EFAILED;
    }

    g_serverConnCallBack.onConnected = info->callBack.onConnected;
    g_serverConnCallBack.onDisconnected = info->callBack.onDisconnected;
    g_serverConnCallBack.arg = info->callBack.arg;
    UrpcAdapterInfo adapterInfo = {};
    InitAdapterInfo(info, &adapterInfo);
    return g_transInterface.StartListen(&adapterInfo, SERVER_TRANS_CALLBACK);
}

void DComputeEnableAnyCall(void)
{
    g_enableAnyCall = 1;
}

void DComputeHighPerformance(void)
{
    g_perfMode = 1;
}

static void DComputeHighPerformanceResume(void)
{
    g_perfMode = 0;
}

int32_t DComputeClose(int32_t sessionId)
{
    int32_t ret;

    ret = g_transInterface.Close(sessionId);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    return ret;
}

void UrpcResourceDestroy(void)
{
    if (g_urpcResourceInit == 0) {
        return;
    }

    g_urpcDestroying = 1;
    g_urpcRunStatus = 0;

    UrpcDeInitExtraThread();

    UrpcSempostAllRequestId(URPC_RETURN_ERROR);
    UrpcCallbackDeleteAll();

    UrpcDeinitProofInfo();

    /* free methodInfo */
    DestroyMethod();

    /* free all data list */
    DeleteAllDataList();

    if (g_perfMode) {
        DComputeHighPerformanceResume();
    }

    UrpcDeInitRawDataList();

    UrpcDestroyStreamList();

    UrpcTcpDestroy();

    if (g_urpcThreadLock.status == 1) {
        g_urpcThreadLock.status = 0;
        PthreadMutexDestroy(&g_urpcThreadLock.mutexLock);
    }

    if (g_urpcProgressLock.status == 1) {
        g_urpcProgressLock.status = 0;
        PthreadMutexDestroy(&g_urpcProgressLock.mutexLock);
    }

    g_urpcSessionId = -1;
    g_urpcResourceInit = 0;
    g_urpcDestroying = 0;
}


/* timeOut: second */
int32_t DComputeStartThreadPool(uint32_t coreThreadNum, uint32_t maxThreadNum, uint32_t timeOut,
    uint32_t taskNumPerThread)
{
    int32_t ret;
    uint32_t index;

    if ((coreThreadNum == 0) || (maxThreadNum == 0) || (timeOut == 0) || (taskNumPerThread == 0) ||
        (coreThreadNum > maxThreadNum) || (maxThreadNum > URPC_WORKTHREAD_MAX_NUMBER)) {
        LOGI(TAG, "parameters error coreNum %u maxNum %u timeOut %u numPerThread %u.", coreThreadNum, maxThreadNum,
            timeOut, taskNumPerThread);
        return NSTACKX_EFAILED;
    }

    if (SemInit(&g_workSem, 0, 0) != 0) {
        LOGE(TAG, "threadSem SemInit error");
        return NSTACKX_EFAILED;
    }

    g_keepRun = 1;

    ret = InitThreadPool(coreThreadNum, maxThreadNum, timeOut, taskNumPerThread);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "init thread pool failed ret %d", ret);
        DeInitThreadPool();
        SemDestroy(&g_workSem);
        return NSTACKX_EFAILED;
    }

    for (index = 0; index < coreThreadNum; index++) {
        ret = AddOneWorkThread(WorkThreadFunc, NULL, 1);
        if (ret != NSTACKX_EOK) {
            ret = NSTACKX_EFAILED;
            LOGI(TAG, "create work thread failed ret %d", ret);
            DComputeStopThreads();
            break;
        }
    }

    LOGI(TAG, "start thread pool success.");

    return ret;
}

void DComputeStopThreads(void)
{
    LOGI(TAG, "begin to stop thread pool.");
    g_keepRun = 0;

    DeInitThreadPool();
    SemDestroy(&g_workSem);
    LOGI(TAG, "stop thread pool success.");
}

void UrpcSelectProtocol(int32_t mtp)
{
    LOGI(TAG, "select protocol %d.", mtp);
}

#ifdef ENABLE_USER_LOG
int32_t UrpcRegisterLogCallback(UrpcLogCallback userLogCallback)
{
    if (userLogCallback == NULL) {
        LOGE(TAG, "logImpl null.");
        return NSTACKX_EFAILED;
    }
    int32_t ret = SetLogCallback(userLogCallback);
    return ret;
}
 
void UrpcRegisterDefaultLog(void)
{
    SetDefaultLogCallback();
    return;
}
#endif

void UrpcRegisterServiceInfo(UrpcFunctionInfo *funcInfo, uint32_t num)
{
    g_urpcFuncInfo = funcInfo;
    g_urpcFuncNum = num;
    (void)g_urpcFuncInfo;
    LOGI(TAG, "client register service info num %u.", num);
}

void UrpcDeleteReplyCbByRequestId(int32_t requestId)
{
    ReplyCallbackNode *node = NULL;

    if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    List *head = &g_replyCallbackListHead.head;
    List *temp = head->next;
 
    while (temp != head) {
        node = (ReplyCallbackNode *)temp;
        temp = temp->next;
        if (node->requestId == requestId) {
            LOGI(TAG, "delete reply callback success with requestId %d.", requestId);
            ListRemoveNode(&node->list);
            g_replyCallbackListHead.size--;
            free(node);
            break;
        }
    }

    if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

void UrpcDeleteReplyCbByStub(void *Stub)
{
    ReplyCallbackNode *node = NULL;

    if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    List *head = &g_replyCallbackListHead.head;
    List *temp = head->next;
 
    while (temp != head) {
        node = (ReplyCallbackNode *)(void *)temp;
        temp = temp->next;
        if (node->arg == Stub) {
            LOGI(TAG, "delete reply callback success with requestId %d.", node->requestId);
            ListRemoveNode(&node->list);
            g_replyCallbackListHead.size--;
            free(node);
        }
    }

    if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }
}

static int32_t UrpcReplyCbReportCancel(int32_t requestId)
{
    ReplyCallbackNode *node = NULL;

    if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }

    List *head = &g_replyCallbackListHead.head;
    List *temp = head->next;

    while (temp != head) {
        node = (ReplyCallbackNode *)temp;
        temp = temp->next;
        if (node->requestId == requestId) {
            node->callBack(NULL, 0, node->arg, node->requestId, URPC_RETURN_CANCEL);
            ListRemoveNode(&node->list);
            g_replyCallbackListHead.size--;
            free(node);
            break;
        }
    }

    if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

void UrpcSendCancelData(int32_t sessionId, int32_t requestId)
{
    char *sendData = (char *)calloc(1, URPC_HEADER_TOTAL_SIZE);
    if (sendData == NULL) {
        return;
    }

    UrpcBaseHeader *baseHeader = (UrpcBaseHeader *)sendData;
    baseHeader->version = URPC_VERSION_VALUE;
    baseHeader->opCode = URPC_REQ;
    baseHeader->flag = URPC_PROTO_FLAG_EXT_HDR_CONTROL;
    baseHeader->reqSeqNum = (uint32_t)requestId;
    baseHeader->dstSessionID = 0;
    baseHeader->dataLen = 0;

    UrpcControlHeader *ctlHeader = (UrpcControlHeader *)(sendData + (uint32_t)sizeof(UrpcBaseHeader));
    ctlHeader->opCode = CONTROL_OPCODE_CANCEL;
    ctlHeader->reserved = 0;

    UrpcAdapterSendInfo info = {
        .sessionId = sessionId,
        .requestId = requestId,
        .fin = 0,
        .data = (void *)sendData,
        .len = (uint32_t)URPC_HEADER_TOTAL_SIZE,
        .sendFlags = URPC_SEND_INFO_FLAG_CANCEL,
        .priority = URPC_MAX_PRIORITY
    };
    int32_t num = 0;
    int32_t ret = URPC_TRANS_ERROR_CODE_EAGAIN;
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN && num < RESEND_COUNT) {
        ret = g_transInterface.Send(&info);
        if (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
            (void)usleep(TEN_MILLISECOND);
            num++;
        }
    }
    LOGI(TAG, "send cancel message success, requestId %u, ret %d.", requestId, ret);

    free(sendData);
    return;
}

int32_t UrpcCancelRequestId(int32_t sessionId, int32_t requestId)
{
    int32_t ret;
    int32_t count = 0;

    UrpcClearSendlistByRequestId(sessionId, requestId);

    UrpcDeleteNotifyCbByRequestId(requestId);
    ret = UrpcReplyCbReportCancel(requestId);

    UrpcSempostRequestId(requestId, URPC_RETURN_CANCEL, 0);
    UrpcPrintProgressDataOnError(requestId, URPC_RETURN_CANCEL);
    UrpcClearProgressStat(requestId);
    UrpcSendCancelData(sessionId, requestId);

    LOGI(TAG, "cancel request sessionId %d requestId %d %d node success ret %d.", sessionId, requestId, count, ret);
    return NSTACKX_EOK;
}

void UrpcSetFileRetransSwitch(int32_t value)
{
    if (value != 0) {
        g_urpcRetransSwitch = 1;
    } else {
        g_urpcRetransSwitch = 0;
    }

    LOGI(TAG, "set file retrans switch %d.", value);
}

static int32_t ReportErrorBySessionId(int32_t sessionId, int32_t errCode)
{
    ReplyCallbackNode *node = NULL;
    if (g_notifyCallbackListHead.size != 0) {
        if (PthreadMutexLock(&g_notifyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex lock error");
            return NSTACKX_EFAILED;
        }

        List *head = &g_notifyCallbackListHead.head;
        List *temp = head->next;

        while (temp != head) {
            node = (ReplyCallbackNode *)temp;
            temp = temp->next;
            if (node->sessionId == sessionId) {
                node->notify(node->requestId, errCode, node->arg);
                ListRemoveNode(&node->list);
                g_notifyCallbackListHead.size--;
                free(node);
            }
        }

        if (PthreadMutexUnlock(&g_notifyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex unlock error");
            return NSTACKX_EFAILED;
        }
    }
    LOGI(TAG, "report error %d by sessionId %d.", errCode, sessionId);
    return NSTACKX_EOK;
}

int32_t UrpcResolveDisconnectBySid(int32_t sessionId)
{
    LOGI(TAG, "resolve sessionId %d disconnected start", sessionId);
    ReplyCallbackNode *node = NULL;

    UrpcSempostAllRequestId(URPC_RETURN_DISCONNECT);
    if (ReportErrorBySessionId(sessionId, URPC_RETURN_DISCONNECT) != NSTACKX_EOK) {
        LOGE(TAG, "report error %d by sessionId %d failed", URPC_RETURN_DISCONNECT, sessionId);
    }

    if (g_replyCallbackListHead.size != 0) {
        if (PthreadMutexLock(&g_replyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex lock error");
            return NSTACKX_EFAILED;
        }

        List *head = &g_replyCallbackListHead.head;
        List *temp = head->next;

        while (temp != head) {
            node = (ReplyCallbackNode *)(void *)temp;
            temp = temp->next;
            if (node->sessionId == sessionId) {
                node->callBack(NULL, 0, node->arg, node->requestId, URPC_RETURN_DISCONNECT);
                ListRemoveNode(&node->list);
                g_replyCallbackListHead.size--;
                free(node);
            }
        }

        if (PthreadMutexUnlock(&g_replyCallbackListHead.lock) != 0) {
            LOGE(TAG, "pthread mutex unlock error");
            return NSTACKX_EFAILED;
        }
    }

    LOGI(TAG, "resolve sessionId %d disconnected success.", sessionId);
    return NSTACKX_EOK;
}

int32_t UrpcNotifyModemInfo(UrpcModemInfo *info)
{
    int32_t ret;
    if (info == NULL) {
        LOGI(TAG, "invalid parameter.");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "modem info detail: upLinkRate %d, downLinkRate %d, bufSize %d, bufStatus %d, ph %d, pcMax %d, rsrp %d.",
        info->upLinkRate, info->downLinkRate, info->bufSize, info->bufStatus, info->ph, info->pcMax, info->rsrp);

#ifdef BUILD_WITH_UNITRANS
    ret = UrpcTcpNotifyModemInfo(info);
#else
    ret = NSTACKX_EOK;
#endif

    LOGI(TAG, "notify modem info ret %d.", ret);
    return ret;
}

int32_t UrpcNotifySysNetInfo(SysNetInfo *info)
{
    int32_t ret;
    if (info == NULL) {
        LOGI(TAG, "invalid parameter");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "system network info detail: networkState %d, mobileConnected %d, wifiConnected %d, simOperator %d.",
        info->networkState, info->mobileConnected, info->wifiConnected, info->simOperator);

    ret = UrpcTcpNotifySysNetInfo(info);

    LOGI(TAG, "notify system network info ret %d.", ret);
    return ret;
}

void UrpcTlsSwitch(int32_t value)
{
    UrpcTcpTlsSwitch(value);
    LOGI(TAG, "tls switch value %d.", value);
}

int32_t UrpcRegisterNotifyCallback(int32_t sessionId, int32_t requestId, NotifyCallBack callback, void *callBackArg)
{
    int32_t ret;

    if (callback == NULL) {
        LOGI(TAG, "param is null");
        return NSTACKX_EFAILED;
    }

    ret = UrpcAddNotifyCallback(sessionId, requestId, callback, callBackArg);
    if (ret != NSTACKX_EOK) {
        LOGI(TAG, "register notify callback failed");
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "register notify callback success.");
    return NSTACKX_EOK;
}

int32_t LockUrpcThreadLock(void)
{
    if (g_urpcThreadLock.status == 0 || PthreadMutexLock(&g_urpcThreadLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t UnlockUrpcThreadLock(void)
{
    if (g_urpcThreadLock.status == 0 || PthreadMutexUnlock(&g_urpcThreadLock.mutexLock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t UrpcRegisterNetstatCallback(UrpcNotifyNetstatInfo notifyCallback, void *arg)
{
    (void)arg;
    int32_t ret = NSTACKX_EOK;

    if (notifyCallback == NULL) {
        LOGE(TAG, "NULL callback");
        return NSTACKX_EFAILED;
    }
    UrpcTcpRegisterNetstatCallback(notifyCallback, arg);
    LOGI(TAG, "register netstat callback success.");

    return ret;
}

void UrpcUnRegisterNetstatCallback()
{
    UrpcTcpUnRegisterNetstatCallback();
    LOGI(TAG, "unregister netstat callback success.");
}

static void UrpcMakeBaseHeader(UrpcCallBuffer *callBuffer, char *buffer)
{
    if (callBuffer == NULL || buffer == NULL) {
        return;
    }

    UrpcBaseHeader *baseheader = (UrpcBaseHeader *)buffer;
    baseheader->version = URPC_VERSION_VALUE;
    baseheader->opCode = URPC_REQ;
    baseheader->reqSeqNum = (uint32_t)(callBuffer->requestId);
    baseheader->dstSessionID = 0;
    baseheader->dataLen = callBuffer->len;
    baseheader->flag = URPC_PROTO_FLAG_EXT_HDR_FRAGMENT | URPC_PROTO_FLAG_EXT_HDR_CONSISTENCY;
}

static int32_t UrpcSendContinue(UrpcCallBuffer *callBuffer, uint32_t opCode, uint32_t workerId,
    uint64_t tokenId)
{
    struct timespec startTime;
    struct timespec nowTime;
    uint32_t headerLen = (sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader) + sizeof(UrpcExtendHeader));
    uint32_t sendLen = callBuffer->len + headerLen;

    ClockGetTime(CLOCK_MONOTONIC, &startTime);

    char *buffer = (char *)calloc(1, sendLen);
    if (buffer == NULL) {
        LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }

    UrpcMakeBaseHeader(callBuffer, buffer);

    UrpcRequestHeader *requestHd = (UrpcRequestHeader *)(buffer + sizeof(UrpcBaseHeader));
    requestHd->functionID = ComputeFunctionID(callBuffer->funcName);

    uint32_t offset = sizeof(UrpcBaseHeader) + sizeof(UrpcRequestHeader);
    UrpcConsistencyHeader *consisHeader = (UrpcConsistencyHeader *)(buffer + offset);
    consisHeader->opCode = opCode;
    consisHeader->workerId = workerId;
    consisHeader->tokenId = tokenId;

    offset = offset + sizeof(UrpcConsistencyHeader);
    UrpcFragmentHeader *fragHd = (UrpcFragmentHeader *)(buffer + offset);
    fragHd->index = callBuffer->streamIndex;
    fragHd->isLast = 0;
    fragHd->offset = callBuffer->offset;
    fragHd->totalSize = callBuffer->totalSize;

    if ((memcpy_s(buffer + headerLen, callBuffer->len, callBuffer->buffer, callBuffer->len) != NSTACKX_EOK)) {
        LOGE(TAG, "memcpy_s failed");
        free(buffer);
        return NSTACKX_EFAILED;
    }
    UrpcAdapterSendInfo info = {
        .sessionId = callBuffer->serviceId,
        .requestId = callBuffer->requestId,
        .fin = 0,
        .data = buffer,
        .len = sendLen
    };
    if (opCode == URPC_SEM_TYPE_WORKERID) {
        info.originDataLen = callBuffer->len;
    }
    info.index = callBuffer->streamIndex;
    int32_t ret = g_transInterface.Send(&info);
    while (ret == URPC_TRANS_ERROR_CODE_EAGAIN) {
        /* check send timeout */
        ClockGetTime(CLOCK_MONOTONIC, &nowTime);
        uint32_t spendTime = GetTimeDiffMs(&nowTime, &startTime);
        if (spendTime >= callBuffer->timeOut) {
            LOGI(TAG, "send data timeout %u %u", spendTime, callBuffer->timeOut);
            free(buffer);
            ReportErrorByNotify(callBuffer->requestId, URPC_RETURN_TIMEOUT);
            return URPC_RETURN_TIMEOUT;
        }

        ret = g_transInterface.Send(&info);
    }

    LOGI(TAG, "send request header success opCode %d wId %u tId %llu send len %u ret %d.", opCode,
        workerId, tokenId, sendLen, ret);

    free(buffer);

    return NSTACKX_EOK;
}

/* get workid and tokenid by requestid */
int32_t UrpcGetWorkerTokenId(UrpcCallBuffer *callBuffer, uint32_t *workerId, uint64_t *tokenId)
{
    struct timespec startTime;
    struct timespec nowTime;

    if (callBuffer == NULL || workerId == NULL || tokenId == NULL) {
        return URPC_RETURN_ERROR;
    }

    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    AddProgressData(callBuffer->requestId, callBuffer->totalSize);

    int32_t ret = UrpcAddRequestIdNode(callBuffer->requestId, callBuffer->dataType);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    RpcRequestIdNode *node = UrpcGetRequestIdNode(callBuffer->requestId);
    if (node == NULL) {
        LOGE(TAG, "request node is NULL");
        return URPC_RETURN_ERROR;
    }

    ret = UrpcSendContinue(callBuffer, URPC_SEM_TYPE_WORKERID, 0, 0);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    ClockGetTime(CLOCK_MONOTONIC, &nowTime);
    uint32_t spendTime = GetTimeDiffMs(&nowTime, &startTime);
    if (spendTime >= callBuffer->timeOut) {
        LOGI(TAG, "send to get wid and tid time out");
        ReportErrorByNotify(callBuffer->requestId, URPC_RETURN_TIMEOUT);
        return URPC_RETURN_TIMEOUT;
    }

    uint32_t leftTime = callBuffer->timeOut - spendTime;
    LOGI(TAG, "requestId %d start to get wid.", callBuffer->requestId);
    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    SemTimedWaitExcludeEintr(&(node->sem[URPC_SEM_TYPE_WORKERID]), leftTime);
    ClockGetTime(CLOCK_MONOTONIC, &nowTime);
    spendTime = GetTimeDiffMs(&nowTime, &startTime);
    LOGI(TAG, "requestId %d get wid done spendTime %u leftTime %u.", callBuffer->requestId, spendTime, leftTime);
    if (spendTime >= leftTime) {
        ReportErrorByNotify(callBuffer->requestId, URPC_RETURN_TIMEOUT);
        return URPC_RETURN_TIMEOUT;
    }

    if (node->status != 0) {
        return node->status;
    }

    *workerId = node->workerId;
    *tokenId = node->tokenId;

    LOGI(TAG, "requestId %d get wId %u and tId %llu", callBuffer->requestId, *workerId, *tokenId);

    return URPC_RETURN_SUCCESS;
}

/* get offset by workid and tokenid */
int32_t UrpcGetRequestOffset(UrpcCallBuffer *callBuffer, uint32_t *offset)
{
    struct timespec startTime;
    struct timespec nowTime;

    if (callBuffer == NULL || offset == NULL) {
        return URPC_RETURN_ERROR;
    }

    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    AddProgressData(callBuffer->requestId, callBuffer->totalSize);

    RpcRequestIdNode *node = UrpcGetUsedRequestIdNode(callBuffer->requestId);
    if (node == NULL) {
        LOGE(TAG, "request node is NULL");
        return URPC_RETURN_ERROR;
    }

    int32_t ret = UrpcSendContinue(callBuffer, URPC_SEM_TYPE_OFFSET, callBuffer->workerId,
        callBuffer->tokenId);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    ClockGetTime(CLOCK_MONOTONIC, &nowTime);
    uint32_t spendTime = GetTimeDiffMs(&nowTime, &startTime);
    if (spendTime >= callBuffer->timeOut) {
        LOGI(TAG, "send to get offset time out");
        ReportErrorByNotify(callBuffer->requestId, URPC_RETURN_TIMEOUT);
        return URPC_RETURN_TIMEOUT;
    }

    uint32_t leftTime = callBuffer->timeOut - spendTime;
    LOGI(TAG, "requestId %d start to get offset.", callBuffer->requestId);
    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    SemTimedWaitExcludeEintr(&(node->sem[URPC_SEM_TYPE_OFFSET]), leftTime);
    ClockGetTime(CLOCK_MONOTONIC, &nowTime);
    spendTime = GetTimeDiffMs(&nowTime, &startTime);
    LOGI(TAG, "requestId %d get offset done spendTime %u leftTime %u.", callBuffer->requestId, spendTime, leftTime);
    if (spendTime >= leftTime) {
        ReportErrorByNotify(callBuffer->requestId, URPC_RETURN_TIMEOUT);
        return URPC_RETURN_TIMEOUT;
    }

    if (node->status != 0) {
        return node->status;
    }

    *offset = node->offset;

    UpdateProgressDataOffset(callBuffer->requestId, node->offset);

    LOGI(TAG, "requestId %d wId %u and tId %llu get offset %u.", callBuffer->requestId,
        callBuffer->workerId, callBuffer->tokenId, *offset);

    return URPC_RETURN_SUCCESS;
}

int32_t UrpcPauseRequest(int32_t sessionId, int32_t requestId)
{
    /* notify c++ to stop send */
    ReportErrorByNotify(requestId, URPC_RETURN_PAUSE_REQ);

    /* clear reply callback */
    UrpcDeleteReplyCbByRequestId(requestId);

    UrpcClearSendlistByRequestId(sessionId, requestId);

    UrpcSempostRequestId(requestId, URPC_RETURN_PAUSE_REQ, 1);

    LOGI(TAG, "sessionId %d requestId %d pause success.", sessionId, requestId);

    return NSTACKX_EOK;
}

int32_t UrpcTpConnect(int32_t sessionId, const char *cellularIp)
{
    return UrpcTcpTpConnect(sessionId, cellularIp);
}

bool UrpcIsMultiConnection(void)
{
    return UrpcTcpIsMultiConnection();
}
