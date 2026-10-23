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

#ifndef DCP_RPC_DATA_H
#define DCP_RPC_DATA_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef RPC_EXPORT
#if defined(_WIN32) || defined(_WIN64)
#define RPC_EXPORT __declspec(dllexport)
#else
#define RPC_EXPORT
#endif
#endif

#ifndef URPC_DUPLICATE_TYPE
#define URPC_DUPLICATE_TYPE
typedef struct {
    int32_t serviceId;
    int32_t requestId;
    const uint8_t *buffer;
    uint32_t length;
} UrpcInParam;

typedef struct {
    uint8_t *buffer;
    uint32_t length;
} UrpcOutParam;

typedef struct {
    const char *name;
    void *arg;
    void (*func)(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg);
} DComputeServiceInfo;

typedef struct {
    const char *name;
    uint32_t functionID;
} UrpcFunctionInfo;

enum {
    URPC_DATA_TYPE_COMMON, /* common request and common response: callback */
    URPC_DATA_TYPE_STREAM, /* stream request and any response: get response */
    URPC_DATA_TYPE_IOSTREAM, /* iosstream request and any response: get response */
    URPC_DATA_TYPE_SPECIAL_STREAM, /* common request and stream/iosstream response: get response */
    URPC_DATA_TYPE_MAX,
};

enum URPC_PROTOCOL_TYPE {
    URPC_PROTOCOL_EAT,
    URPC_PROTOCOL_TCP,
    URPC_PROTOCOL_URMA,
    URPC_PROTOCOL_MAX,
};

enum UrpcReturnType {
    URPC_RETURN_SUCCESS = 0,
    URPC_RETURN_ERROR = -1,
    URPC_RETURN_TIMEOUT = -2,
    URPC_RETURN_CANCEL = -3,
    URPC_RETURN_DISCONNECT = -4,
    URPC_RETURN_LIMIT_REQ_NUMBER = -5,
    URPC_RETURN_LIMIT_REQ_SIZE = -6,
    URPC_RETURN_STREAM_ERROR = -7,
    URPC_RETURN_RESUME_TRANSMIT_ERROR = -8,
    URPC_RETURN_STREAM_TIMEOUT = -9,
    URPC_RETURN_GATEWAY_ERROR = -10,
    URPC_RETURN_GATEWAY_BAD_REQUEST = -11,
};

typedef struct {
    int32_t serviceId;
    int32_t requestId;
    const char *funcName;
    uint32_t timeOut;
    uint32_t dataType;
    uint32_t streamIndex;
    uint32_t len;
    const uint8_t *buffer;
    uint32_t totalSize;
    uint32_t offset;
    uint64_t tokenId; /* Token ID uniquely identifies a consistent fragment request,
                         The current token id is the concatenation of session and RSN */
    uint32_t workerId;
    uint32_t isResume;
    uint32_t priority;
} UrpcCallBuffer;

typedef struct {
    const char *certChain;
    size_t certChainLength;
} UrpcCertChain;

typedef struct {
    uint32_t flags;
    char *host;
    uint32_t hostLen;
    char *certPath;
    uint32_t certPathLen;
    char *keyPath;
    uint32_t keyPathLen;
} UrpcProofInfo;

typedef struct {
    const char *host;
    size_t hostLength;
    const char *authenticationType;
    size_t authenticationTypeLen;
    size_t certChainSize;
    UrpcCertChain *certChains;
} UrpcProofVerify;

typedef struct {
    void *arg;
    int32_t (*onConnected)(int32_t sessionId, int32_t result, void *arg);
    int32_t (*onDisconnected)(int32_t sessionId, int32_t errorCode, void *arg);
    bool (*onProofVerify)(UrpcProofVerify *proofVerify, void *arg);
} ConnectCallback;

typedef struct {
    uint32_t tpn;
    uint8_t tpType;
    uint8_t reportType;
    bool hasFailed;
    uint32_t tassn;
    uint64_t taBytesRetransmit;
    uint64_t taRetransmitCount;
    uint64_t taLastRetransmitTime;
    uint64_t taStartTime;
    uint64_t taEndTime;

    uint64_t srcCid;          // source connection ID
    uint64_t dstCid;          // destination connection ID
    uint64_t createStartTime;
    uint64_t connectionCompleteTime;
    uint64_t sentBytes;

    uint32_t latestRtt;     // unit: ms
    uint32_t smoothedRtt;   // unit: ms
    uint32_t minRtt;        // unit: ms
    uint32_t maxRtt;        // unit: ms

    uint16_t ptoCount;
    uint64_t totalBytesSent;
    uint64_t totalBytesAcked;
    uint64_t totalBytesLost;
    uint64_t lastAckedPacketSentTime;
    uint64_t lastAckedPacketAckTime;
    uint64_t lastSentPacket;
    uint64_t lastAckedPacket;
    uint64_t lastRecvPacket;
    uint64_t bandwidth;
    uint64_t samplerBandwidth;
    uint64_t currentBytesLost;
    uint64_t currentBytesAcked;
    uint64_t minCwnd;
    uint64_t maxCwnd;
    uint64_t pacingRate;
    uint64_t cwnd;

    uint64_t taBytesBuffered;
    uint64_t taBytesOutstanding;
    uint64_t packetLost;
    uint64_t totalPingReceived;
    uint64_t currentBandwidth;
    uint64_t packetRetransmitted;
    uint64_t reconnectTimes;
    uint64_t retransTimes;
} UrpcNetStat;

typedef struct {
    int32_t requestId;
    uint32_t requestTxSize;
    uint32_t requestTotalSize;
    uint32_t responseRxSize;
    uint32_t responseTotalSize;
} UrpcTransProgress;

typedef struct {
    int32_t upLinkRate; /* kbps, value range:[0-2147483647] */
    int32_t downLinkRate; /* kbps, value range:[0-2147483647] */
    int32_t bufSize; /* bytes, value range:[0-2147483647] */
    int32_t bufStatus; /* percent, value range:[0-100] */
    int32_t ph; /* dbm, unused reserved field */
    int32_t pcMax; /* dbm, unused reserved field */
    int16_t rsrp; /* dbm, unused reserved field */
} UrpcModemInfo;

#define URPC_MULTIPATH_MAX_NUMBER 10

typedef struct {
    int32_t networkState;       // enum NETWORK_STATE
    int32_t mobileConnected;    // >=0 for mobile connected, others for no mobile network
    int32_t wifiConnected;      // >=0 for wifi connected, others for no wifi network
    int32_t simOperator;        // enum SIM_OPERATOR
} SysNetInfo;

typedef int32_t (*ReplyCallBack)(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status);
#endif
typedef void (*UrpcLogCallback)(const char *moduleName, uint32_t logLevel, const char *format, ...);
typedef void (*NotifyCallBack)(int32_t requestId, int32_t status, void *arg);
typedef void (*UrpcNotifyNetstatInfo)(UrpcNetStat *netStat, void *arg);

typedef struct {
    char *remoteAddr[URPC_MULTIPATH_MAX_NUMBER];
    uint32_t remoteIpLen[URPC_MULTIPATH_MAX_NUMBER];
    uint16_t remotePort[URPC_MULTIPATH_MAX_NUMBER];
    uint32_t remoteIpNum;
    char *localAddr[URPC_MULTIPATH_MAX_NUMBER];
    uint32_t localIpLen[URPC_MULTIPATH_MAX_NUMBER];
    uint16_t localPort[URPC_MULTIPATH_MAX_NUMBER];
    uint32_t localIpNum;
    uint32_t remoteId;
    int32_t cellularIndex;
    bool isCellularFailed;
} UrpcIpInfo;

typedef struct {
    int32_t protocol;
    bool isMultipath;
    bool isReconnect;
    UrpcIpInfo ipInfo;
    ConnectCallback callBack;
    UrpcProofInfo proofInfo;
    bool tlsSwitch;
} UrpcConnectInfo;

#define URPC_RETURN_RETRANS_RESP (-96)
#define URPC_RETURN_PAUSE_RESP (-97)
#define URPC_RETURN_PAUSE_REQ (-98)
#define URPC_RETURN_RETRANS_REQ (-99)
#define URPC_RETURN_CONTINUOUS_ERROR (-100)

enum UrpcTransErrorCode {
    /** Success */
    URPC_TRANS_ERROR_CODE_SUCCESS = 0,
    /** Illegal parameters */
    URPC_TRANS_ERROR_CODE_INVALID_PARAM = -1,
    /** Illegal state */
    URPC_TRANS_ERROR_CODE_INVALID_STATE = -2,
    /** Nullptr error occurred */
    URPC_TRANS_ERROR_CODE_NULL_POINTER = -3,
    /** Posix socket error occurred */
    URPC_TRANS_ERROR_CODE_SOCKET_ERROR = -4,
    /** Inner buffer overflow */
    URPC_TRANS_ERROR_CODE_BUFFER_OVERFLOWED = -6,
    /** Stream receives a FIN and will not receive anymore */
    URPC_TRANS_ERROR_CODE_STREAM_FIN = -7,
    /** Stream receives or sends a RST and will not receive or send anymore */
    URPC_TRANS_ERROR_CODE_STREAM_RESET = -8,
    /** UniTrans protocol encounters an inner error */
    URPC_TRANS_ERROR_CODE_PROTOCOL_ERROR = -10,
    /** EAGAIN */
    URPC_TRANS_ERROR_CODE_EAGAIN = -14,
    /** UniTrans connection is closed by peer */
    URPC_TRANS_ERROR_CODE_CONNECTION_CLOSED_BY_PEER = -15,
    /** Session is closed */
    URPC_TRANS_ERROR_CODE_SESSION_CLOSED = -16,
    /** Stream is closed without error, and fin had been sent by both client
        side and server side */
    URPC_TRANS_ERROR_CODE_STREAM_CLOSED = -17,
    /** Operation is not allowed */
    URPC_TRANS_ERROR_CODE_NOT_ALLOWED = -18,
    /** Stream is closed due to session closed without error, while fin had not
       been sent by both client side and server side, or reset had not been sent
       by either client side or server side */
    URPC_TRANS_ERROR_CODE_STREAM_CLOSED_INCOMPLETELY = -20,
};

/**
 * connect to a remote URPC server
 * @param[in] info:    infomation needed for connect;
 * Return: >=0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeConnect(UrpcConnectInfo *info);

/**
 * listening by UrpcConnectInfo
 * @param[in] info:    infomation needed for listen;
 * Return: >=0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeListen(UrpcConnectInfo *info);

/**
 * close a specfic session
 * @param[in] sessionId:    session id;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeClose(int32_t sessionId);

/**
 * global level resource release
 */
RPC_EXPORT void UrpcResourceDestroy(void);

/**
 * call remote process
 * @param[in] callBuffer:       parameters for this call;
 * @param[in] replyCallBack:    response callback;
 * @param[in] callBackArg:      callback context;
 * Return: >=0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeCallBuffer(UrpcCallBuffer *callBuffer, ReplyCallBack replyCallBack, void *callBackArg);

/**
 * register a service handler
 * @param[in] serviceInfo:      service information like name and handler;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeRegisterHandler(DComputeServiceInfo *serviceInfo);

/**
 * fall into transport to send all calls of this session
 * @param[in] sessionId:        session id;
 * Return: 0 on success, less than 0 on error.
 */
RPC_EXPORT int32_t DComputeTickCalls(int32_t sessionId, int32_t requestId);

/**
 * remove send node
 * @param[in] sessionId:        session id;
 * @param[in] requestId:        request id;
 */
RPC_EXPORT void UrpcRemoveDataNode(int32_t sessionId, int32_t requestId);

/**
 * remove requestId node
 * @param[in] requestId:        request id;
 */
RPC_EXPORT int32_t UrpcDeleteRequestIdNode(int32_t requestId);

/**
 * opportunity of server to receive request when work on threadless mode
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeTickHandlers(void);

/**
 * enable CPU high performance mode
 */
RPC_EXPORT void DComputeHighPerformance(void);

/**
 * enable call local service instead remote
 */
RPC_EXPORT void DComputeEnableAnyCall(void);

/**
 * server side enable threadpool mode
 * @param[in] coreThreadNum:        core thread number;
 * @param[in] maxThreadNum:         max thread number;
 * @param[in] timeOut:              thread timeout period;
 * @param[in] taskNumPerThread:     max task number per thread;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t DComputeStartThreadPool(uint32_t coreThreadNum, uint32_t maxThreadNum, uint32_t timeOut,
    uint32_t taskNumPerThread);

/**
 * stop all threads
 */
RPC_EXPORT void DComputeStopThreads(void);

/**
 * select transport protocol of URPC
 * @param[in] mtp:      whether use MinTP as transport protocol;
 */
RPC_EXPORT void UrpcSelectProtocol(int32_t mtp);

/**
 * support user defined log function
 * @param[in] userLogCallback:      user defined log callback;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcRegisterLogCallback(UrpcLogCallback userLogCallback);

/**
 * restore default log function
 */
RPC_EXPORT void UrpcRegisterDefaultLog(void);

/**
 * start a new URPC stream
 * @param[in] callBuffer:       parameters for this call;
 * @param[in] replyCallBack:    response callback;
 * @param[in] callBackArg:      callback context;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcSendStreamStartNode(UrpcCallBuffer *callBuffer,
    ReplyCallBack replyCallBack, void *callBackArg);

/**
 * send URPC stream data
 * @param[in] callBuffer:       parameters for this call;
 * @param[in] isLast:           is last;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcSendStreamData(UrpcCallBuffer *callBuffer,
    uint32_t isLast);

/**
 * get and parse stream response
 * @param[in] requestId:        request id;
 * @param[out] buffer:          response data pointer;
 * @param[out] dataLen:         response data lenght;
 * @param[in] timeOut:          timeout period;
 * @param[out] isLast:          whether is last stream fragment;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcGetResponseData(int32_t requestId, uint8_t **buffer, uint32_t *dataLen, uint32_t timeOut,
    uint32_t *isLast);

/**
 * allocate function id for each service handler
 * @param[in] funcInfo:         handler list;
 * @param[in] num:              handler number;
 */
RPC_EXPORT void UrpcRegisterServiceInfo(UrpcFunctionInfo *funcInfo, uint32_t num);

/**
 * get request on server side
 * @param[in] requestId:        request id;
 * @param[out] buffer:          response data pointer;
 * @param[out] dataLen:         response data lenght;
 * @param[out] isLast:          whether is last stream fragment;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcGetRequestData(int32_t requestId, uint8_t **buffer, uint32_t *dataLen, uint32_t *isLast);

/**
 * send stream response
 * @param[in] callBuffer:       response data;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t SendResponseData(UrpcCallBuffer *callBuffer);

/**
 * finish stream response
 * @param[in] callBuffer:       response data;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcSendResponseFinish(UrpcCallBuffer *callBuffer);

/**
 * cancel a specific request
 * @param[in] sessionId:        session id;
 * @param[in] requestId:        request id corresponding to this response;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcCancelRequestId(int32_t sessionId, int32_t requestId);

/**
 * whether enable reconnect and retransfor
 * @param[in] value:            zero turns off and others turn on
 */
RPC_EXPORT void UrpcSetFileRetransSwitch(int32_t value);

/**
 * resource release on disconnect
 * @param[in] sessionId:        session id;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcResolveDisconnectBySid(int32_t sessionId);

/**
 * receive 5G modem information
 * @param[in] info:             detail information;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcNotifyModemInfo(UrpcModemInfo *info);

/**
 * receive network information
 * @param[in] info:             detail information;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcNotifySysNetInfo(SysNetInfo *info);

/**
 * whether enable TLS encryption
 * @param[in] value:            zero turns off and others turn on
 */
RPC_EXPORT void UrpcTlsSwitch(int32_t value);

/**
 * notify request resolve status
 * @param[in] sessionId:        session id;
 * @param[in] requestId:        request id;
 * @param[in] callback:         function to notify application;
 * @param[in] callBackArg:      callback function context;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcRegisterNotifyCallback(int32_t sessionId, int32_t requestId, NotifyCallBack callback,
    void *callBackArg);

/**
 * register network report callback function
 * @param[in] notifyCallback:   function to callback application;
 * @param[in] arg:              callback function context;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcRegisterNetstatCallback(UrpcNotifyNetstatInfo notifyCallback, void *arg);

/**
 * unregister network report callback function
 */
RPC_EXPORT void UrpcUnRegisterNetstatCallback(void);

/**
 * get request progress data
 * @param[in] requestId:        request id;
 * @param[in] stat:             progress data;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcGetProgressStat(int32_t requestId, UrpcTransProgress *stat);

/**
 * clear request progress data
 * @param[in] requestId:        request id;
 */
RPC_EXPORT void UrpcClearProgressStat(int32_t requestId);

/**
 * clear reply callback
 * @param[in] requestId:        request id;
 */
RPC_EXPORT void UrpcDeleteReplyCbByRequestId(int32_t requestId);

/**
 * clear reply callback
 * @param[in] Stub:        stub;
 */
RPC_EXPORT void UrpcDeleteReplyCbByStub(void *Stub);

/**
 * get workerId and tokenId
 * @param[in] callBuffer:       parameters for this call;
 * @param[out] workerId:        workerId;
 * @param[out] tokenId:         tokerId;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcGetWorkerTokenId(UrpcCallBuffer *callBuffer, uint32_t *workerId,
    uint64_t *tokenId);

/**
 * get offset of last request
 * @param[in] callBuffer:       parameters for this call;
 * @param[out] offset:          offset;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcGetRequestOffset(UrpcCallBuffer *callBuffer, uint32_t *offset);

/**
 * pause request
 * @param[in] sessionId:        session id;
 * @param[in] requestId:        request id;
 * Return: 0 on success, other value on error.
 */
RPC_EXPORT int32_t UrpcPauseRequest(int32_t sessionId, int32_t requestId);

/**
 * delete notify callback
 * @param[in] requestId:        request id;
 */
RPC_EXPORT void UrpcDeleteNotifyCbByRequestId(int32_t requestId);

/**
 * send cancel control msg
 * @param[in] sessionId:        session id;
 * @param[in] requestId:        request id;
 */
RPC_EXPORT void UrpcSendCancelData(int32_t sessionId, int32_t requestId);

/**
 * connect cellular net ip
 * @param[in] sessionId:        session id;
 * @param[in] cellularIp:       cellular ip address;
 */
RPC_EXPORT int32_t UrpcTpConnect(int32_t sessionId, const char *cellularIp);

/**
 * connection is or not multi connection with server
 */
RPC_EXPORT bool UrpcIsMultiConnection(void);

#ifdef __cplusplus
}
#endif

#endif /* DCP_RPC_DATA_H */
