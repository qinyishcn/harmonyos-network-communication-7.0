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

#ifndef EAT_TRANSPORT_PARAMETERS_H
#define EAT_TRANSPORT_PARAMETERS_H

#include <stdint.h>

#include "defines.h"

#ifdef __cplusplus
extern "C" {
#endif

// Transport Parameters
#define EAT_TP_ID_ORIGINAL_DESTINATION_CONNECTION_ID 0x00   // uint8_t[]
#define EAT_TP_ID_IDLE_TIMEOUT 0x01                         // varint
#define EAT_TP_ID_STATELESS_RESET_TOKEN 0x02                // uint8_t[16]
#define EAT_TP_ID_MAX_UDP_PAYLOAD_SIZE 0x03                 // varint
#define EAT_TP_ID_INITIAL_MAX_DATA 0x04                     // varint
#define EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL 0x05   // varint
#define EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE 0x06  // varint
#define EAT_TP_ID_INITIAL_MAX_STREAM_DATA_UNI 0x07          // varint
#define EAT_TP_ID_INITIAL_MAX_STREAMS_BIDI 0x08             // varint
#define EAT_TP_ID_INITIAL_MAX_STREAMS_UNI 0x09              // varint
#define EAT_TP_ID_ACK_DELAY_EXPONENT 0x0A                   // varint
#define EAT_TP_ID_MAX_ACK_DELAY 0x0B                        // varint
#define EAT_TP_ID_DISABLE_ACTIVE_MIGRATION 0x0C             // N/A, zero length value
#define EAT_TP_ID_PREFERRED_ADDRESS 0x0D                    // PreferredAddress
#define EAT_TP_ID_ACTIVE_CONNECTION_ID_LIMIT 0x0E           // varint
#define EAT_TP_ID_INITIAL_SOURCE_CONNECTION_ID 0x0F         // uint8_t[]
#define EAT_TP_ID_RETRY_SOURCE_CONNECTION_ID 0x10           // uint8_t[]

typedef struct EAT_TransportParameters {
    union {
        struct {
            uint32_t retrySourceConnectionId : 1;
            uint32_t initialSourceConnectionId : 1;
            uint32_t activeConnectionIdLimit : 1;
            uint32_t preferredAddress : 1;
            uint32_t disableActiveMigration : 1;
            uint32_t maxAckDelay : 1;
            uint32_t ackDelayExponent : 1;
            uint32_t initialMaxStreamsUni : 1;
            uint32_t initialMaxStreamsBidi : 1;
            uint32_t initialMaxStreamDataUni : 1;
            uint32_t initialMaxStreamDataBidiRemote : 1;
            uint32_t initialMaxStreamDataBidiLocal : 1;
            uint32_t initialMaxData : 1;
            uint32_t maxUdpPayloadSize : 1;
            uint32_t statelessResetToken : 1;
            uint32_t maxIdleTimeoutMs : 1;
            uint32_t originalDestinationConnectionId : 1;
        } isSet;
        uint32_t flags;
    };

    // The value of the |Destination Connection ID| field from the first Initial packet sent by the client.
    // Only sent by server.
    uint8_t originalDestinationConnectionIdLength;
    uint8_t originalDestinationConnectionId[EAT_CID_MAX_LEN];
    // The initial timeout for the idle timeout of the connection.
    uint64_t maxIdleTimeoutMs;
    // Used in verifying the stateless reset scenario.
    // Only sent by server.
    uint8_t statelessResetToken[EAT_STATELESS_RESET_TOKEN_LEN];
    // The maximum UDP payload size, in bytes, the receiver is willing to receive.
    // Valid values are between 1200 and 65527, inclusive.
    uint64_t maxUdpPayloadSize;
    // The initial flow control value of the connection.
    uint64_t initialMaxData;
    // The initial per-stream max data flow control value.
    uint64_t initialMaxStreamDataBidiLocal;
    uint64_t initialMaxStreamDataBidiRemote;
    uint64_t initialMaxStreamDataUni;
    // The initial maximum number of bi-directional streams allowed.
    uint64_t initialMaxStreamsBidi;
    // The initial maximum number of uni-directional streams allowed.
    uint64_t initialMaxStreamsUni;
    // Indicates the exponent used to decode the ACK Delay field in the ACK frame.
    // If not present, a default value of 3 is assumed. Max value 20.
    uint64_t ackDelayExponent;
    // Maximum amount of time in milliseconds by which the endpoint will delay sending acknowledgments.
    // If not present, a default value of 25ms is assumed. Max value 16383ms.
    uint64_t maxAckDelay;
    // Indicates lack of support for connection migration.
    bool disableActiveMigration;
    // The server's preferred address.
    // preferredAddress;
    // Maximum number of connection IDs (only connection IDs sent in NEW_CONNECTION_ID frames) from the peer that an
    // endpoint is willing to store. If this parameter is absent, default to 2.
    uint64_t activeConnectionIdLimit;
    // The value that the endpoint included in the |Source Connection ID| field of the first Initial packet it sends.
    uint8_t initialSourceConnectionIdLength;
    uint8_t initialSourceConnectionId[EAT_CID_MAX_LEN];
    // The value included in the |Source Connection ID| field of a Retry packet it sent.
    // Only sent by server.
    uint8_t retrySourceConnectionIdLength;
    uint8_t retrySourceConnectionId[EAT_CID_MAX_LEN];
} EAT_TransportParameters;

bool EAT_TransportParametersEncode(
    const EAT_TransportParameters *param, uint8_t *buffer, uint16_t bufLen, uint16_t *tpLen);
bool EAT_TransportParametersDecode(EAT_TransportParameters *param, const uint8_t *buffer, uint16_t bufLen);

/* TP string serialization for 0-RTT persistence */
size_t EAT_TransportParametersGetSerializeSize(const EAT_TransportParameters *tp);
bool EAT_TransportParametersSerializeToString(const EAT_TransportParameters *tp, char *buf, size_t bufLen);
bool EAT_TransportParametersParseFromString(EAT_TransportParameters *tp, const char *tpStr);

#ifdef __cplusplus
}
#endif

#endif