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

#ifndef EAT_PACKET_H
#define EAT_PACKET_H

#include <stdint.h>
#include <netinet/in.h>

#include "eat.h"
#include "hlist.h"
#include "defines.h"
#include "frame.h"
#include "packet_number_queue.h"
#include "cache.h"
#include "bandwidth_sampler.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_Binding EAT_Binding;
typedef struct EAT_Connection EAT_Connection;

// The minimum packet length (UDP payload size) of initial packets.
#define EAT_MIN_INITIAL_PACKET_LEN 1200

#define EAT_DEFAULT_PACKET_LEN 1350U

#define EAT_DEFAULT_CID_LEN 8

typedef struct EAT_Buffer EAT_Buffer;

#pragma pack(1)
typedef struct EAT_PacketLongHeader {
    uint8_t packetNumberLen : 2;
    uint8_t rsvBits : 2;
    uint8_t packetType : 2;
    uint8_t fixedBit : 1;  // Must be 1.
    uint8_t isLong : 1;
    uint32_t version;
    uint8_t dstCidLen;
    // This follows the dstCid[0 ... 19].
    // srcCidLen
    // srcCid
} EAT_PacketLongHeader;

typedef struct EAT_PacketShortHeader {
    uint8_t packetNumberLen : 2;
    uint8_t keyPhase : 1;
    uint8_t rsvBits : 2;   // Must be 0
    uint8_t spinBit : 1;
    uint8_t fixedBit : 1;  // Must be 1.
    uint8_t isLong : 1;
    // This follows the dstCid[0 ... 19]. Length depends on connection (recipient of the packet).
    // packetNumber
} EAT_PacketShortHeader;

typedef struct EAT_TPPacketHeader {
    uint8_t packetType : 3;
    uint8_t rsvBits : 5;  // ver/ack/rwnd present bits
    uint8_t dstCid[EAT_DEFAULT_CID_LEN];
    uint8_t srcCid[EAT_DEFAULT_CID_LEN];
    uint32_t psn;  // packet number
    // The followings are ver/ack/rwnd
} EAT_TPPacketHeader;

typedef struct EAT_PacketHeader {
    union {
        struct {
            uint8_t variant : 7;
            uint8_t isLong : 1;
        };

        EAT_PacketLongHeader longHeader;
        EAT_PacketShortHeader shortHeader;
    };
} EAT_PacketHeader;
#pragma pack()

typedef enum EAT_PacketType {
    EAT_PKT_TYPE_INITIAL = 0x00,
    EAT_PKT_TYPE_0_RTT = 0x01,
    EAT_PKT_TYPE_HANDSHAKE = 0x02,
    EAT_PKT_TYPE_RETRY = 0x03,
    EAT_PKT_TYPE_SHORT = 0x04,
    EAT_PKT_TYPE_NUM
} EAT_PacketType;

static inline const char *EAT_PacketTypeToStr(EAT_PacketType type)
{
    switch (type) {
        case EAT_PKT_TYPE_INITIAL:
            return "INITIAL";
        case EAT_PKT_TYPE_0_RTT:
            return "0_RTT";
        case EAT_PKT_TYPE_HANDSHAKE:
            return "HANDSHAKE";
        case EAT_PKT_TYPE_RETRY:
            return "RETRY";
        case EAT_PKT_TYPE_SHORT:
            return "SHORT";
        default:
            return "UNKNOWN";
    }
};

// packet number namespace
typedef enum EAT_PacketNumberSpace {
    EAT_PKT_NUM_SPC_INITIAL = 0,
    EAT_PKT_NUM_SPC_HANDSHAKE = 1,
    EAT_PKT_NUM_SPC_APP_DATA = 2,  // 0-rtt and 1-rtt
    EAT_PKT_NUM_SPC_NUMS,
} EAT_PacketNumberSpace;

#define EAT_MAX_PKT_NUM_SPACE_COUNT (int)EAT_PKT_NUM_SPC_NUMS

#define PACKET_NUMBER_SPACE_FOR_EACH(ITER_) \
    for (EAT_PacketNumberSpace(ITER_) = EAT_PKT_NUM_SPC_INITIAL; (ITER_) < EAT_PKT_NUM_SPC_NUMS; (ITER_)++)

typedef struct EAT_PacketHeaderInfo {
    EAT_PacketType packetType;
    uint32_t version;
    uint8_t packetNumberLen;
    uint64_t packetNumber;
    uint8_t dstCidLen;
    const uint8_t *dstCid;
    uint8_t srcCidLen;
    const uint8_t *srcCid;
    uint64_t retryTokenLen;
    const uint8_t *retryToken;
    uint16_t payloadLength;  // length of the Packet Number Payload fields
    bool isLong;
    bool disableEncrypt;
    uint32_t key_phase;
} EAT_PacketHeaderInfo;

typedef struct EAT_TPPacketHeaderInfo {
    EAT_PacketType packetType;
    uint32_t packetNumber;
    uint8_t dstCid[EAT_DEFAULT_CID_LEN];
    uint8_t srcCid[EAT_DEFAULT_CID_LEN];
} EAT_TPPacketHeaderInfo;

static inline EAT_PacketType EAT_EncryptionLevelToPktType(EAT_EncryptionLevel level)
{
    switch (level) {
        case EAT_ENCRYPTION_LEVEL_1_RTT:
            return EAT_PKT_TYPE_SHORT;
        case EAT_ENCRYPTION_LEVEL_INITIAL:
            return EAT_PKT_TYPE_INITIAL;
        case EAT_ENCRYPTION_LEVEL_HANDSHAKE:
            return EAT_PKT_TYPE_HANDSHAKE;
        case EAT_ENCRYPTION_LEVEL_0_RTT:
            return EAT_PKT_TYPE_0_RTT;
        default:
            return EAT_PKT_TYPE_SHORT;
    }
}

static inline EAT_PacketNumberSpace EAT_PktTypeToPktNumSpace(EAT_PacketType type)
{
    switch (type) {
        case EAT_PKT_TYPE_SHORT:
            return EAT_PKT_NUM_SPC_APP_DATA;
        case EAT_PKT_TYPE_INITIAL:
            return EAT_PKT_NUM_SPC_INITIAL;
        case EAT_PKT_TYPE_HANDSHAKE:
            return EAT_PKT_NUM_SPC_HANDSHAKE;
        case EAT_PKT_TYPE_0_RTT:
        default:
            return EAT_PKT_NUM_SPC_NUMS;
    }
}

static inline EAT_EncryptionLevel EAT_PktTypeToEncryptionLevel(EAT_PacketType type)
{
    switch (type) {
        case EAT_PKT_TYPE_SHORT:
            return EAT_ENCRYPTION_LEVEL_1_RTT;
        case EAT_PKT_TYPE_INITIAL:
        case EAT_PKT_TYPE_RETRY:
            return EAT_ENCRYPTION_LEVEL_INITIAL;
        case EAT_PKT_TYPE_HANDSHAKE:
            return EAT_ENCRYPTION_LEVEL_HANDSHAKE;
        case EAT_PKT_TYPE_0_RTT:
            return EAT_ENCRYPTION_LEVEL_0_RTT;
        default:
            return EAT_ENCRYPTION_LEVEL_1_RTT;
    }
}

static inline EAT_PacketNumberSpace EAT_EncryptionLevelToPktNumSpace(EAT_EncryptionLevel level)
{
    switch (level) {
        case EAT_ENCRYPTION_LEVEL_1_RTT:
        case EAT_ENCRYPTION_LEVEL_0_RTT:
            return EAT_PKT_NUM_SPC_APP_DATA;
        case EAT_ENCRYPTION_LEVEL_INITIAL:
            return EAT_PKT_NUM_SPC_INITIAL;
        case EAT_ENCRYPTION_LEVEL_HANDSHAKE:
            return EAT_PKT_NUM_SPC_HANDSHAKE;
        default:
            return EAT_PKT_NUM_SPC_NUMS;
    }
}

static inline EAT_EncryptionLevel EAT_PktNumSpaceToEncryptionLevel(EAT_PacketNumberSpace space)
{
    switch (space) {
        case EAT_PKT_NUM_SPC_APP_DATA:
            return EAT_ENCRYPTION_LEVEL_1_RTT;
        case EAT_PKT_NUM_SPC_INITIAL:
            return EAT_ENCRYPTION_LEVEL_INITIAL;
        case EAT_PKT_NUM_SPC_HANDSHAKE:
            return EAT_ENCRYPTION_LEVEL_HANDSHAKE;
        default:
            return EAT_ENCRYPTION_LEVEL_NUMS;
    }
}

typedef struct EAT_SerializedPacket {
    union {
        uint16_t flags;
        struct {
            uint16_t hasReTransmittableFrames : 1;
            uint16_t isAckEliciting : 1;
            uint16_t inFlight : 1;
            uint16_t hasTa : 1;
        };
    };

    // used by pending packet list
    HlistNode node;
    // used by unacked packets
    PacketNumberQueueNode unackedNode;

    uint64_t packetNumber;
    // the time that packet was sent and is measured in microseconds .
    uint64_t sentTime;
    bool hasConnectionCloseFrame;

    EAT_EncryptionLevel encryptLevel;
    EAT_Binding *binding;
    EAT_Buffer *encryptedBuffer;
    uint16_t encryptedLen;

    uint8_t frameCount;
    // list element is EAT_Frame
    Hlist retransmittableFrames;
    uint8_t nonRetransmittableFrameCount;

    // If the packet contains an ack frame, this field records the largestedAcked in the ack frame,
    // if without ack frame, this field will be 0.
    uint64_t largestAckedIfContainsAck;

    // If congestion control depend on rate sample module, the field is needed to save packet sent state.
    // If rate sample module no need, this field will be NULL.
    EAT_BandwidthSampleState *packetOutState;

    uint64_t firstSentAfterLoss;
    EAT_Ecn ecn;
    bool isRetransPacket;
} EAT_SerializedPacket;

typedef struct EAT_AckedPacket {
    HlistNode node;
    uint64_t packetNumber;
    uint64_t sentTime;
    uint16_t bytesAcked;
} EAT_AckedPacket;

typedef struct EAT_LostPacket {
    HlistNode node;
    uint64_t packetNumber;
    uint64_t sentTime;
    uint16_t bytesLost;
    EAT_EncryptionLevel encryptLevel;
} EAT_LostPacket;

typedef struct EAT_EcnState {
    bool useEcn;
    uint64_t ect1Bytes[EAT_MAX_PKT_NUM_SPACE_COUNT];
    uint64_t ceBytes[EAT_MAX_PKT_NUM_SPACE_COUNT];
} EAT_EcnState;

EAT_SerializedPacket *EAT_SerializedPacketCreate(EAT_Binding *binding, EAT_Connection *conn);
void EAT_SerializedPacketDelete(EAT_SerializedPacket *pkt, EAT_Connection *conn);
void EAT_SerializedPacketAddFrame(EAT_SerializedPacket *packet, EAT_Frame *frame);

static inline bool EAT_SerializedPacketHasReTransmittableFrames(const EAT_SerializedPacket *packet)
{
    return packet->frameCount > packet->nonRetransmittableFrameCount;
}

#ifdef __cplusplus
}
#endif
#endif
