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

#ifndef URPC_H
#define URPC_H
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <iostream>
#include <unordered_map>
#include <unordered_set>
#include <atomic>
#include <chrono>
#include <deque>
#include <list>
#include <memory>
#include "stdint.h"

#ifndef URPC_DUPLICATE_TYPE
#define URPC_DUPLICATE_TYPE
#ifdef __cplusplus
extern "C" {
#endif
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
#ifdef __cplusplus
}
#endif
#endif

namespace UrpcInternal {
    class MessageOptionInner;
    class RawSyncRequestCmd;
    class RawCallbackRequestCmd;
}

namespace Urpc {
constexpr uint32_t SLEEP_TIME_MAX = 30000;
constexpr uint32_t RECONNECT_TIME_DEFAULT = 10000;
constexpr uint32_t URPC_SGE_NUM = 32;

enum class URPC_STATUS {
    INIT = 0,
    // Session status
    LISTEN_START = 10,
    LISTEN_SUCCESS,
    CONNECT_START,
    CONNECT_SUCCESS,
    CONNECT_CLOSE,
    RECONNECTING = 20,
    // service close,
    CLOSE_START = 100,
    ERROR = 200,
};

enum URPC_MODE {
    URPC_MODE_CLIENT = 0,
    URPC_MODE_SERVER,
    URPC_MODE_SERVER_CLIENT,
};

enum URPC_THREAD_MODEL {
    URPC_THREAD_MODEL_TICK = 0,
    URPC_THREAD_MODEL_THREAD_POOL,
};

struct SessionCallback {
    int32_t (*OnConnected)(int32_t sessionId, int32_t result) = nullptr;
    int32_t (*OnDisconnected)(int32_t sessionId, int32_t errorCode) = nullptr;
    bool (*OnProofVerify)(UrpcProofVerify *proofVerify) = nullptr;
};

struct IpPortProtocol {
    std::string ip;
    uint16_t port;
    URPC_PROTOCOL_TYPE proto;
    struct {
        uint64_t isMultipath : 1;
    };
    uint32_t certificateFlags;
    std::string hostName;
    std::string certificatePath;
    std::string keyPath;

    bool operator < (const IpPortProtocol &other) const
    {
        return proto < other.proto;
    }
    bool operator == (const IpPortProtocol &other) const
    {
        return ip == other.ip && port == other.port && proto == other.proto;
    }
    bool operator != (const IpPortProtocol &other) const
    {
        return !(*this == other);
    }
};

enum NETWORK_STATE {
    NETWORK_NONE,
    NETWORK_WIFI,
    NETWORK_4G,
    NETWORK_5G,
    NETWORK_OTHERS
};

enum SIM_OPERATOR {
    ISP_CHINA_MOBILE,
    ISP_CHINA_UNICOM,
    ISP_OHTERS
};

enum {
    URPC_LOG_LEVEL_OFF     = 0,
    URPC_LOG_LEVEL_FATAL   = 1,
    URPC_LOG_LEVEL_ERROR   = 2,
    URPC_LOG_LEVEL_WARNING = 3,
    URPC_LOG_LEVEL_INFO    = 4,
    URPC_LOG_LEVEL_DEBUG   = 5,
    URPC_LOG_LEVEL_END,
};

struct ConfigCallback {
    int32_t (*OnQueryDnKeeper)(std::vector<IpPortProtocol> *connectionList) = nullptr;
    int32_t (*OnQuerySysNetInfo)(SysNetInfo *netInfo) = nullptr;
    int32_t (*GetSignalStrength)(bool is_cellular) = nullptr;
};

// The following parameters need to be set:
// 1.mode: URPC_MODE_CLIENT or URPC_MODE_SERVER
// 2.model: only support URPC_THREAD_MODEL_TICK
// 3.ip_addr and port: listening IP address and port number of the server
struct urpc_config {
    URPC_MODE mode = URPC_MODE_CLIENT;
    uint32_t sfeature = 0;
    uint32_t cfeature = 0;
    URPC_THREAD_MODEL model = URPC_THREAD_MODEL_TICK;
    uint32_t worker_num = 0;
    uint32_t polling_num = 0;
    IpPortProtocol connection;
    bool retransSwitch = false;
    int32_t reconnectTime = RECONNECT_TIME_DEFAULT;
    bool tlsSwitch = true;
    SessionCallback sessionCallback;
    ConfigCallback configCallback;
};

struct UrpcCtx {
    int32_t requestId;
    void *userCtx;
};

struct RequestCtx {
    void *func;
    void *userCtx;
};

struct StubReply {
    const uint8_t *buf;
    uint32_t len;
    int32_t status;
};

struct StubRequest {
    uint8_t *buf;
    uint32_t len;
    std::string funcName;
    uint32_t priority;
};

struct ServiceMethod {
    std::string funcName;
    void *arg;
    void (*func)(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg);
};

using RawOperator = int32_t (*)(uint8_t* dstBuf, uint32_t offset, uint32_t len, int32_t fd);
struct UrpcSge {
    union {
        uint64_t addr;
        RawOperator read;
    };
    union {
        uint32_t length;
        int32_t fd;
    };
    uint32_t flag;
};

struct UrpcSgl {
    struct UrpcSge sge[URPC_SGE_NUM];
    uint32_t sge_num;
};

struct ConnectData {
    Urpc::URPC_STATUS status;
    Urpc::IpPortProtocol connection;
    std::thread *cellularThread = nullptr;
};

class Instance;
class InstanceBuilder;
class Stub;
class Service;
class ClientStream;
class ServerStream;
class ClientRaw;
class Command;

// Cmd execution status
enum class CMD_STATUS {
    UNINIT = 0,
    INIT,
    EXECUTING,
    EXECUTED,
};

// Cmd Common Data
struct CmdData {
    CMD_STATUS status = CMD_STATUS::UNINIT;
    bool isReply = false;
    std::shared_ptr<Command> cmd;
    std::list<std::shared_ptr<Command>>::iterator cmdIt;
};

/**
 * Managed URPC session
 */
class Session {
public:
    /**
    * Constructed with urpc_config.
    * @param[in] config:    urpc config.
                            For details about the configuration method, see the urpc_config definition;
    */
    explicit Session(urpc_config *config);
    Session(const Session&) = delete;
    Session &operator=(const Session&) = delete;

    /**
    * destructor function.
    */
    virtual ~Session();

    /**
    * Start listening to URPC calls.
    * The listening address is set using urpc_config.
    * Return: 0 on success, other value on error.
    */
    int32_t Listen();

    /**
    * Start connecting to URPC calls.
    * The connecting address is set using urpc_config.
    * Return: 0 on success, other value on error.
    */
    int32_t Connect();

    /**
    * Closes the sessions connected/listened to the Session instance.
    * Return: 0 on success, other value on error.
    */
    int32_t Close();

    /**
    * Get session status
    * Return: For details, see the definition of URPC_STATUS.
    */
    URPC_STATUS GetStatus();

    /**
    * Get session ID that is being connected
    * Return: > 0 on success with meaningful session ID, other value on error.
    */
    int32_t GetSessionId();

    /**
    * Get URPC netstat list.
    * @param[out] netstatList:  URPC netstat list.
                                Data interval: 1s  Max list len: 60;
    * Return: 0 on success, other value on error.
    */
    int32_t GetNetStatList(std::vector<UrpcNetStat> &netstatList);

    /**
    * Get connection
    * Return: For details, see the definition of IpPortProtocol.
    */
    IpPortProtocol GetConnection();

    /**
    * Get session callback
    * Return: For details, see the definition of SessionCallback.
    */
    SessionCallback GetCallback();

    /**
    * Check is session multi connect with server
    * Return: true on multi-connected, false as not.
    */
    bool IsMultiConnection();

private:
    friend class Instance;
    friend class Stub;
    friend class ClientRaw;
    friend class UrpcInternal::RawSyncRequestCmd;
    friend class UrpcInternal::RawCallbackRequestCmd;

    URPC_MODE m_urpcMode = URPC_MODE_CLIENT;
    SessionCallback m_sessionCallback = {};
    IpPortProtocol m_connection = {};
    std::vector<std::string> m_localIp;
    std::mutex m_localIpMutex;
    int32_t m_listenId = 0;
    int32_t m_sessionId = 0;
    int32_t m_reconnectTime = 0;
    std::atomic<int64_t> m_reconnectTimes = {0};
    std::atomic<int64_t> m_retransTimes = {0};
    std::chrono::steady_clock::time_point m_lastNetStatTime = {};
    std::pair<int32_t, int32_t> m_disconnectedData;
    std::atomic<bool> m_isReconnectAble = {false};
    std::atomic<bool> m_isReconnecting = {false};
    std::atomic<bool> m_isDisconnectedAble = {true};
    std::vector<int32_t> m_sessionIdList;
    std::mutex m_sessionIdListMutex;
    std::mutex m_destructorMutex;
    std::deque<UrpcNetStat> m_netStatList;
    std::mutex m_netStatListMutex;
    URPC_STATUS m_status = URPC_STATUS::INIT;
    ConnectCallback m_connectCallback = {};
    bool m_retransSwitch = false;
    std::mutex m_workerMutex;
    bool m_workerThreadSwitch = false;
    std::thread *m_workerThread = nullptr;
    std::thread *m_cellularThread = nullptr;
    std::recursive_mutex m_cmdQueueMutex;
    std::list<std::shared_ptr<Command>> m_cmdQueue;
    std::list<std::shared_ptr<Command>> m_retransCmdQueue;
    std::recursive_mutex m_cmdDataMutex;
    // <stub id, cmd id list>
    std::unordered_map<int32_t, std::unordered_set<int32_t>> m_stubIdToCmdIdMap;
    std::unordered_map<int32_t, std::shared_ptr<CmdData>> m_cmdDataMap;
    ConfigCallback m_configCallback = {};
    SysNetInfo m_sysNet = {};
    std::unordered_map<int32_t, ConnectData> m_connectDataMap;
    std::recursive_mutex m_connectDataMapMutex;
    std::mutex m_statusMutex;
    std::vector<Urpc::IpPortProtocol> m_affinityEatList;
    std::mutex m_affinityEatListMutex;
    bool m_tlsSwitch = true;

    static int32_t OnConnected(int32_t sessionId, int32_t result, void *arg);
    static int32_t OnDisconnected(int32_t sessionId, int32_t errorCode, void *arg);
    static bool OnProofVerify(UrpcProofVerify *proofVerify, void *arg);
    static void Reconnect(int32_t sessionId, int32_t errorCode, Session *session);
    static void UrpcNotifyNetstatInfo(UrpcNetStat *netStat, void *arg);
    static void WorkerThread(Session *session);
    static std::atomic<pthread_t> cellularPid;

    int32_t Connect(const IpPortProtocol &connection);
    int32_t Connect(const std::vector<IpPortProtocol> &connectionList);
    void SetAffinity(const std::vector<IpPortProtocol> &AffinityList, const SysNetInfo &net);
    void SetDisconnectedAble(bool able);
    void CallOnDisconnected();
    int32_t InternalConnect(const std::vector<IpPortProtocol> &connectionList);
    void SetStatus(URPC_STATUS status);
    bool SetCloseStatus();
    int32_t GetLastSessionId();
    void CreateWorkerThread();
    std::mutex &GetWorkerLock();
    int32_t AddCmd(int32_t stubId, std::shared_ptr<Command> cmd);
    void AddRetransCmd(std::shared_ptr<Command> cmd);
    std::shared_ptr<Command> GetCmd();
    std::shared_ptr<Command> GetCmdByRequestId(int32_t requestId);
    void SpliceRetransCmdToQueue();
    void ReportAndCleanAll(int32_t errCode);
    void DisconnectReport(int32_t sessionId);
    void CleanByCmdId(int32_t cmdId);
    int32_t CancelByStubId(int32_t stubId);
    int32_t CancelByCmdId(int32_t cmdId);
    int32_t UnlockCancelByCmdId(int32_t cmdId);
    RequestCtx GetCtxByCmdId(int32_t cmdId);
    bool IsCmdReplied(int32_t cmdId);
    void AddRetransTimes();
    bool IsSysNetChange();
    bool IsConnectOk();
    bool IsConnectDataMapEmpty();
    bool IsAllConnectionFailed();
    int32_t GetSuccessOneAndClean(IpPortProtocol &connection, std::vector<int32_t> &cleanList);
    void ConnectByConnection(const IpPortProtocol &connection);
};

/**
 * Configuring the URPC running environment
 */
class Instance {
public:
    /**
    * Constructed with urpc_config.
    * @param[in] config:    urpc config.
                            For details about the configuration method, see the urpc_config definition;
    */
    explicit Instance(urpc_config *config);
    Instance(const Instance&) = delete;
    Instance &operator=(const Instance&) = delete;

    /**
    * destructor function.
    */
    virtual ~Instance();

    /**
    * Instance init
    * Return: 0 on success, other value on error.
    */
    int32_t Init();

    /**
    * Create client session and connect by connection list.
    * @param[in] connectionList: connection list.
                                 Preferentially connect to the Eat protocol.
    * Return: Non-null on success, null on error.
    */
    Session *Connect(std::vector<IpPortProtocol> connectionList);

    /**
    * Get the server session.
      if URPC mode is URPC_MODE_CLIENT return nullptr.
    * Return: Non-null on success, null on error.
    */
    Session *GetSession();

    /**
    * Get the server session status.
      if URPC mode is URPC_MODE_CLIENT return URPC_STATUS::ERROR
    * Return: For details, see the definition of URPC_STATUS.
    */
    URPC_STATUS GetSessionStatus();

    /**
    * Set log level.
    * @param[in] level: log level;
    */
    void SetLogLevel(int32_t level);

private:
    bool IsNetworkAlive();
    void SetAffinity(const std::vector<IpPortProtocol> &connectionList, const IpPortProtocol &successConnection);
    std::vector<std::vector<IpPortProtocol>> GetConnectionListArray(std::vector<IpPortProtocol> connectionList);
    bool ConnectByListArray(Session *session, const std::vector<std::vector<IpPortProtocol>> &connectionListArray);
    
    urpc_config m_config = {};
    std::vector<IpPortProtocol> m_affinityList;
    SysNetInfo m_initialSysNetInfo = {};
    bool m_isSysNetChange = false;
    Session *m_session = nullptr;
    std::thread *m_handleThread = nullptr;
    int32_t *m_handleSwitch = nullptr;
};

/**
 * Instance builder
 */
class InstanceBuilder {
public:
    /**
    * Create an Instance class instance.
    * Return: Non-null on success, null on error.
    */
    static Instance *Create(urpc_config *config);

    /**
    * Destroy an Instance class instance.
    * @param[in] instance:  instance which you need destroy;
    */
    static void Destroy(Instance *instance);
};

/**
 * Stub option
 */
class StubOption {
public:
    /**
    * Set timeout.
    * @param[in] timeOut:   Timeout interval;
    */
    void set_timeout(uint32_t timeOut);

    /**
    * Get timeout.
    * Return: Timeout interval.
    */
    uint32_t GetTimeOut();

private:
    uint32_t m_timeOut = SLEEP_TIME_MAX;
};

/**
 * Message option
 */
class MessageOption {
public:
    /**
    * Constructor for MessageOption.
    */
    MessageOption();

    /**
    * Copy constructor for MessageOption.
    */
    MessageOption(const MessageOption&);

    /**
    * Copy Assignment Operator for MessageOption.
    */
    MessageOption &operator=(const MessageOption&);

    /**
    * Destructor of MessageOption.
    */
    virtual ~MessageOption();

    /**
    * Set resume switch.
    * @param[in] resumeSwitch:   resume switch;
    */
    void SetResumeSwitch(bool resumeSwitch);

    /**
    * Get resume switch.
    * Return: resume switch.
    */
    bool GetResumeSwitch() const;

    /**
    * Set priority.
    * @param[in] priority:   priority;
    */
    void SetPrority(uint32_t priority);

    /**
    * Get priority.
    * Return: priority.
    */
    uint32_t GetPriority() const;

private:
    std::shared_ptr<UrpcInternal::MessageOptionInner> m_inner;
};

/**
 * Async call tag, which is used to obtain the return value of async call.
 */
class AsyncClientTag {
public:
    /**
    * Constructed with Stub.
    * @param[in] stub:  which stub you need to bind;
    */
    explicit AsyncClientTag(Stub *stub);

    /**
    * Set request ID which you want wait reply.
    * @param[in] requestId: request ID;
    */
    void SetRequestId(int32_t requestId);

    /**
    * Get request ID which you set.
    * Return: >= 0 on success with meaningful request ID, other value on error.
    */
    int32_t GetRequestId();

    /**
    * Wait reply.
    * @param[out] reply:    Responses to requests;
    * Return: 0 on success, other value on error on error.
    */
    int32_t Wait(StubReply &reply);

private:
    Stub *m_stub = nullptr;
    int32_t m_requestId = -1;
};

/**
 * Initiate and manage URPC calls.
 */
class Stub {
public:
    Stub();
    /**
    * destructor function.
    */
    virtual ~Stub();

    /**
    * Get the bound session status.
    * Return: For details, see the definition of URPC_STATUS.
    */
    URPC_STATUS GetSessionStatus();

    /**
    * Bind a session.
    * @param[in] session:   session which you want bind;
    * Return: 0 on success, other value on error.
    */
    int32_t SetSession(Session *session);

    /**
    * Get the bound session.
    * Return: Non-null on success, null on error.
    */
    Session *GetSession();

    /**
    * Set stub option.
    * @param[in] option:    option which you want set;
    */
    void SetOption(const StubOption &option);

    /**
    * Cancel all URPC calls initiated through this stub instance.
    * Return: 0 on success, other value on error.
    */
    int32_t Cancel();

    /**
    * Cancel the URPC call corresponding to requestId.
    * @param[in] requestId: request ID which you want cancel;
    * Return: 0 on success, other value on error.
    */
    int32_t Cancel(int32_t requestId);

    /**
    * Pause all URPC calls initiated through this stub instance.
    * Return: 0 on success, other value on error.
    */
    int32_t Pause();

    /**
    * Pause the URPC call corresponding to requestId.
    * @param[in] requestId: requestId ID which you want pause;
    * Return: 0 on success, other value on error.
    */
    int32_t Pause(int32_t requestId);

    /**
    * Initiate a synchronous URPC call.
    * @param[in] request:   Information required by the call;
    * @param[out] reply:    Responses to requests;
    * Return: 0 on success, other value on error.
    */
    int32_t SyncCall(StubRequest request, StubReply &reply);

    /**
    * Initiate a asynchronous URPC call with AsyncClientTag.
    * @param[in] request:   Information required by the call;
    * @param[in] tag:       the tag bound to the stub which used to get the return value;
    * Return: 0 on success, other value on error.
    */
    int32_t AsyncCall(StubRequest request, AsyncClientTag &tag);

    /**
    * Initiate a asynchronous URPC call with ReplyCallBack.
    * @param[in] request:   Information required by the call;
    * @param[in] func:      the function used to get the return value;
    * Return: >= 0 on success with meaningful request Id, other value on error.
    */
    int32_t CallbackCall(StubRequest request, ReplyCallBack func);

    /**
    * Provides a stream instance to initiate URPC streaming requests.
    * Return: Non-null on success, null on error.
    */
    ClientStream *StreamCall();

    /**
    * Provides a raw instance to initiate URPC streaming requests.
    * Return: Non-null on success, null on error.
    */
    ClientRaw *RawCall();

    /**
    * Initiate a asynchronous URPC raw call.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[out] reply:    Responses to requests;
    * Return: 0 on success, > 0 is request id, other value on error.
    */
    int32_t SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply);

    /**
    * Initiate a asynchronous URPC raw call.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[out] reply:    Responses to requests;
    * @param[in] option:   option of the call;
    * Return: 0 on success, > 0 is request id, other value on error.
    */
    int32_t SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply,
        const MessageOption &option);

    /**
    * Initiate a asynchronous URPC raw call.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[out] reply:    Responses to requests;
    * @param[in] requestId: ID of the request to resume;
    * Return: 0 on success, > 0 is request id, other value on error.
    */
    int32_t SyncRawCall(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply, int32_t requestId);

    /**
    * Initiate a synchronous URPC raw call with ReplyCallBack.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[in] func:      the function used to get the return value;
    * @param[in] ctx:       raw call context;
    * Return: 0 on success, other value on error.
    */
    int32_t CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx);

        /**
    * Initiate a synchronous URPC raw call with ReplyCallBack.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[in] func:      the function used to get the return value;
    * @param[in] ctx:       raw call context;
    * @param[in] option:   option of the call;
    * Return: 0 on success, other value on error.
    */
    int32_t CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx,
        const MessageOption &option);

    /**
    * Initiate a synchronous URPC raw call with ReplyCallBack.
    * @param[in] funcName:  Name of the remote method;
    * @param[in] request:   Information required by the call;
    * @param[in] func:      the function used to get the return value;
    * @param[in] ctx:       raw call context;
    * @param[in] requestId: ID of the request to resume;
    * Return: 0 on success, other value on error.
    */
    int32_t CallbackRawCall(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func, RequestCtx ctx,
        int32_t requestId);

    /**
    * Get raw request context by request ID.
    * @param[in] requestId: raw request ID;
    * Return: For details, see the definition of RequestCtx.
    */
    RequestCtx GetCtxByRequestId(int32_t requestId);

    /**
    * Get URPC transmission progress
    * @param[in] requestId:      request id which wants to query;
    * @param[out] tranProgress:  URPC transmission progress;
    * Return: 0 on success, other value on error.
    */
    int32_t GetTransProgress(int32_t requestId, UrpcTransProgress &tranProgress);

    /**
    * Get URPC transmission progress list
    * @param[out] tranProgressList:  URPC transmission progress list available in this stub;
    * Return: 0 on success, other value on error.
    */
    int32_t GetTransProgress(std::vector<UrpcTransProgress> &tranProgressList);

protected:
    int32_t GetSessionId();

private:
    friend class AsyncClientTag;
    friend class ClientRaw;
    static int32_t StubReplyCallBack(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status);
    static int32_t RawReplyCallBack(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status);
    void ReadyToWaitReply(int32_t requestId);
    int32_t WaitReply(StubReply &reply, int32_t requestId);
    bool WriteReply(StubReply reply, int32_t requestId);
    void AddRawRequestCtx(int32_t requestId, RequestCtx ctx);
    void EraseRawRequestId(int32_t requestId);
    bool IsRequestCancel(int32_t requestId);
    int32_t CancelCallbackRequest();
    int32_t CancelRawRequest();
    int32_t TickCalls(int32_t sessionId, int32_t requestId);
    int32_t SyncRawCallIntl(const std::string &funcName, const UrpcSgl &request, UrpcSgl &reply, int32_t requestId,
        const MessageOption &option);
    int32_t CallbackRawCallIntl(const std::string &funcName, const UrpcSgl &request, ReplyCallBack func,
        RequestCtx ctx, int32_t requestId, const MessageOption &option);

    StubOption m_option;
    Session *m_session = nullptr;
    std::unordered_map<int32_t, StubReply> m_replyMap;
    std::mutex m_replyMapMutex;
    std::unordered_map<int32_t, RequestCtx> m_rawRequestIdList;
    std::recursive_mutex m_rawRequestIdListMutex;
    int32_t m_stubId = 0;
};

/**
 * Register and manage URPC handler.
 */
class Service {
public:
    /**
    * add URPC handler to service instance.
    * @param[in] method:    URPC handler;
    */
    void AddMethod(ServiceMethod &method);

    /**
    * Register all URPC handler managed by the service instance.
    * Return: 0 on success, other value on error.
    */
    int32_t RegisterService();

private:
    std::vector<ServiceMethod> m_methodList;
};

/**
 * Client-side stream transmission capability.
   The user is responsible for buffer slicing.
 */
class ClientStream {
public:
    /**
    * Constructing a ClientStream.
    * @param[in] sessionId: Session ID used to send requests;
    * @param[in] option:    Stub option;
    */
    ClientStream(int32_t sessionId, Urpc::StubOption option);

    /**
    * Start upstream/bidirectional stream call.
    * @param[in] funcName:  Name of the remote method;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(const std::string &funcName);

    /**
    * Start downstream call.
    * @param[in] request:   Information required by the call;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(const StubRequest &request);

    /**
    * Send stream data.
    * @param[in] buffer:    Data which you want send;
    * @param[in] len:       Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const uint8_t *buffer, uint32_t len);

    /**
    * Stop stream call.
    * Return: 0 on success, other value on error.
    */
    int32_t Stop();

    /**
    * Get stream reponse data.
    * @param[out] buffer:   Reponse data;
    * @param[out] len:      Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t GetResponse(uint8_t **buffer, uint32_t *dataLen);

private:
    int32_t TickCalls();

    int32_t m_sessionId = -1;
    int32_t m_requestId = -1;
    std::string m_funcName;
    uint32_t m_dataType = URPC_DATA_TYPE_STREAM;
    std::atomic<uint32_t> m_streamIndex = {0};
    Urpc::StubOption m_option;
};

/**
 * Server-side stream transmission capability.
   The user is responsible for buffer slicing.
 */
class ServerStream {
public:
    /**
    * Constructing a ServerStream.
    * @param[in] sessionId: Session ID used to send responses;
    * @param[in] requestId: requestId ID corresponding to stream responses;
    * @param[in] dataType:  stream call type;
                            upstream/bidirectional stream : URPC_DATA_TYPE_STREAM;
                            downstream                    : URPC_DATA_TYPE_SPECIAL_STREAM;
    */
    ServerStream(int32_t sessionId, int32_t requestId, uint32_t dataType);

    /**
    * Send stream data.
    * @param[in] buffer:    Data which you want send;
    * @param[in] len:       Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const uint8_t *buffer, uint32_t len);

    /**
    * Stop stream call.
    * Return: 0 on success, other value on error.
    */
    int32_t Stop();

    /**
    * Get stream request data.
    * @param[out] buffer:   Request data;
    * @param[out] len:      Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t GetRequest(uint8_t **buffer, uint32_t *dataLen);

private:
    int32_t m_sessionId = -1;
    int32_t m_requestId = -1;
    uint32_t m_dataType = URPC_DATA_TYPE_STREAM;
    std::atomic<uint32_t> m_streamIndex = {0};
};

/**
 * Client-side stream transmission capability.
   The Raw class is responsible for buffer slicing.
 */
class ClientRaw {
public:
    /**
    * Constructing a ClientStream.
    * @param[in] sessionId: Session ID used to send requests;
    * @param[in] option:    Stub option;
    * @param[in] stub:      Stub to be bound;
    * @param[in] priority:  priority of the request(0~3)
    */
    ClientRaw(int32_t sessionId, StubOption option, Stub *stub, uint32_t priority);

    /**
    * Constructing a ClientStream.
    * @param[in] sessionId:     Session ID used to send requests;
    * @param[in] requestId:     Session ID used to send requests;
    * @param[in] option:        Stub option;
    * @param[in] stub:          Stub to be bound;
    * @param[in] resumeSwitch:  resume switch;
    * @param[in] priority:  priority of the request(0~3)
    */
    ClientRaw(int32_t sessionId, int32_t requestId, StubOption option, Stub *stub,
        bool resumeSwitch, uint32_t priority);

    /**
    * Start upstream/bidirectional stream call.
    * @param[in] ctx:       Raw call context;
    * @param[in] func:      Callback function for receiving replies.
                            If it is nullptr, you can use GetResponse to get reply;
    * @param[in] funcName:  Name of the remote method;
    * @param[in] totalSize: Total request size;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize);

    /**
    * Start upstream/bidirectional stream call.
    * @param[in] ctx:       Raw call context;
    * @param[in] func:      Callback function for receiving replies.
                            If it is nullptr, you can use GetResponse to get reply;
    * @param[in] funcName:  Name of the remote method;
    * @param[in] totalSize: Total request size;
    * @param[in] buffer:    Data of sge 0;
    * @param[in] len:       Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize,
        const uint8_t *buffer, uint32_t len);

    /**
    * Start upstream/bidirectional stream call.
    * @param[in] ctx:       Raw call context;
    * @param[in] func:      Callback function for receiving replies.
                            If it is nullptr, you can use GetResponse to get reply;
    * @param[in] funcName:  Name of the remote method;
    * @param[in] totalSize: Total request size;
    * @param[in] buffer:    Data of sge 0;
    * @param[in] len:       Data length;
    * @param[in] onError:   Callback function for receiving error codes.;
    * @param[in] onErrorArg:Arg for callback function;
    * @param[in] cmdId:     cmd id of call;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(RequestCtx ctx, ReplyCallBack func, const std::string &funcName, uint32_t totalSize,
        const uint8_t *buffer, uint32_t len, void *onError, void *onErrorArg, int32_t cmdId);

    /**
    * Start downstream call.
    * @param[in] ctx:       Raw call context;
    * @param[in] func:      Callback function for receiving replies.
                            If it is nullptr, you can use GetResponse to get reply;
    * @param[in] request:   Information required by the call;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(RequestCtx ctx, ReplyCallBack func, StubRequest &request);

    /**
    * Start downstream call.
    * @param[in] ctx:       Raw call context;
    * @param[in] func:      Callback function for receiving replies.
                            If it is nullptr, you can use GetResponse to get reply;
    * @param[in] request:   Information required by the call;
    * @param[in] onError:   Callback function for receiving error codes.;
    * @param[in] onErrorArg:Arg for callback function;
    * @param[in] cmdId:     cmd id of call;
    * Return: 0 on success, other value on error.
    */
    int32_t Start(RequestCtx ctx, ReplyCallBack func, const StubRequest &request, void *onError, void *onErrorArg,
        int32_t cmdId);

    /**
    * Send raw data by buf.
    * @param[in] buffer:    Data which you want send;
    * @param[in] len:       Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const uint8_t *buffer, uint32_t len);

    /**
    * Send raw data by buf.
    * @param[in] buffer:    Data which you want send;
    * @param[in] len:       Data length;
    * @param[in] isLast:    If isLast is true, stop raw call after send;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const uint8_t *buffer, uint32_t len, bool isLast);

    /**
    * Send raw data by fd.
    * @param[in] read:      Function for read fd;
    * @param[in] fd:        File descriptor;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const RawOperator read, int32_t fd);

    /**
    * Send raw data by fd.
    * @param[in] read:      Function for read fd;
    * @param[in] fd:        File descriptor;
    * @param[in] isLast:    If isLast is true, stop raw call after send;
    * Return: 0 on success, other value on error.
    */
    int32_t SendData(const RawOperator read, int32_t fd, bool isLast);

    /**
    * Stop raw call.
    * Return: 0 on success, other value on error.
    */
    int32_t Stop();

    /**
    * Get raw reponse data.
    * @param[out] buffer:   Reponse data;
    * @param[out] len:      Data length;
    * Return: 0 on success, other value on error.
    */
    int32_t GetResponse(uint8_t **buffer, uint32_t *dataLen);

    /**
    * Get session id.
    * Return: >= 0 on success with meaningful request ID, other value on error.
    */
    int32_t GetSessionId();

    /**
    * Get request id.
    * Return: >= 0 on success with meaningful request ID, other value on error.
    */
    int32_t GetRequestId();

    /**
    * Get request id.
    * @param[in] errCode:    errCode;
    */
    void ErrorProcess(int32_t errCode);

private:
    static void OnError(int32_t requestId, int32_t status, void *arg);
    void IdMapAndNotifyInit(int32_t requestId, int32_t cmdId, void *onError, void *onErrorArg);
    int32_t ResumeInit(const uint8_t *buffer, uint32_t len, int32_t cmdId, void *onError, void *onErrorArg);
    int32_t SendDataSlice(const uint8_t *buffer, uint32_t len, bool isLast);
    int32_t CheckRawStatus();
    int32_t TickCalls();

    bool m_isCallback = false;
    bool m_resumeSwitch = false;
    int32_t m_sessionId = -1;
    int32_t m_requestId = -1;
    uint32_t m_dataType = URPC_DATA_TYPE_IOSTREAM;
    uint64_t m_tid = 0;
    uint32_t m_wid = 0;
    StubOption m_option;
    Stub *m_stub = nullptr;
    std::string m_funcName;
    std::atomic<int32_t> m_status = {URPC_RETURN_SUCCESS};
    std::atomic<uint32_t> m_streamIndex = {0};
    std::atomic<uint32_t> m_totalSize = {0};
    std::atomic<uint32_t> m_offset = {0};
    std::atomic<uint32_t> m_pauseOffset = {0};
    std::atomic<bool> m_isStartTimeSet = {false};
    std::atomic<bool> m_isSge0Send = {false};
    std::chrono::steady_clock::time_point m_startTime = {};
    uint32_t m_priority = 0;
};

// interface
template <class R>
class Reader {
public:
    virtual bool Read(R **msg) = 0;
    virtual ~Reader() = default;
};

template <class W>
class Writer {
public:
    virtual int32_t Write(W *req) = 0;
    virtual bool WriteDone() = 0;
    virtual ~Writer() = default;
};

class Command {
public:
    virtual int32_t Execute() = 0;
    virtual int32_t GetCmdId() = 0;
    virtual int32_t Reset() = 0;
    virtual void ErrorProcess(int32_t errCode) = 0;
    virtual ~Command() = default;
};
}

namespace UrpcTransform {
using namespace Urpc;
/**
 * receive 5G modem information
 * @param[in] info:             detail information;
 * Return: 0 on success, other value on error.
 */
int32_t UrpcNotifyModemInfo(UrpcModemInfo *info);

/**
 * allocate function ID for each service handler
 * @param[in] funcInfo:         handler list;
 * @param[in] num:              handler number;
 */
void UrpcRegisterServiceInfo(UrpcFunctionInfo *funcInfo, uint32_t num);
}
#endif
