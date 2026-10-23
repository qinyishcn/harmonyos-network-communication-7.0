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

#ifndef DCP_RPC_DATA_TYPE_H
#define DCP_RPC_DATA_TYPE_H

#include "dcp_rpc_time.h"
#include "dcp_rpc_data.h"
#include "nstackx_list.h"
#include "nstackx_util.h"

#ifndef RPC_EXPORT
#if defined(_WIN32) || defined(_WIN64)
#define RPC_EXPORT __declspec(dllexport)
#else
#define RPC_EXPORT
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef BUILD_FOR_WINDOWS
#define URPC_INVALID_FD NULL
#else
#define URPC_INVALID_FD (-1)
#endif

#define NSTACK_URPC_VERSION "nStack 206.2.0.B230"

#define URPC_IP_LENGTH 16

#define URPC_MAX_PRIORITY 3
#define URPC_SEND_INFO_FLAG_CANCEL    (0x01)

enum UrpcResponseErrCode {
    URPC_SERVER_OK = 0, /* normal response */
    URPC_SERVER_LIMIT_REQ = 1, /* request too much */
    URPC_SERVER_LIMIT_FLOW_SIZE = 2, /* request length too large */
    URPC_SERVER_BAD_REQUEST = 3, /* request error */
    URPC_SERVER_CANCEL_DONE = 4, /* cancel done */
    URPC_SERVER_BAD_GATEWAY = 5, /* tagw error */
    URPC_SERVER_BAD_UPSTREAM = 6, /* backend error */
    URPC_SERVER_UPSTREAM_TIMEOUT = 7, /* backend timeout */
};

typedef struct {
    uint32_t startLen;
    uint32_t endLen;
    uint32_t averageRtt;
} RpcDataRtt;

typedef struct {
    List list;
    struct timeval sendTime;
    uint32_t msgId;
    uint32_t length;
}RpcTimeNode;

typedef struct {
    List list;
    uint32_t sec;
    uint32_t usec;
    int32_t serviceId;
    uint32_t bufLen;
    uint8_t *buffer;
    int32_t requestId;
    uint32_t functionId;
    uint32_t dataType;
    uint32_t isFile;
    uint32_t streamIndex;
    uint32_t isLast;
    uint32_t isRaw;
    uint32_t totalSize;
    uint32_t offset;
    uint32_t isResume;
    uint32_t workerId;
    uint64_t tokenId; /* Token ID uniquely identifies a consistent fragment request,
                         The current token id is the concatenation of session and RSN */
    uint32_t priority;
} RpcDataNode;

typedef struct {
    List list;
    int32_t requestId;
    int32_t sessionId;
    struct timespec startTime;
    uint32_t timeOut;
    void *arg;
    ReplyCallBack callBack;
    NotifyCallBack notify;
} ReplyCallbackNode;

enum UrpcSemType {
    URPC_SEM_TYPE_RESPONSE,
    URPC_SEM_TYPE_WORKERID,
    URPC_SEM_TYPE_OFFSET,
    URPC_SEM_TYPE_MAX,
};

typedef struct {
    List list;
    uint32_t dataType;
    int32_t requestId;
    int32_t status;
    int32_t post;
    sem_t sem[URPC_SEM_TYPE_MAX];
    uint32_t workerId;
    uint32_t offset;
    uint64_t tokenId; /* Token ID uniquely identifies a consistent fragment request,
                         The current token id is the concatenation of session and RSN */
    int32_t semNum;
} RpcRequestIdNode;

typedef struct {
    uint32_t functionID;
    void *arg;
    void (*func)(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg);
} DComputeServiceIDInfo;

typedef struct TagMethodInfo {
    DComputeServiceIDInfo serviceInfo;
    struct TagMethodInfo *next;
} MethodInfo;

typedef struct {
    int32_t sessionId;
    int32_t requestId;
    const void *data;
    uint32_t len;
    uint32_t originDataLen;
    uint32_t index;
    int32_t fin;
    void *taStat;
    uint32_t sendFlags;
    uint32_t priority;
} UrpcAdapterSendInfo;

typedef struct {
    char *keyPath;
    char *certPath;
    bool isMultipath;
    bool isReconnect;
    int32_t protocol;
    UrpcIpInfo *ipInfo;
    bool tlsSwitch;
} UrpcAdapterInfo;

typedef struct {
    int32_t (*onConnected)(int32_t sessionId, int32_t result);
    int32_t (*onDisconnected)(int32_t sessionId, int32_t errorCode);
    int32_t (*onRecieved)(int32_t sessionId, const void *data, uint32_t len);
    int32_t (*onSendSuccess)(int32_t sessionId, int32_t requestId, uint32_t len, uint32_t index);
    bool (*onProofVerify)(UrpcProofVerify *proofVerify);
    int32_t (*onGetFragLen)(const void *buf, size_t len);
} TransCallback;

typedef struct {
    int32_t (*StartListen)(UrpcAdapterInfo *info, TransCallback callback);
    int32_t (*StopListen)(const char *SaSessionName);
    int32_t (*Connect)(UrpcAdapterInfo *info, TransCallback callback);
    int32_t (*Close)(int32_t sessionId);
    int32_t (*Send)(UrpcAdapterSendInfo *info);
} TransInterface;

typedef void (*UrpcNotifyStreamInfo)(int32_t sessionId, int32_t sentLen);

int32_t LockUrpcThreadLock(void);
int32_t UnlockUrpcThreadLock(void);

#ifdef __cplusplus
}
#endif

#endif /* DCP_RPC_DATA_TYPE_H */
