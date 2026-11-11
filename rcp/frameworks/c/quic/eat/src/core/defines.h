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

#ifndef EAT_DEFINES_H
#define EAT_DEFINES_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#ifdef WIN32
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#endif
#include "hlist.h"
#include "securec.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_PacketBuffer {
    uint8_t *base;
    uint16_t offset;
    uint16_t length;
} EAT_PacketBuffer;

size_t EAT_GetSupportedVersionNums(void);
uint32_t EAT_GetSupportedVersion(size_t index);
bool EAT_IsSupportedVersion(uint32_t version);

#define EAT_TA_FLAG_FIN 0x01

// RFC 9000 assumes a minimum IP packet size of at least 1280 bytes.
#define EAT_MIN_MTU 1280

// If the MTU is not configured, the MTU is 1280 bytes.
#define EAT_DEFAULT_MTU EAT_MIN_MTU

#define EAT_CRYPTO_RESERVED_LEN 16U
// ipv4 header len 20 + udp header len 8
#define EAT_MIN_V4_HEADER_LEN 28U
// ipv6 min header len 40 + udp header len 8
#define EAT_MIN_V6_HEADER_LEN 48U

#define EAT_QUIC_VERSION_1 EAT_GetSupportedVersion(0)  // First official version
#define EAT_QUIC_VERSION_LATEST EAT_QUIC_VERSION_1

// Maximum number of bytes allowed for a connection ID, defined in RFC9000.
#define EAT_CID_MAX_LEN 20U
#define EAT_CID_MIN_LEN 8U

// The processor id which for this connection work on, use to dispatcher the received packets
#define EAT_CID_PROC_ID_LEN 1U

// The randomness bytes that uses to uniquely identify connections for a single processor.
#define EAT_CID_RANDOM_BYTES_LEN 7U

// Minimum number of bytes allowed for a connection ID.
#define EAT_CID_LEN (EAT_CID_PROC_ID_LEN + EAT_CID_RANDOM_BYTES_LEN)

// The offset bytes of TPGN in a connection ID
#define EAT_CID_TPGN_OFFSET_BYTES 1U

// The length of the stateless reset token.
#define EAT_STATELESS_RESET_TOKEN_LEN 16

// The length of the Retry Token Integrity Tag (AEAD tag).
#define EAT_RETRY_TAG_LEN 16

// Maximum length of Retry Token (per RFC 9000)
#define EAT_MAX_TOKEN_LEN 256

// Retry Pseudo-Packet maximum size for stack buffer allocation
// = ODCID(1+20) + LongHeader(1+4+1+20+1+20) + Token(256) = 324
#define EAT_RETRY_PSEUDO_PKT_MAX_SIZE \
    (1 + EAT_CID_MAX_LEN + 1 + 4 + 1 + EAT_CID_MAX_LEN + 1 + EAT_CID_MAX_LEN + EAT_MAX_TOKEN_LEN)

// The length of the data field in PATH_CHALLENGE and PATH_RESPONSE frames
#define EAT_PATH_CHALLENGE_DATA_SIZE 8

#define EAT_CONNECTION_ID_ACTIVE_COUNT 2

#define EAT_DEFAULT_HANDSHAKE_TIMEOUT_MS 10000U     // 10S
#define EAT_DEFAULT_NETWORK_IDLE_TIMEOUT_MS 30000U  // 30S
#define EAT_DEFAULT_KEEP_ALIVE_INTERVAL_MS 10000U   // 10S

// The default maximum number of received packets that may be processed in a single flush operation.
#define EAT_DEFAULT_MAX_PKTS_PRE_FLUSH_RECV_PROCESS 64U
// The default maximum number of packets that may be sent in a single flush operation.
#define EAT_DEFAULT_MAX_PKTS_PRE_FLUSH_SEND_PROCESS 64U

#define EAT_DEFAULT_PASSIVE_REPORT 10

#define EAT_DEFAULT_TA_BUFFER_THRESHOLD (24 * 1024 * 1024)  // 24M

#define EAT_DEFAULT_INITIAL_SEND_WINDOW (16 * 1024)  // 16K
// Default size of initial flow control window for stream.
#define EAT_STREAM_DEFAULT_RECV_WINDOW (4 * 1024 * 1024)  // 4M

// Minimum size of initial flow control window, for both stream and connection.
#define EAT_MIN_INITIAL_RECEIVE_WINDOW (16U * 1024)  // 16K
// Default size of initial flow control window for connection.
#define EAT_DEFAULT_INITIAL_RECEIVE_WINDOW (16 * 1024 * 1024)  // 16M
// Maximum flow control receive window limits, for both stream and connection.
#define EAT_MAX_INITIAL_RECEIVE_WINDOW (24 * 1024 * 1024)  // 24M
// The default congestion control algorithm
#define EAT_DEFAULT_CONGESTION_CONTROL_ALGORITHM EAT_CONGESTION_CONTROL_CUBIC

// An exponent used to decode the ACK Delay field in the ACK frame, a default value of 3, above 20 are invalid.
#define EAT_DEFAULT_ACK_DELAY_EXPONENT 3ULL
#define EAT_MAX_ACK_DELAY_EXPONENT 20ULL

#define EAT_DEFAULT_ALPN "urma"

//  The default value of the timer granularity is 1 ms.
#define EAT_ALARM_GRANULARITY_US 1000ULL

#define EAT_US_PER_MS 1000ULL
#define EAT_US_PER_SECOND 1000000ULL
#define EAT_NS_PER_SECOND 1000000000ULL

#define EAT_MAX_UDP_PAYLOAD_SIZE 65527
#define EAT_MIN_UDP_PAYLOAD_SIZE 1200

#define EAT_PTO_PACKET_CNT_MAX 2
#define EAT_PTO_TIME_MULTIPLES 4U
#define EAT_HANDSHAKE_PHASE_PTO_TIMEOUT_MS 200U // 200ms

#define EAT_FIRST_SENDING_PACKET_NUMBER 0ULL
#define EAT_MAX_NUMBER_ACK_RANGES 65536ULL

#define EAT_ACK_RANGE_COUNT 2
#define EAT_MAX_VALUE_MAX_ACK_DELAY_MS (16ULL * 1024)  // 16k ms
#define EAT_DEFAULT_MAX_ACK_DELAY_MS 25UL  // ms
#define EAT_DEFAULT_ACK_FREQUENCY 40
#define EAT_DEFAULT_DELAYED_ACK_TIMEOUT_US 10000UL  // micro-second
#define EAT_DEFAULT_ACK_DECIMATION_DELAY_SHIFT 2

#define EAT_DEFAULT_MAX_STREAMS_PER_CONNECTION 100  // Maximum number of open streams per connection.
#define EAT_MAX_INITIAL_STREAMS 0x100000ULL        // RFC 9000: max initial streams is 2^20

#define EAT_MAX_BW_RATE (12 * 1000 * 1000 * 1000ULL)  // 12Gbps Indicates the maximum rate limit in the LDAP scenario.

// transport error codes that can be used in a CONNECTION_CLOSE frame with a type of 0x1c
typedef enum EAT_TransportErrorCode {
    // An endpoint uses this with CONNECTION_CLOSE to signal that the connection is
    // being closed abruptly in the absence of any error.
    EAT_TRANSPORT_ERROR_NO_ERROR = 0,
    // The endpoint encountered an internal error and cannot continue with the connection.
    EAT_TRANSPORT_ERROR_INTERNAL_ERROR = 0x01,
    // The server refused to accept a new connection.
    EAT_TRANSPORT_ERROR_CONNECTION_REFUSED = 0x02,
    // An endpoint received more data than it permitted in its advertised data limits.
    EAT_TRANSPORT_ERROR_FLOW_CONTROL_ERROR = 0x03,
    // An endpoint received a frame for a stream identifier that exceeded its advertised stream limit for the
    // corresponding stream type
    EAT_TRANSPORT_ERROR_STREAM_LIMIT_ERROR = 0x04,
    // An endpoint received a frame for a stream that was not in a state that permitted that frame.
    EAT_TRANSPORT_ERROR_STREAM_STATE_ERROR = 0x05,
    // (1) An endpoint received a STREAM frame containing data that exceeded the previously established final size,
    // (2) an endpoint received a STREAM frame or a RESET_STREAM frame containing a final size that was lower than
    // the size of stream data that was already received, or (3) an endpoint received a STREAM frame or
    // a RESET_STREAM frame containing a different final size to the one already established
    EAT_TRANSPORT_ERROR_FINAL_SIZE_ERROR = 0x06,
    // An endpoint received a frame that was badly formatted -- for instance, a frame of an unknown type or an ACK frame
    // that has more acknowledgment ranges than the remainder of the packet could carry.
    EAT_TRANSPORT_ERROR_FRAME_ENCODING_ERROR = 0x07,
    // An endpoint received transport parameters that were badly formatted, included an invalid value, omitted a
    // mandatory transport parameter, included a forbidden transport parameter, or were otherwise in error
    EAT_TRANSPORT_ERROR_TRANSPORT_PARAMETER_ERROR = 0x08,
    // The number of connection IDs provided by the peer exceeds the advertised active_connection_id_limit.
    EAT_TRANSPORT_ERROR_CONNECTION_ID_LIMIT_ERROR = 0x09,
    // An endpoint detected an error with protocol compliance that was not covered by more specific error codes.
    EAT_TRANSPORT_ERROR_PROTOCOL_VIOLATION = 0x0a,
    // A server received a client Initial that contained an invalid Token field.
    EAT_TRANSPORT_ERROR_INVALID_TOKEN = 0x0b,
    // The application or application protocol caused the connection to be closed.
    EAT_TRANSPORT_ERROR_APPLICATION_ERROR = 0x0c,
    // An endpoint has received more data in CRYPTO frames than it can buffer.
    EAT_TRANSPORT_ERROR_CRYPTO_BUFFER_EXCEEDED = 0x0d,
    // An endpoint detected errors in performing key updates;
    EAT_TRANSPORT_ERROR_KEY_UPDATE_ERROR = 0x0e,
    // An endpoint has reached the confidentiality or integrity limit for the AEAD algorithm used by the given
    // connection
    EAT_TRANSPORT_ERROR_AEAD_LIMIT_REACHED = 0x0f,
    // An endpoint has determined that the network path is incapable of supporting. An endpoint is unlikely to receive a
    // CONNECTION_CLOSE frame carrying this code except when the path does not support a large enough MTU.
    EAT_TRANSPORT_ERROR_NO_VIABLE_PATH = 0x10,
    // An endpoint find the tpgn is conflicted
    EAT_TRANSPORT_ERROR_CONFLICT_TPGN_ERROR = 0x11,
} EAT_TransportErrorCode;

typedef enum EAT_StreamErrorCode {
    EAT_STREAM_NO_ERROR = 0,
    EAT_STREAM_CONNECTION_ERROR = 4,
    EAT_STREAM_CANCELLED = 6,
    EAT_STREAM_ERROR_EMPTY_STREAM_FRAME_NO_FIN = 50,
    EAT_STREAM_ERROR_RECEIVED_TOO_MUCH_DATA = 59,
    EAT_STREAM_ERROR_TOO_MANY_DATA_INTERVALS = 93,
    EAT_STREAM_ERROR_SEQUENCER_INVALID_STATE = 95,
    EAT_STREAM_ERROR_LENGTH_OVERFLOW = 98,
    EAT_STREAM_ERROR_DATA_BEYOND_CLOSE_OFFSET = 129,
} EAT_StreamErrorCode;

typedef enum EAT_EncryptionLevel {
    EAT_ENCRYPTION_LEVEL_INITIAL = 0,
    EAT_ENCRYPTION_LEVEL_0_RTT = 1,  // 0-rtt
    EAT_ENCRYPTION_LEVEL_HANDSHAKE = 2,
    EAT_ENCRYPTION_LEVEL_1_RTT = 3,  // 1-rtt
    EAT_ENCRYPTION_LEVEL_NUMS,
} EAT_EncryptionLevel;

typedef enum EAT_RetransmissionType {
    EAT_RETRANSMISSION_LOSS = 0,
    EAT_RETRANSMISSION_PTO,
    EAT_RETRANSMISSION_NUMS
} EAT_RetransmissionType;

#define GET_TYPE_BYTES 0xc0
#define TYPE_8_BYTES 0xc0
#define TYPE_4_BYTES 0x80
#define TYPE_2_BYTES 0x40
#define TYPE_1_BYTES 0
#define MAX_8_BYTES 0x3FFFFFFFFFFFFFFF
#define MAX_4_BYTES 0x3FFFFFFF
#define MAX_2_BYTES 0x3FFF
#define MAX_1_BYTES 0x3F
#define HEAD_8_BYTES 0xC000000000000000
#define HEAD_4_BYTES 0x80000000
#define HEAD_2_BYTES 0x4000
#define ALL_4_BYTES 0xFFFFFFFF
#define BITS_8 8
#define BITS_32 32

#define VAR_INT_1_BYTES_UPPER_LIMIT 0x40U
#define VAR_INT_2_BYTES_UPPER_LIMIT 0x4000U
#define VAR_INT_4_BYTES_UPPER_LIMIT 0x40000000UL
#define VAR_INT_8_BYTES_UPPER_LIMIT 0x4000000000000000ULL

static inline uint64_t EAT_Htonll(uint64_t value)
{
    return (((uint64_t)htonl(value & ALL_4_BYTES)) << BITS_32) + (uint64_t)htonl((value >> BITS_32) & ALL_4_BYTES);
}

static inline uint64_t EAT_Ntohll(uint64_t value)
{
    return (((uint64_t)ntohl(value & ALL_4_BYTES)) << BITS_32) + (uint64_t)ntohl((value >> BITS_32) & ALL_4_BYTES);
}

uint16_t EAT_EncodeVariableInt(uint64_t value, EAT_PacketBuffer *b);
uint16_t EAT_DecodeVariableInt(uint64_t *value, EAT_PacketBuffer *b);

static inline uint8_t EAT_VariableIntSize(uint64_t value)
{
    if (value < VAR_INT_1_BYTES_UPPER_LIMIT) {
        return sizeof(uint8_t);
    } else if (value < VAR_INT_2_BYTES_UPPER_LIMIT) {
        return sizeof(uint16_t);
    } else if (value < VAR_INT_4_BYTES_UPPER_LIMIT) {
        return sizeof(uint32_t);
    } else {
        return sizeof(uint64_t);
    }
}

static inline uint8_t *EAT_PacketBufferTail(EAT_PacketBuffer *b)
{
    return b->base + b->offset;
}

static inline uint16_t EAT_PacketBufferLeft(EAT_PacketBuffer *b)
{
    return (uint16_t)(b->length - b->offset);
}

static inline bool EAT_PacketBufferPut(EAT_PacketBuffer *b, uint8_t *data, uint16_t size)
{
    if (memcpy_s(EAT_PacketBufferTail(b), EAT_PacketBufferLeft(b), data, size) != EOK) {
        return false;
    }
    b->offset += size;
    return true;
}

static inline bool EAT_PacketBufferPutU8(EAT_PacketBuffer *b, uint8_t data)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint8_t)) {
        return false;
    }
    uint8_t *p = EAT_PacketBufferTail(b);
    *p = data;
    b->offset += sizeof(uint8_t);
    return true;
}

static inline bool EAT_PacketBufferPutU16(EAT_PacketBuffer *b, uint16_t data)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint16_t)) {
        return false;
    }
    uint16_t *p = (uint16_t *)(void *)EAT_PacketBufferTail(b);
    *p = htons(data);
    b->offset += sizeof(uint16_t);
    return true;
}

static inline bool EAT_PacketBufferPutU32(EAT_PacketBuffer *b, uint32_t data)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint32_t)) {
        return false;
    }
    uint32_t *p = (uint32_t *)(void *)EAT_PacketBufferTail(b);
    *p = htonl(data);
    b->offset += sizeof(uint32_t);
    return true;
}

static inline bool EAT_PacketBufferPutU64(EAT_PacketBuffer *b, uint64_t data)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint64_t)) {
        return false;
    }
    uint64_t *p = (uint64_t *)(void *)EAT_PacketBufferTail(b);
    *p = EAT_Htonll(data);
    b->offset += sizeof(uint64_t);
    return true;
}

static inline bool EAT_PacketBufferPopU8(EAT_PacketBuffer *b, uint8_t *value)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint8_t)) {
        return false;
    }
    *value = *EAT_PacketBufferTail(b);
    b->offset += sizeof(uint8_t);
    return true;
}

static inline bool EAT_PacketBufferPopU16(EAT_PacketBuffer *b, uint16_t *value)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint16_t)) {
        return false;
    }
    *value = ntohs(*(uint16_t *)(void *)EAT_PacketBufferTail(b));
    b->offset += sizeof(uint16_t);
    return true;
}

static inline bool EAT_PacketBufferPopU32(EAT_PacketBuffer *b, uint32_t *value)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint32_t)) {
        return false;
    }
    *value = ntohl(*(uint32_t *)(void *)EAT_PacketBufferTail(b));
    b->offset += sizeof(uint32_t);
    return true;
}

static inline bool EAT_PacketBufferPopU64(EAT_PacketBuffer *b, uint64_t *value)
{
    if (EAT_PacketBufferLeft(b) < sizeof(uint64_t)) {
        return false;
    }
    *value = EAT_Ntohll(*(uint64_t *)(void *)EAT_PacketBufferTail(b));
    b->offset += sizeof(uint64_t);
    return true;
}

#ifdef __cplusplus
}
#endif
#endif