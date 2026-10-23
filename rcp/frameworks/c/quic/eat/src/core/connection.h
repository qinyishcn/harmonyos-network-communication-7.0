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

#ifndef EAT_CONNECTION_H
#define EAT_CONNECTION_H

#include <stdint.h>
#include <stdbool.h>

#include "connection_id.h"
#include "crypto.h"
#include "defines.h"
#include "hlist.h"
#include "packet.h"
#include "platform_mutex.h"
#include "receiver.h"
#include "sender.h"
#include "transport_parameters.h"
#include "binding.h"

#include "cache.h"
#include "mtu_discover.h"
#include "hash_map.h"
#include "stream_id_manager.h"

#ifdef __cplusplus

using std::atomic_uint;

extern "C" {
#endif

#define EAT_CONN_CLOSE 0U
#define EAT_CONN_CONNECTED 1U
#define EAT_MAX_PKT_COUNT_WITH_NO_RETRANS_FRAMES 19
#define LONG_HDR_PROTECT_BITMASK 0x0F
#define SHORT_HDR_PROTECT_BITMASK 0x1F

typedef struct EAT_Config EAT_Config;
typedef struct EAT_Stream EAT_Stream;

typedef struct EAT_ConnState {
    union {
        uint32_t flags;
        struct {
            uint32_t isConnectStart : 1;  // connection has processed connecting
            uint32_t isConnected : 1;     // connection was established

            uint32_t isClosedByApp : 1;     // close was triggered by application.
            uint32_t isClosedByLocal : 1;   // closed by local-side.
            uint32_t isClosedByPeer : 1;    // closed by peer-side.
            uint32_t isCloseFrameSent : 1;  // Close Frame is Sent.
        };
    };

    uint64_t timeOfStartConnection;           // Time that start the connection.
    uint64_t timeOfLastReceivedPacket;        // Time that last packet is received for this connection.
    uint64_t timeOfLastSentPacket;            // Time that the first packet gets sent.
    uint64_t timeOfFirstSentPacketAfterRecv;  // Time that the first packet gets sent after the received packet.
    uint64_t timeOfLastSentAck;
    EAT_ErrorCode lastErrorCode;
} EAT_ConnState;

typedef struct EAT_ConnConfig {
    uint32_t handshakeTimeoutMs;
    uint32_t handshakePtoTimeoutMs;
    uint32_t keepAliveTimeoutMs;
    uint32_t keepAliveIntervalMs;
    uint64_t bufferedTaDataThreshold;
    uint64_t receiveWindow;      // receive window of this connection.
    uint16_t maxPacketsPerRecv;  // Maximum number of received packets that may be processed at a single flush operation
    uint16_t maxPacketsPerSend;  // Maximum number of packets to send for each flush operation.
    const char *privateKeyString;
    const char *certString;
    bool certVerifyClient;  // both set on client and server, when client:send cert to server, when server:verify cert
    bool disableEncrypt;    // both set on client and server, default false: encrypt pkt
    EAT_HeadVersion headerVersion;  // both set on client and server, default false: use ietf header type
    uint8_t *session;
    uint32_t sessionLen;
    uint32_t tpgn;
    uint8_t tpgnFlag;  // 0: create 1: join
    bool enableUpdateStats;
    uint32_t processStatsPeriodMs;
    EAT_CongestionControlAlgorithm ccAlgorithm;
    uint64_t powerStartRate;
    uint64_t powerStartBytes;
    uint8_t statsChangeThresholdPercent;  // passive report in the bandwidth or lossRate stats change exceeds threshold.
    bool enableOutOfBand;
    EAT_SavedState savedState;
    UB_Config ubConfig;
    /* experimental fields */
    uint16_t mtu;  // should be set the same value on client and server
    uint32_t initialRecvSeq; // initial receive packet sequence number

    /*
     * ACK_Range维护机制
     * updateRangeWithPeerKnowsLargestAck="true"，通过发送非可重传包确认对端已收到的最大ACK，用于刷新ACK_Range边界
     * updateRangeWithPeerKnowsLargestAck="false"，ACK发送后即丢弃
     */
    bool updateRangeWithPeerKnowsLargestAck;
    bool enableDiscoverMtu; // Indicates whether to enable mtu discover, default: false.
    uint32_t ackFrequency;                    // set ACK packet frequency
    uint32_t granularityTimeUs;               // set alarm granularity us
    uint32_t ackGranularityTimeUs;            // set ack alarm granularity us
    EAT_TransportParameters transportParametersLocal;
    const char *alpn;
    const char *sni;
    /*
    * 0-RTT TP string configuration for resumption
    * String format TP (e.g., "initialMaxData=10485760;initialMaxStreamDataBidiLocal=4194304")
    * Used to restore TP when resuming a 0-RTT connection
    */
    const char *resume_tp_str;
} EAT_ConnConfig;

typedef enum EAT_ConnAlarmType {
    EAT_CONN_ALARM_HANDSHAKE_TIMEOUT = 0,
    EAT_CONN_ALARM_NETWORK_IDLE,
    EAT_CONN_ALARM_KEEP_ALIVE,
    EAT_CONN_ALARM_LOST_DETECTION,
    EAT_CONN_ALARM_ACK_DELAY,
    EAT_CONN_ALARM_PACING,
    EAT_CONN_ALARM_MTU_DISCOVER,
    EAT_CONN_ALARM_REPORT_STATS,
    EAT_CONN_ALARM_CNT
} EAT_ConnAlarmType;

typedef struct EAT_ConnAlarm {
    uint64_t expirationTime;
    void (*onAlarmCb)(EAT_Connection *conn, uint64_t now);
} EAT_ConnAlarm;

typedef struct EAT_KeyPhase {
    uint32_t curOutKeyPhase;     /* key phase used in current sent packets */
    uint32_t nextInKeyPhase;     /* key phase expected in next received packets */
    uint64_t keyPhaseRecvPn;     /* lowest packet number recv with each key phase */
} EAT_KeyPhase;

typedef struct EAT_BaseConnection {
    EAT *eat;
    EAT_Role role;
    EAT_ConnConfig config;
    EAT_TransportParameters transportParametersRemote;
} EAT_BaseConnection;

typedef struct EAT_Connection {
    EAT_BaseConnection base;
    EAT_ConnState state;
    EAT_KeyPhase keyPhase;
    EAT_ConnAlarm alarms[EAT_CONN_ALARM_CNT];
    EAT_MtuDiscovery mtuDiscovery;
    uint8_t processorId;
    EAT_Protocol protocol;
    uint32_t quicVersion;
    // The sequence number to use for the next source CID.
    uint64_t nextSrcCidSequenceNumber;
    // The maximum number of source CIDs to give the peer.
    uint8_t cidLength;
    uint8_t srcCidLimit;
    // Number of source CIDs we currently have cached.
    uint8_t srcCidCount;
    // Number of destination CIDs (non-retired) we currently have cached.
    uint8_t dstCidCount;
    EAT_ConnectionId *srcCid;
    EAT_ConnectionId *dstCid;
    EAT_ConnectionId *originCid;
    EAT_ConnectionId *originDestCid;

    EAT_Crypto crypto;
    EAT_Sender packetSender;
    EAT_Receiver packetReceiver;
    Hlist datagramList;
    int32_t upLinkRate;    // The uplink estimate bandwidth from 5G modem. Unit: Bps
    int32_t downLinkRate;  // The downlink estimate bandwidth from 5G modem. Unit: Bps
    int32_t bufStatus;     // Indicate the percentage of currently occupied buffers. Unit: %
    EAT_FrameType abnormalFrame;  // type of frame that triggered the connection error
    uint64_t closeErrorCode;
    char *closeDetail;
    uint32_t closeDetailLen;
    uint8_t *timeWaitPkt;  // for server, after close will be in timewait state, may resend this packet
    uint16_t timeWaitPktLen;

    EAT_Binding *binding;
    EAT_ConnectionNotifier notifier;

    uint64_t roundStartTime;

    EAT_Cache freeFrames;
    EAT_Cache freePackets;
    EAT_Cache streamRecvDataBlocks;
    EAT_Cache streamSendDataNodes;
    bool versionNegotiated;

    // 连续发送无可重传帧的报文数
    uint8_t pktCountWithNoRetransFrames;

    // 在发送了最大无可重传帧的数据包之后，将创建一个可重传帧（一个PING）来请求对方的ack。
    // 默认值为EAT_MAX_PKT_COUNT_WITH_NO_RETRANS_FRAMES。
    uint8_t maxPktCountWithNoRetransFrames;

    uint64_t totalPingReceived;
    uint32_t totalCountUpdateStats;
    bool isAtFullBandwidth;

    /* Stream management - Bidirectional streams */
    EAT_StreamIdManager bidirectionalStreamIdManager;
    /* Stream management - Unidirectional streams */
    EAT_StreamIdManager unidirectionalStreamIdManager;

    // Map of stream handle ID to EAT_Stream
    EAT_HashMap streamHandleIdMap;
    // Mutex to modify |streamHandleIdMap| from different threads
    PlatMutex streamHandleIdMapMutex;

    // Map of stream ID to EAT_Stream
    EAT_HashMap streamIdMap;
    // Mutex to modify |streamIdMap| from different threads
    PlatMutex streamIdMapMutex;

    // Streams that can send or retransmit data
    // TODO(@xyh): Consider whether to remove stream from the list when stream currently doesn't have data to send or
    // retransmit (in MsQUIC, it will not be removed)
    Hlist activeStreamList;

    // Uses atomic variable since self-created streams and peer-created streams may increase this value on different
    // threads
    atomic_uint nextStreamHandleId;

    // NEW_TOKEN: token received from server via NEW_TOKEN frame, used in Initial packet for 0-RTT resumption
    uint8_t *token;
    uint32_t tokenLen;

    // 0-RTT TP compatibility flags (RFC 9000 Section 7.4.1)
    // Set when resumed TP exceeds server's real TP limits
    bool earlyDataFlowControlExceeded;      // initialMaxData exceeded
    bool earlyDataStreamLimitExceeded;      // initialMaxStreamData* exceeded
    bool earlyDataStreamsLimitExceeded;     // initialMaxStreams* exceeded

    // 0-RTT rejection handling (when server rejects 0-RTT via ssl_early_data_rejected)
    bool earlyDataRejected;                 // 0-RTT was explicitly rejected by server

    // 0-RTT statistics
    bool earlyDataAttempted;            // Whether 0-RTT was attempted
    bool earlyDataAccepted;             // Whether 0-RTT was accepted
    uint64_t earlyDataSentBytes;        // Total bytes sent via 0-RTT
} EAT_Connection;

typedef struct DatagramItem {
    HlistNode node;
    uint16_t dataLen;
    uint8_t data[0];
} DatagramItem;

/*************************************************************
    interfaces for api
*************************************************************/
// Create a connection object
EAT_Connection *EAT_ConnCreate(EAT_Role role, EAT *eat, const EAT_Config *config);
// Destroy a connection object
void EAT_ConnDestroy(EAT_Connection *connection);
// Configurate connection by config
void EAT_ConnSetFromConfig(EAT_Connection *connection, const EAT_Config *config);
// Start connection
bool EAT_ConnStartConnection(EAT_Connection *connection, uint32_t eatVersion);
bool EAT_ValidateTpStringForZeroRtt(const char *s);
// Connection restored
bool EAT_ConnStartRestoreConnection(EAT_Connection *connection, EAT *eat);
// Close connection, |error| is app level error code.
void EAT_ConnCloseConnection(EAT_Connection *connection, uint64_t error, const char *errorDetail);
// Connection Process packets (EAT_ConnOnReceivePackets) that pending in receive buffer
void EAT_ConnProcessReceivedPackets(EAT_Connection *connection);
// Connection Handle Expired Timer
void EAT_ConnProcessExpiredTimer(EAT_Connection *connection);
// Connection execute packet send process
void EAT_ConnFlushPackets(EAT_Connection *connection);
// Next execute time that this connection expected
uint64_t EAT_ConnNextProcessTime(EAT_Connection *connection);

void EAT_ConnCreateStream(EAT_Connection *connection, uint32_t streamHandleId, const EAT_StreamConfig *streamConfig);

void EAT_ConnCreateQuicStream(
    EAT_Connection *connection, EAT_StreamParam *streamParam, const EAT_StreamConfig *streamConfig);
void EAT_ConnSendStream(
    EAT_Connection *connection, EAT_StreamParam *streamParam, uint8_t *data, uint64_t length, bool fin);
void EAT_ConnResetStream(EAT_Connection *connection, EAT_StreamParam *streamParam, uint64_t appError);
void EAT_ConnShutdownStream(
    EAT_Connection *connection, uint64_t streamId, EAT_QuicStreamShutdown shutdown, uint64_t appError);
void EAT_ConnStreamCanRead(EAT_Connection *connection, EAT_StreamParam *streamParam);
void EAT_ConnQuicStreamCanRead(EAT_Connection *connection, uint64_t streamId);

void EAT_ConnOnStreamClosed(EAT_Connection *connection, EAT_Stream *stream);

// Callback when RESET_STREAM frame is received from peer
void EAT_ConnOnStreamResetReceived(EAT_Connection *connection, EAT_Stream *stream);

// Callback when STOP_SENDING frame is received from peer
void EAT_ConnOnStreamStopSendingReceived(EAT_Connection *connection, EAT_Stream *stream);

// Inserts |stream| to |streamHandleIdMap| with mutex protection
bool EAT_ConnInsertToStreamHandleIdMap(EAT_Connection *connection, uint32_t streamHandleId, EAT_Stream *stream);
// Inserts |stream| to |streamIdMap| with mutex protection
bool EAT_ConnInsertToStreamIdMap(EAT_Connection *connection, uint64_t streamId, EAT_Stream *stream);
// Removes stream with |streamHandleId| from |streamHandleIdMap| with mutex protection
void EAT_ConnRemoveFromStreamHandleIdMap(EAT_Connection *connection, uint32_t streamHandleId);
// Removes stream with |streamId| from |streamIdMap| with mutex protection
void EAT_ConnRemoveFromStreamIdMap(EAT_Connection *connection, uint64_t streamId);
// Finds stream by streamId, returns NULL if not found
EAT_Stream *EAT_ConnFindStreamInStreamIdMap(EAT_Connection *connection, uint64_t streamId);

// Send a datagram frame
void EAT_ConnSendDatagram(EAT_Connection *connection, DatagramItem *dataGramItem);

// 判断是否需要主动发送可重传帧（Ping帧）
bool EAT_ConnIsNeedToSendRetransFrames(EAT_Connection *connection);

// 重置计数器：连续发送无可重传帧的报文数
void EAT_ConnResetPktNumWithNoRetransFrames(EAT_Connection *connection);

/*************************************************************
    interfaces for all module
*************************************************************/
static inline bool EAT_ConnIsServer(const EAT_Connection *connection)
{
    return connection->base.role == EAT_SERVER;
}

static inline bool EAT_ConnIsClient(const EAT_Connection *connection)
{
    return connection->base.role == EAT_CLIENT;
}

static inline bool EAT_ConnIsClosed(const EAT_Connection *connection)
{
    return (connection->state.isClosedByLocal == 1U) || (connection->state.isClosedByPeer == 1U);
}

static inline bool EAT_ConnIsHandshakeCompleted(const EAT_Connection *connection)
{
    return connection->state.isConnected == 1U;
}

static inline bool EAT_ConnIsPeerCompleteAddressValidation(const EAT_Connection *connection)
{
    // assume clients validate the server's address implicitly.
    if (connection->base.role == EAT_SERVER) {
        return true;
    } else {
        return connection->state.isConnected == 1U ||
               connection->packetSender.sentManager.largestAckedPackets[EAT_PKT_NUM_SPC_HANDSHAKE] != UINT64_MAX;
    }
}

static inline bool EAT_ConnIsCongestionControlEnabled(const EAT_Connection *connection)
{
    return connection->base.config.ccAlgorithm == EAT_CONGESTION_CONTROL_CUBIC ||
           connection->base.config.ccAlgorithm == EAT_CONGESTION_CONTROL_BBR;
}

static inline uint64_t EAT_GetConnDstCid(const EAT_Connection *connection)
{
    if (connection == NULL || connection->dstCid == NULL) {
        return 0;
    }
    return EAT_ConnCidToUint(connection->dstCid);
}

static inline uint64_t EAT_GetConnSrcCid(const EAT_Connection *connection)
{
    if (connection == NULL || connection->srcCid == NULL) {
        return 0;
    }
    return EAT_ConnCidToUint(connection->srcCid);
}

static inline uint64_t EAT_ConnGetMaxAckDelay(const EAT_Connection *connection)
{
    uint64_t delay = connection->packetSender.sentManager.rtt.minRtt >> EAT_DEFAULT_ACK_DECIMATION_DELAY_SHIFT;
    uint64_t ackDelay = EAT_MIN(EAT_DEFAULT_DELAYED_ACK_TIMEOUT_US, delay);
    return EAT_MAX(ackDelay, connection->base.config.ackGranularityTimeUs);
}

void EAT_ConnTearDown(
    EAT_Connection *connection, bool closeFromLocal, bool silentClose, uint64_t error, const char *errorDetail);

// connection alarm operation
void EAT_ConnSetAlarm(EAT_Connection *connection, EAT_ConnAlarmType type, uint64_t expirationTime);
void EAT_ConnCancelAlarm(EAT_Connection *connection, EAT_ConnAlarmType type);

static inline EAT_Connection *EAT_ConnectionCast(EAT_BaseConnection *conn)
{
    if (conn == NULL) {
        return NULL;
    }
    return EAT_CONTAINER_OF(conn, EAT_Connection, base);
}



/*************************************************************
    interfaces for Crypto
*************************************************************/
void EAT_ConnSetDefaultEncryptionLevel(EAT_Connection *connection, EAT_EncryptionLevel level);
bool EAT_ConnFillTransportParameters(EAT_Connection *connection, EAT_TransportParameters *param);
bool EAT_ConnOnReceiveTransportParameters(EAT_Connection *connection, EAT_TransportParameters *param);
bool EAT_ConnOnSelectAlpn(EAT_Connection *connection, const EAT_IoVec alpns[], uint32_t alpnCount, uint32_t *whichOne);
void EAT_ConnOnHandshakeComplete(EAT_Connection *connection);
void EAT_ConnSendCryptoStreamData(EAT_Connection *connection);

/*************************************************************
    interfaces for stream management
*************************************************************/
// Mark all stream data for retransmission when 0-RTT is rejected
void EAT_ConnMarkAllStreamDataForRetransmit(EAT_Connection *connection);

// Handle Retry packet received - reset state and regenerate Initial keys
void EAT_ConnOnRetryReceived(EAT_Connection *connection, const uint8_t *newDcid, uint8_t newDcidLen);

/*************************************************************
    interfaces for sender packer sentManager
*************************************************************/
bool EAT_ConnIsEncryptionKeyAvailable(EAT_Connection *connection, EAT_EncryptionLevel level);
bool EAT_ConnOnCryptoFrameLost(EAT_Connection *connection, const EAT_CryptoFrame *frame);
void EAT_ConnOnPacketSerialized(EAT_Connection *connection, const EAT_SerializedPacket *packet);
void EAT_ConnOnPacketSent(EAT_Connection *connection, const EAT_SerializedPacket *packet);
void EAT_ConnOnPacketSentError(EAT_Connection *connection, const EAT_SerializedPacket *packet, EAT_ErrorCode error);
void EAT_ConnSendProbePackets(EAT_Connection *connection, EAT_PacketNumberSpace space);
void EAT_ConnSetLossDetectionAlarm(EAT_Connection *connection, uint64_t now);
void EAT_ConnSetKeepAliveAlarm(EAT_Connection *connection);
void EAT_ConnSetAckAlarm(EAT_Connection *connection);
void EAT_ConnSetPacingAlarm(EAT_Connection *connection);
bool EAT_ConnIsPacingAlarmSet(EAT_Connection *connection);
static inline uint16_t EAT_ConnEncryptPacket(EAT_Connection *connection, EAT_ParameterForEncrypt *encryptParam)
{
    if (connection->base.config.disableEncrypt) {
        return encryptParam->plaintextLen;
    }
    return (uint16_t)EAT_CryptoEncryptPacket(&connection->crypto, encryptParam);
}

static inline void EAT_ConnMaybeSendAck(EAT_Connection *connection)
{
    if (EAT_ReceiverHasPacketsToAck(&connection->packetReceiver, connection->roundStartTime)) {
        EAT_SenderSendAck(&connection->packetSender);
    }
}

static inline bool EAT_ConnIsPacingCanSend(EAT_Connection *connection)
{
    uint64_t now = EAT_MAX(connection->roundStartTime, connection->state.timeOfLastReceivedPacket);
    now = EAT_MAX(now, connection->state.timeOfLastSentPacket);
    if (connection->packetSender.sentManager.pacing.idealNextPacketSendTime != 0 &&
        now < connection->packetSender.sentManager.pacing.idealNextPacketSendTime) {
        return false;
    }
    return true;
}

/*************************************************************
    interfaces for receiver unpacker receivedManager
*************************************************************/
bool EAT_ConnIsDecryptionKeyAvailable(EAT_Connection *connection, EAT_EncryptionLevel level);
void EAT_ConnOnFrame(EAT_Connection *connection, const EAT_Frame *frame, EAT_EncryptionLevel level);
bool EAT_ConnOnPacketHeader(EAT_Connection *connection, const uint8_t *srcCid, uint8_t srcCidLen);
void EAT_ConnOnAbnormalFrame(EAT_Connection *connection, EAT_FrameType frameType, const char *errorDetail);
void EAT_ConnInitializeFrameHandler(void);

static inline uint16_t EAT_ConnDecryptPacket(EAT_Connection *connection, EAT_ParameterForEncrypt *encryptParam)
{
    if (connection->base.config.disableEncrypt) {
        return encryptParam->plaintextLen;
    }
    return (uint16_t)EAT_CryptoDecryptPacket(&connection->crypto, encryptParam);
}



static inline bool EAT_ConnUniStreamIsLocalInitialized(EAT_Connection *connection, uint64_t streamId)
{
    // For unidirectional stream, determine if local is the sender
    // Client-initiated uni stream: streamId & 0x1 == 0, client is sender
    // Server-initiated uni stream: streamId & 0x1 == 1, server is sender
    bool isLocalInitiated = ((streamId & 0x1) == (EAT_ConnIsClient(connection) ? 0 : 1));
    return isLocalInitiated;
}

/*************************************************************
    interfaces for io, maybe call from other thread
*************************************************************/
EAT_ErrorCode EAT_ConnOnReceivePackets(EAT_Connection *connection, EAT_Packet *packets[], uint32_t cnt);

void EAT_ConnRestoreOnHandshakeComplete(EAT_Connection *connection);

void EAT_ConnRestoreChangeState(EAT_Connection *connection);

/*************************************************************
    interfaces for stream id Manager
*************************************************************/
void EAT_ConnOnCanCreateNewOutgoingStream(EAT_Connection *connection, bool bidirectional);
void EAT_ConnSendMaxStreams(EAT_Connection *connection, bool bidirectional, uint64_t maxStreams);

#ifdef __cplusplus
}
#endif

#endif
