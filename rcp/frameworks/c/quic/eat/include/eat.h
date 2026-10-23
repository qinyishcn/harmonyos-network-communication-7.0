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

#ifndef EAT_EAT_H
#define EAT_EAT_H

#include <stdint.h>
#include <stdbool.h>

#include <netinet/in.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EAT_EXPORT
#define EAT_EXPORT __attribute__((visibility("default")))
#endif

typedef struct EAT EAT;

/*************************************************************
             EAT error code
 *************************************************************/
typedef enum EAT_ErrorCode {
    EAT_ERROR_CODE_SUCCESS = 0,
    EAT_ERROR_CODE_FAILED = -1,
    EAT_ERROR_CODE_INVALID_PARAM = -2,
    EAT_ERROR_CODE_INVALID_STATE = -3,
    EAT_ERROR_CODE_OUT_OF_MEM = -4,
    EAT_ERROR_CODE_CLOSE_FROM_PEER = -5,
    EAT_ERROR_CODE_HANDSHAKE_TIMEOUT = -6,
    EAT_ERROR_CODE_NETWORK_IDLE_TIMEOUT = -7,
    EAT_ERROR_INVALID_FRAME = -8,
    EAT_ERROR_CODE_SEND_PENDING = -9,
    EAT_ERROR_CODE_FINALIZE_PENDING = -10,
    EAT_ERROR_CODE_NETWORK_UNREACHABLE = -11,
    EAT_ERROR_CODE_ENCRYPT_ERROR = -12,
    EAT_ERROR_CODE_BUFFER_TOO_SMALL = -13,
    EAT_ERROR_CODE_NOT_FOUND = -14,
    EAT_ERROR_CODE_EAGAIN = -15,
    EAT_ERROR_CODE_CANCELED_BY_USER = -16,
    EAT_ERROR_CODE_CONFLICT_TPGN = -17,
    EAT_ERROR_CODE_STREAM_CLOSED = -18,
    EAT_ERROR_CODE_STREAM_PEER_SEND_ABORTED = -19,
    EAT_ERROR_CODE_STREAM_PEER_RECEIVE_ABORTED = -20,
} EAT_ErrorCode;

/*************************************************************
             EAT log APIs
 *************************************************************/
typedef enum EAT_LogLevel {
    EAT_LOG_LVL_DETAIL = 0,
    EAT_LOG_LVL_INFO,
    EAT_LOG_LVL_WARNING,
    EAT_LOG_LVL_ERROR,
    EAT_LOG_LVL_FATAL,

    EAT_LOG_LVL_MAX
} EAT_LogLevel;

EAT_EXPORT EAT_ErrorCode EAT_LogSetLevel(EAT_LogLevel level);
EAT_EXPORT void EAT_LogSetOutputFunc(void (*outputFunc)(EAT_LogLevel level, const char *logStr));

/*************************************************************
             EAT protocol APIs
 *************************************************************/
typedef enum EAT_Role { EAT_UNDEFINED = 0, EAT_LISTENER = 1, EAT_CLIENT = 2, EAT_SERVER = 3 } EAT_Role;

typedef union EAT_Addr {
    struct sockaddr ip;
    struct sockaddr_in ipv4;
    struct sockaddr_in6 ipv6;
} EAT_Addr;

typedef struct EAT_Route {
    EAT_Addr localAddress;
    EAT_Addr remoteAddress;
} EAT_Route;

typedef enum EAT_Ecn {
    ECN_NON_ECT = 0x0,  // Non ECN-Capable Transport, Non-ECT
    ECN_ECT_1 = 0x1,    // ECN Capable Transport, ECT(1)
    ECN_ECT_0 = 0x2,    // ECN Capable Transport, ECT(0)
    ECN_CE = 0x3        // Congestion Encountered, CE
} EAT_Ecn;

typedef struct EAT_Packet {
    EAT_Route route;  // where this packet received from
    uint16_t length;  // packet data length in bytes
    uint8_t *buffer;  // point to packet data
    uint8_t ecn;
    struct EAT_Packet *next;  // point next packet received, user can ignore this field and not set it.
} EAT_Packet;

typedef struct CertificateChain {
    const uint8_t *certificate;
    size_t certificateLen;
} CertificateChain;

typedef enum EAT_EarlyDataResult {
    EAT_EARLY_DATA_RESULT_SUCCESS = 0,
    EAT_EARLY_DATA_RESULT_SERVER_REJECT
} EAT_EarlyDataResult;

typedef struct EAT_StreamStats {
    bool hasReceivedAllDataAndFin;
    bool finSent;
    bool resetSent;
    bool resetAcked;
    bool resetReceived;
    uint32_t streamHandleId;
    uint64_t streamId;
    uint64_t createdTime;
    uint64_t totalNonRetransmitBytesSent;
    uint64_t flowcontrolSendLimit;
    uint64_t flowcontrolRecvLimit;
    uint64_t recvBufferBytesUnread;
    uint64_t sendBufferBytesUnsent;
    uint64_t recvFinalSize;
    uint64_t sendFinalSize;
    uint64_t finRecvTime;
} EAT_StreamStats;

typedef struct EAT_Stats {
    EAT_StreamStats streamStats;
} EAT_Stats;

typedef struct EAT_NetWorkStats {
    uint32_t pid;  // Mapping Corresponding Worker
    uint8_t srcCid[20U];
    uint8_t dstCid[20U];
    uint64_t createStartTime;         // Unit:us, Base time for other times
    uint64_t connectionCompleteTime;  // Unit:us

    // connection sender stats
    uint16_t maxPacketLength;
    uint64_t sendWindow;  // Unit: byte
    uint64_t sentBytes;
    uint32_t sendFlags;

    // connection rtt stats
    uint32_t latestRtt;     // Unit: us
    uint32_t smoothedRtt;   // Unit: us
    uint32_t previousSRtt;  // Unit: us
    uint32_t minRtt;        // Unit: us
    uint32_t maxRtt;        // Unit: us

    // connection sent manager stats
    uint64_t inFlightBytes;
    uint16_t ptoCount;

    // connection cc sender stats
    uint8_t ccAlgorithm;

    uint64_t totalBytesSent;
    uint64_t totalBytesAcked;
    uint64_t totalBytesLost;
    uint64_t totalBytesSentAtLastAckedPacket;
    uint64_t lastAckedPacketSentTime;  // Unit: us
    uint64_t lastAckedPacketAckTime;   // Unit: us
    uint64_t lastSentPacket;
    uint64_t lastAckedPacket;
    uint64_t lastRecvPacket;
    bool isAppLimited;
    uint64_t bandwidth;         // Indicates the bandwidth evaluated by the bbr. Unit: bit/s
    uint64_t samplerBandwidth;  // Sampling value of the bandwidth.
    uint8_t mode;
    uint64_t currentBytesLost;
    uint64_t currentBytesAcked;
    uint64_t recoveryWindow;   // Unit: bytes
    uint64_t minRttTimestamp;  // Unit: us
    float pacingGain;
    float cwndGain;
    bool isAtFullBandwidth;
    bool lastSampleIsAppLimited;
    bool hasNonAppLimitedSample;
    uint64_t totalBytesLostBefore;
    uint64_t totalBytesAckedBefore;
    bool exitStartupDueToLoss;
    uint64_t exitProbeRttAt;  // Unit: us
    uint64_t initCwnd;        // Unit: bytes
    uint64_t minCwnd;         // Unit: bytes
    uint64_t maxCwnd;         // Unit: bytes
    uint64_t pacingRate;      // Unit: bytes/s
    uint64_t cwnd;            // Unit: bytes
    uint64_t lastPassiveReportBandwidth;
    float lastPassiveReportLossRate;
    uint64_t lastPassiveSmoothedRtt; // Unit: us
    float lossRate;           // AckRate = 1 - lossRate

    // Instantaneous value. The uplink estimate bandwidth from 5G modem. Unit: Bps
    uint64_t upLinkRate;
    // Instantaneous value. The downlink estimate bandwidth from 5G modem. Unit: Bps
    uint64_t downLinkRate;
    // Instantaneous value. Indicate the percentage of currently occupied buffers. Unit: %
    int32_t bufStatus;

    uint64_t multiPathBandwidth;  // bandwidth used by the multi path feature. Only bbr and cube are supported.

    // Number of packets that are detected as lost by the loss detection algorithm, Includes PTO retransmission
    uint64_t packetLost;
    uint64_t totalPingReceived;    // Number of times that PING frame is received.
    uint64_t currentBandwidth;     // Unit: bit/s
    uint64_t packetRetransmitted;  // Number of packets retransmitted

    uint64_t rtoPacket;
    float retranRate;
    uint64_t averageBandwidth;      // The average bandwidth within one update cycle. Unit: bit/s
    uint32_t minRttInCycle;         // The min rtt within one update cycle. Unit: us
    uint32_t averageRtt;            // The average rtt within one update cycle. Unit: us
    uint64_t averageInFlightBytes;  // The average inFlightBytes within one update cycle. Unit: byte
    uint64_t packetSentRate;        // The average rate of sending packet within one update cycle. Unit: bit/s
    uint64_t updateTime;            // Indicates the stats updated time. Unit: us

    // 0-RTT stats
    bool earlyDataAttempted;      // Whether 0-RTT was attempted
    bool earlyDataAccepted;        // Whether 0-RTT was accepted
    uint64_t earlyDataSentBytes;   // Total bytes sent via 0-RTT
} EAT_NetWorkStats;

typedef struct EAT_IoVec {
    uint8_t *data;
    uint64_t length;
} EAT_IoVec;

typedef enum EAT_StreamDirection {
    EAT_STREAM_TYPE_BIDIRECTIONAL = 0,
    EAT_STREAM_TYPE_UNIDIRECTIONAL = 1
} EAT_StreamDirection;

typedef struct EAT_StreamConfig {
    // Number of bytes that stream can buffer. When this number is reached, the following EAT_SendStreamData() will
    // return EAT_ERROR_CODE_EAGAIN until some data are ACKed and freed. Configured value should be greater than 16KB.
    uint64_t bufferedDataThreshold;
    // Stream type: bidirectional or unidirectional
    EAT_StreamDirection streamType;
} EAT_StreamConfig;

/**
 * @brief Stream shutdown direction for QUIC stream
 * Used to specify which side of the stream to close.
 * Multiple directions can be combined using bitwise OR.
 * Example: EAT_STREAM_SHUTDOWN_READ | EAT_STREAM_SHUTDOWN_WRITE to close both sides.
 */
typedef enum EAT_QuicStreamShutdown {
    EAT_STREAM_SHUTDOWN_READ = 1 << 0,
    EAT_STREAM_SHUTDOWN_WRITE = 1 << 1,
    EAT_STREAM_SHUTDOWN_BOTH = EAT_STREAM_SHUTDOWN_READ | EAT_STREAM_SHUTDOWN_WRITE,
} EAT_QuicStreamShutdown;

/**
 * @brief Stream info type for EAT_QuicStreamGetInfo
 * Used to query specific information about a QUIC stream
 */
typedef enum EAT_QuicStreamInfoType {
    EAT_STREAM_INFO_TYPE_PEER_SEND_ABORTED_ERROR = 0,
    EAT_STREAM_INFO_TYPE_PEER_RECEIVED_ABORTED_ERROR,
    EAT_STREAM_INFO_TYPE_MAX,
} EAT_QuicStreamInfoType;

typedef struct EAT_QuicStreamInfo {
    EAT_QuicStreamInfoType type;
    union {
        struct {
            uint64_t appError;
        } peerSendAbortedError;
        struct {
            uint64_t appError;
        } peerReceivedAbortedError;
    } data;
} EAT_QuicStreamInfo;

typedef struct EAT_StreamData {
    EAT_IoVec *iov;   // contains the addresses and lengths of data segments received
    uint32_t iovLen;  // size of |iov| array
    bool fin;         // indicates whether this is the last data on this stream
} EAT_StreamData;

typedef struct EAT_ApiEventHandler {
    // verify certChain
    EAT_ErrorCode (*onCertificateVerify)(
        EAT *eat, void *user, const CertificateChain *certChain, uint32_t certChainCnt);
    // client ssl received tickets and saved session for resumed
    bool (*onNewSession)(EAT *eat, uint8_t *session, int sessionLen);
    // handshake is successfully completed and connection is established.
    void (*onConnected)(EAT *eat, void *user);
    // unrecoverable connection error.
    void (*onError)(EAT *eat, void *user, EAT_ErrorCode errCode, const char *errDetail);
    // the connection is closed, called after EAT_ConnFinalize is invoked by app.
    void (*onClosed)(EAT *eat, void *user);
    // listener accept new eat connection
    EAT_ErrorCode (*onAccept)(EAT *listener, EAT *server, void *user, EAT_Route *route);
    // server receive alpn from client, and user select an alpn (who's index is |selectedAlpn|) to use.
    // return EAT_ERROR_CODE_SUCCESS when operation success.
    EAT_ErrorCode (*onSelectAlpn)(
        EAT *server, void *user, const EAT_IoVec *alpns, uint32_t alpnCount, uint32_t *selectedAlpn);
    // Notifies user that a stream event happens
    void (*onStreamCreated)(EAT *eat, void *user, uint32_t streamHandleId);
    void (*onStreamEvent)(EAT *eat, void *user, uint32_t streamHandleId, EAT_ErrorCode errCode, const char *errDetail);
    // notify user that there are readable data on stream |streamHandleId|,
    // user can parse stream data according to its format, and
    // return the total size |blocSize| of the current receiving data block in |streamData|.
    // if |onGetStreamDataBlockSize| not NULL, EAT will call |onGetStreamDataBlockSize| before |onReceiveStreamData| to
    // let the user calculate the size in bytes of the current receiving block.
    // and the total data size reported by |onReceiveStreamData| will be |blocSize|.
    // if |onGetStreamDataBlockSize| is NULL, |onReceiveStreamData| will report all readable datas.
    // return 0 is current readable is not enough to calculate block size.
    // return the |blocSize| of the current receiving data block on success.
    uint32_t (*onGetStreamDataBlockSize)(
        EAT *eat, void *user, uint32_t streamHandleId, const EAT_StreamData *streamData);
    // notify user that data |streamHandleId| received on stream |streamHandleId|.
    // return bytes that user consumed form |streamData|.
    uint64_t (*onReceiveStreamData)(EAT *eat, void *user, uint32_t streamHandleId, const EAT_StreamData *streamData);
    // Memory consumption of deleted the datagramList feature.
    // Notify user that a |length| of datagram |data| was received from peer
    void (*onReceiveDatagram)(EAT *eat, void *user, uint8_t *data, uint16_t length);
    // Proactively report the network quality content of the Eat service.
    void (*onNetworkQualityReportedByEvent)(EAT *eat, void *user, EAT_NetWorkStats *stats);

    // client ssl received tickets and saved session for resumed with user object
    bool (*onNewSessionWithUserObj)(EAT *eat, void *user, uint8_t *session, int sessionLen);
    // Notifies user that a QUIC stream is created by peer
    void (*onQuicStreamCreated)(EAT *eat, void *user, uint64_t streamId);
    // Notifies user that a QUIC stream event happens, such as stream closed
    void (*onQuicStreamEvent)(EAT *eat, void *user, uint64_t streamId, EAT_ErrorCode errCode, const char *errDetail);
    // Similar to onGetStreamDataBlockSize, but for QUIC stream identified by streamId
    uint32_t (*onGetQuicStreamDataBlockSize)(EAT *eat, void *user, uint64_t streamId, const EAT_StreamData *streamData);
    // Similar to onReceiveStreamData, but for QUIC stream identified by streamId
    // return bytes that user consumed from |streamData|
    uint64_t (*onReceiveQuicStreamData)(EAT *eat, void *user, uint64_t streamId, const EAT_StreamData *streamData);

    // TP string callback (0-RTT): triggered after handshake complete, TP is serialized to string for persistence
    // Parameters: eat, user, tp_str
    // (string format TP like "initialMaxData=10485760;initialMaxStreamDataBidiLocal=4194304")
    void (*onSaveTpStr)(EAT *eat, void *user, const char *tpStr);

    // NEW_TOKEN frame callback: triggered when server sends NEW_TOKEN frame to client
    // Parameters: eat, user, token (binary token data), tokenLen (token length)
    // Note: User should save the token for use in subsequent connection attempts (for 0-RTT resumption)
    void (*onNewToken)(EAT *eat, void *user, const uint8_t *token, uint32_t tokenLen);

    // 0-RTT result callback: triggered when 0-RTT result is determined (success or rejected)
    // Parameters: eat, user, result (see EAT_EarlyDataResult enum)
    // This callback allows the application to know whether 0-RTT data was accepted by the server
    void (*onEarlyDataResult)(EAT *eat, void *user, EAT_EarlyDataResult result);

    // point to user, user own the object
    void *user;
} EAT_ApiEventHandler;

typedef struct EAT_Buffer {
    uint16_t length;
    uint8_t *buffer;
} EAT_Buffer;

typedef struct EAT_DataPath EAT_DataPath;
typedef struct EAT_Socket EAT_Socket;

typedef struct EAT_SocketCallBacks {
    uint32_t (*recvHandler)(EAT *eat, EAT_Packet *packets[], uint32_t count);
    void (*unreachableHandler)(EAT *eat, EAT_Addr *remoteAddress);
} EAT_SocketCallBacks;

typedef struct EAT_DataPathConfig {
    char *coreMask;  // user MUST ensure that it ends with "\0".
    char *configPath;  // user MUST ensure that it ends with "\0".
    uint16_t mtu;
    bool ownThread;
    unsigned int level;
    void (*logFunc)(unsigned int level, const char *logStr);
    // When the bottom-layer I/O receives packets, if the destination address of the packet does not have a socket, the
    // TPN is found from the upper layer and the UB protocol and socket are created to receive packets.
    int32_t (*handleLookupSocketMiss)(uint32_t srcTpn, uint32_t dstTpn, void **socket);
    bool enableDiscoverMtu; // Indicates whether to enable mtu discover, default: false.
    uint16_t workerCount; // Number of worker threads that are not bound to CPU cores, conflict with coreMask
} EAT_DataPathConfig;

typedef struct EAT_SocketConfig {
    EAT_Addr *localAddress;
    EAT_Addr *remoteAddress;
    EAT_SocketCallBacks callbacks;
    int type;
    void *eat;
    uint16_t srcPort;
    bool isBindSrcPort;
    uint32_t srcTpn;
    int32_t workerIdx;
} EAT_SocketConfig;

typedef enum EAT_IoType {
    EAT_IO_TYPE_SOCKET = 0,
} EAT_IoType;

#define EAT_IO_TYPE_DEFAULT EAT_IO_TYPE_SOCKET

typedef struct EAT_IoOps {
    EAT_ErrorCode (*dataPathInitialize)(EAT_DataPathConfig *config);
    EAT_ErrorCode (*dataPathUnInitialize)();
    EAT_ErrorCode (*createSocket)(EAT_SocketConfig *config, void **newSocket);
    EAT_ErrorCode (*deleteSocket)(void *socket);
    EAT_ErrorCode (*deriveServerSocketFromListenSocket)(void *listenSocket, EAT_Route route, void **newSocket);
    EAT_Buffer *(*allocBuffer)(void *io, uint16_t size);
    void (*freeBuffer)(void *io, EAT_Buffer *buffer);
    void (*freeReceivedPacket)(void *io, EAT_Packet *packet);
    EAT_ErrorCode (*ioSend)(void *io, EAT_Addr remoteAddr, EAT_Buffer *buffer, EAT_Ecn ecn);
    EAT_ErrorCode (*ioFlush)(void *io);
    uint16_t (*getMtu)(void);
    uint16_t (*getLocalPort)(void *io);
    // Obtains the specified io worker from the io worker pool.
    void *(*getWorker)(uint32_t index);
    // Add external execution |context| to |worker|, and |worker| will schedule it periodically.
    // |executionEntry| return false when it's time to exit, and |worker| will remove external execution |context|.
    EAT_ErrorCode (*addExecutionContext)(
        void *worker, void *context, bool (*executionEntry)(void *context, uint64_t timeout, uint64_t *nextTimeout));
    // Delete external execution |context| from |worker|, and |worker| will not schedule it after calling.
    EAT_ErrorCode (*deleteExecutionContext)(void *worker, void *context);
    // wakeup io worker to run external execution context specified by |executionId|.
    void (*wakeupExecutionContext)(void *worker, void *context);

    // Those three apis are only used for IO-no-thread-mode.
    // initialize and get datapath proc context |ctx| to process io for the calling thread.
    // |ctx| will be used as input parameter of |procRunLoopSchedule| and |unInitProc|;
    EAT_ErrorCode (*initAndGetProc)(void **ctx, uint32_t procIndex);
    void (*runProcLoopSchedule)(void *ctx);
    void (*unInitProc)(void *ctx);
    void (*setWorkerIdx)(int32_t worker_idx);
} EAT_IoOps;

void EAT_RegisterIoOps(EAT_IoType opsType, EAT_IoOps *ioOps);
EAT_IoOps *EAT_GetIoOps(EAT_IoType opsType);

typedef void (*EAT_EventWakeFunc)(void *event, EAT *eat);
typedef struct EAT_EventWakeHandler {
    void *event;
    EAT_EventWakeFunc eventWakeHandler;
} EAT_EventWakeHandler;

typedef enum EAT_HeadVersion {
    EAT_HEAD_VERSION_IETF_V1 = 0,  // use header format defined in RFC 9000
    EAT_HEAD_VERSION_V1,           // use EAT private header format
    EAT_HEAD_VERSION_UB,           // use UB common transport header
    EAT_HEAD_VERSION_MAX
} EAT_HeadVersion;

typedef enum EAT_CongestionControlAlgorithm {
    EAT_CONGESTION_CONTROL_CUBIC = 0,
    EAT_CONGESTION_CONTROL_BBR,
    EAT_CONGESTION_CONTROL_NONE,
    EAT_NUM_CONGESTION_CONTROL_TYPES,
} EAT_CongestionControlAlgorithm;

typedef struct EAT_SavedState {
    uint64_t srcCid;
    uint64_t dstCid;
    uint64_t sendPacketNumber;
    uint64_t ackedPacketNumber;
    uint16_t srcPort;
} EAT_SavedState;

typedef struct UB_Config {
    uint32_t srcTpn;
    uint32_t dstTpn;
    uint32_t initialPsn;
    uint64_t timeoutUs;
    int8_t maxTimeoutTimes;
    int8_t timeoutPowerExp;
} UB_Config;

typedef enum EAT_Protocol {
    EAT_PROTOCOL_URMA = 0,      // Default protocol URMA.
    EAT_PROTOCOL_QUIC = 1,      // QUIC protocol.
} EAT_Protocol;

typedef struct EAT_Config {
    uint32_t handshakeTimeoutMs;       // the connection handshake time, default to 10S
    uint32_t handshakePtoTimeoutMs;    // the connection handshake pto time, default to 200ms
    uint64_t bufferedTaDataThreshold;  // the threshold of buffered TA data. default to 24MB
    const char *privateKeyString;  // set EAT client/listener private key (EAT server inherits from EAT listener),
                                   // user MUST ensure that it ends with "\0".
    const char *certString;        // set EAT client/listener cert (EAT server inherits from EAT listener),
                                   // user MUST ensure that it ends with "\0".
    bool certVerifyClient;  // both set on client and server, when client:send cert to server, when server:verify cert
    bool disableEncrypt;    // both set on client and server, default false: encrypt pkt
    EAT_HeadVersion headerVersion;  // both set on client and server, default false: use ietf header type
    uint32_t tpgn;
    uint8_t tpgnFlag;  // 0: create 1: join
    uint8_t *session;
    uint32_t sessionLen;
    bool enableUpdateStats;  // enable or disable update eat statistics, default to false.
    uint32_t processStatsPeriodMs;               // the time to update eat statistics
    EAT_CongestionControlAlgorithm ccAlgorithm;  // the type of congestion control algorithm, default to CUBIC.
    EAT_Route route;
    uint64_t powerStartRate;
    uint64_t powerStartBytes;
    UB_Config ubConfig;
    uint8_t statsChangeThresholdPercent;  // report in the bandwidth or lossRate stats change exceeds threshold.
                                           // default 10, as 10%.
    bool enableOutOfBand;                 // Indicates whether to enable connect restoration, default: false.
    EAT_SavedState *savedState;  // Parameters to be restored during connection restoration, default: random generation.
    bool needDelaySocketCreation;         // When we run the program in common thread mode with UVS, we need to delay
                                           // the creation of socket to the data thread.

    // ACK_Range根据对端已知最大ACK维护机制，默认为true
    bool updateRangeWithPeerKnowsLargestAck;
    bool enableDiscoverMtu; // Indicates whether to enable mtu discover, default: false.
    bool enableBusyPoll;    // whether to make worker enter infinite loop mode
    uint32_t ackFrequency;  // set ACK packet frequency
    uint32_t granularityTimeUs;     // set granularity time us
    uint32_t ackGranularityTimeUs;  // set ack granularity time us

    // Transport parameters provided for users to configure.
    uint32_t keepAliveTimeoutMs;             // maxIdleTimeoutMs, the connection keep-alive time, default to 30S
    uint64_t initialReceiveWindow;           // initialMaxData in QUIC,
                                             // initial receive window of this connection. default to 16MB
    uint64_t initialMaxStreamDataBidiLocal;  // size of the local receive buffer in the bidi-stream,
                                             // the bidi-stream is created by the local end, default to 4M
    uint64_t initialMaxStreamDataBidiRemote; // size of the local receive buffer in the bidi-stream,
                                             // the bidi-stream is created by the remote end, default to 4M
    uint64_t initialMaxStreamDataUni;        // size of the local receive buffer in the uni-stream
                                             // the bidi-stream is created by the remote end, default to 4M
    uint64_t initialMaxStreamsBidi;  // number of bidi-streams that can be created by the remote end, default to 100
    uint64_t initialMaxStreamsUni;   // number of uni-streams that can be created by the remote end, default to 100

    const char *alpn; // Application Layer Protocol, for example, urma, or self-defined, default value is "urma".
                       // alpn use commas(,) to separate supported protocols, for example "urma" or "urma, self-defined".
    EAT_Protocol protocol;
    const char *sni;  // sni is the value sent in TLS SNI, only client needs config SNI.

    /*
    * 0-RTT TP string configuration for resumption
    * String format TP (e.g., "initialMaxData=10485760;initialMaxStreamDataBidiLocal=4194304")
    * Used to restore TP when resuming a 0-RTT connection
    */
    const char *resume_tp_str;

    // Token configuration for 0-RTT resumption
    // Token received from server via NEW_TOKEN frame, used in Initial packet's retry token field
    uint8_t *token;
    uint32_t tokenLen;
} EAT_Config;

/*************************************************************
             EAT protocol APIs:   Northbound interfaces
 *************************************************************/

/**
 * @brief Get default value of EAT_Config.
 * @param config EAT_Config object.
 */
EAT_EXPORT void EAT_ConfigGetDefault(EAT_Config *config);

/**
 * @brief Create an EAT instance.
 * @param role the role of eat instance.
 * @return EAT instance
 */
EAT_EXPORT EAT *EAT_Create(EAT_Role role);

/**
 * @brief Destroy an EAT instance.
 * @param eat the EAT instance to destroy.
 * @return none.
 */
EAT_EXPORT void EAT_Destroy(EAT *eat);

/**
 * @brief Initialize EAT. For listener, start waiting and accept connections.
 *        For clients and servers, start do connecting handshake.
 * @param eat EAT instance.
 * @param eventHandler handler interfaces implemented by user application to be notified by eat when some events
 *                     happened.
 * @param ioOps handler interfaces io.
 * @param wakeHandler handler interfaces implemented by user application to be notified by eat
 *                    that eat should be wakeup and call EAT_MainProcess().
 * @param config Configuration of this eat instance.
 * @note EAT_Finalize() must be called if Initialize() is successful.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_Initialize(EAT *eat, const EAT_ApiEventHandler *eventHandler, const EAT_IoOps *ioOps,
    const EAT_EventWakeHandler *wakeHandler, const EAT_Config *config);

/**
 * @brief Shutdown EAT. For listener, stop waiting and accept connections.
 *        For clients and servers, close connection.
 * @param eat EAT instance.
 * @param savedState EAT Saved state on exit.
 * @note User should wait the EAT_ApiEventHandler.onClosed callback before destruct eat if EAT_Finalize() is successful.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_Finalize(EAT *eat, EAT_SavedState *savedState);

/**
 * @brief Execute EAT protocol processes (received packets, tasks, alarms, send packets).
 * @param eat EAT instance.
 * @param currentTimeUs Current time in microseconds.
 * @param nextTimerUs nextTimerUs offer next delta time to call EAT_MainProcess, can be NULL.
 * @note User SHOULD NOT call EAT_MainProcess any more once it returns error.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_MainProcess(EAT *eat, uint64_t currentTimeUs, uint64_t *nextTimerUs);

/**
 * @brief Creates a new EAT stream
 * @param eat EAT instance.
 * @param streamConfig configuration used to create the stream
 * @param streamHandleId handle ID of the stream
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_CreateStream(EAT *eat, const EAT_StreamConfig *streamConfig, uint32_t *streamHandleId);

/**
 * @brief Sends data through EAT streams corresponding to |streamHandleId|
 * @param eat EAT instance.
 * @param streamHandleId handle ID of the stream
 * @param ioVec contains the addresses and lengths of data segments to send
 * @param ioVecCount number of |ioVec|
 * @param fin indicates whether this is the last data to send on this stream
 * @note At most 16MB data can be sent in a single call and |ioVecCount| cannot exceed 1024
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_SendStreamData(
    EAT *eat, uint32_t streamHandleId, const EAT_IoVec *ioVec, uint32_t ioVecCount, bool fin);

/**
 * @brief Resets the stream to stop sending and receiving
 * @param eat EAT instance.
 * @param streamHandleId handle ID of the stream
 */
EAT_EXPORT EAT_ErrorCode EAT_ResetStream(EAT *eat, uint32_t streamHandleId);

/**
 * @brief Notifies application that stream data can be read.
 * @param eat EAT instance.
 * @param streamHandleId Handle ID of the stream to read.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_StreamCanRead(EAT *eat, uint32_t streamHandleId);

/**
 * @brief Creates a new EAT quic stream.
 * @param eat EAT instance.
 * @param streamConfig configuration used to create the stream.
 * @param streamId ID of the stream.
 * @param userObject User-defined data pointer to associate with the stream.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_CreateQuicStream(
    EAT *eat, const EAT_StreamConfig *streamConfig, uint64_t *streamId, void *userObject);

/**
 * @brief Sends data through EAT streams corresponding to |streamHandleId|
 * @param eat EAT instance.
 * @param streamId ID of the stream.
 * @param ioVec contains the addresses and lengths of data segments to send.
 * @param ioVecCount number of |ioVec|.
 * @param fin indicates whether this is the last data to send on this stream.
 * @note At most 16MB data can be sent in a single call and |ioVecCount| cannot exceed 1024.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_SendQuicStreamData(
    EAT *eat, uint64_t streamId, const EAT_IoVec *ioVec, uint32_t ioVecCount, bool fin);

/**
 * @brief Resets the stream to stop sending and receiving.
 * @param eat EAT instance.
 * @param streamId ID of the stream.
 * @param appError Application error code to send to peer in the RESET_STREAM frame.
 */
EAT_EXPORT EAT_ErrorCode EAT_ResetQuicStream(EAT *eat, uint64_t streamId, uint64_t appError);

/**
 * @brief Notifies application that stream data can be read.
 * @param eat EAT instance.
 * @param streamId ID of the stream to read.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_QuicStreamCanRead(EAT *eat, uint64_t streamId);

/**
 * @brief Shuts down the specified direction (read or write) of a QUIC stream.
 * @param eat EAT instance.
 * @param streamId ID of the stream to shutdown.
 * @param shutdown Direction to shutdown: EAT_STREAM_SHUTDOWN_READ or EAT_STREAM_SHUTDOWN_WRITE.
 *                 - EAT_STREAM_SHUTDOWN_READ: Close read side, send STOP_SENDING frame to peer.
 *                 - EAT_STREAM_SHUTDOWN_WRITE: Close write side, send RESET_STREAM frame to peer.
 * @param appError Application error code to send to peer in the STOP_SENDING or RESET_STREAM frame.
 *                 Use EAT_STREAM_NO_ERROR (0) if no specific error code is needed.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_ShutdownQuicStream(
    EAT *eat, uint64_t streamId, EAT_QuicStreamShutdown shutdown, uint64_t appError);

/**
 * @brief Gets information about a QUIC stream.
 * @param eat EAT instance.
 * @param streamId Stream ID.
 * @param type Specify the type of info to query.
 * @param streamInfo Pointer to EAT_QuicStreamInfo structure.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_QuicStreamGetInfo(
    EAT *eat, uint64_t streamId, EAT_QuicStreamInfoType type, EAT_QuicStreamInfo *streamInfo);

/**
 * @brief Sets user-defined data for a stream.
 * @param eat EAT instance.
 * @param streamId Stream ID.
 * @param userObject User-defined data pointer to associate with the stream.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_SetQuicStreamUserData(EAT *eat, uint64_t streamId, void *userObject);

/**
 * @brief Sets the buffered data threshold for a stream.
 * @param eat EAT instance.
 * @param streamId Stream ID.
 * @param threshold Buffered data threshold in bytes. Valid range: [64KB, 10MB].
 *        When buffered data exceeds this threshold, EAT_SendQuicStreamData() returns EAT_ERROR_CODE_EAGAIN.
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_SetQuicStreamBufferedDataThreshold(EAT *eat, uint64_t streamId, uint64_t threshold);

/**
 * @brief Gets the direction type of a stream (bidirectional or unidirectional).
 * @param streamId Stream ID.
 * @return EAT_StreamDirection: EAT_STREAM_TYPE_BIDIRECTIONAL or EAT_STREAM_TYPE_UNIDIRECTIONAL.
 */
EAT_EXPORT EAT_StreamDirection EAT_GetQuicStreamDirection(uint64_t streamId);

/**
 * @brief Sends datagram data to peer.
 * @param eat EAT instance.
 * @param buffer datagram data pending to send.
 * @param len length of datagram data to send (max length is 1200B)
 * @return EAT_ErrorCode that indicates the result of this operation.
 */
EAT_EXPORT EAT_ErrorCode EAT_SendDatagram(EAT *eat, const uint8_t *buffer, uint16_t len);

/**
 * @brief printf EAT server get tpgn info. For servers and clients, return tpgn info.
 *        For listener, return tmp result.
 * @param eat EAT instance.
 * @note User should get this info, only if connection is created.
 * @return tpgn ifno(no bigger than UINT32_MAX), or tmp result(0).
 */
EAT_EXPORT uint32_t EAT_TpgnGet(EAT *eat);

/**
 * @brief printf EAT server get tpgnFlag info. For servers and clients, return tpgnFlag info.
 *        For listener, return tmp result.
 * @param eat EAT instance.
 * @return tpgnFlag info(no bigger than UINT8_MAX), or tmp result(0).
 */
EAT_EXPORT uint8_t EAT_TpgnFlagGet(EAT *eat);

/**
 * @brief return EAT role info.
 * @param eat EAT instance.
 * @note User should get this info, only if connection is created.
 * @return EAT role ifno (server, client, listener).
 */
EAT_EXPORT EAT_Role EAT_RoleGet(EAT *eat);

/*************************************************************
             EAT protocol APIs:   Southbound interfaces
 *************************************************************/
/**
 * @brief Put received eat packet in to EAT receive buffer.
 * @param eat EAT instance.
 * @param packets array that contains packets received.
 * @param count |packets| array size.
 * @return packet count that eat accepted.
 */
EAT_EXPORT uint32_t EAT_ReceivePackets(EAT *eat, EAT_Packet *packets[], uint32_t count);

/**
 * @brief Notify EAT that connection peer is unreachable.
 * @param eat EAT instance.
 * @param remoteAddress the address of connection peer.
 * @return none.
 */
EAT_EXPORT void EAT_UnReachable(EAT *eat, EAT_Addr *remoteAddress);

/**
 * @brief Actively obtains the statistics of the EAT.
 * @param eat EAT instance.
 * @param stats EAT Statistics to be assigned
 * @return EAT_ErrorCode Indicates whether the statistics are obtained successfully.
 */
EAT_EXPORT EAT_ErrorCode EAT_GetNetWorkStats(EAT *eat, EAT_NetWorkStats *stats);

/**
 * @brief Get local port of EAT
 * @param eat EAT instance.
 */
EAT_EXPORT uint16_t EAT_LocalPortGet(EAT *eat);

/**
 * @brief Get EAT IO
 * @param eat EAT instance.
 * @return void* eat io
 */
EAT_EXPORT void *EAT_GetIoHandle(EAT *eat);

/**
 * @brief Get the route of EAT
 * @param eat EAT instance.
 * @return EAT_Route* eat route
 */
EAT_EXPORT const EAT_Route *EAT_GetRoute(EAT *eat);

/**
 * @brief Get the rate at which packets are sent for the current EAT.
 * @param eat EAT instance.
 * @return uint64_t packet send rate
 */
EAT_EXPORT uint64_t EAT_GetCurrentPacketSendRate(EAT *eat);

#ifdef __cplusplus
}
#endif

#endif  // EAT_EAT_H