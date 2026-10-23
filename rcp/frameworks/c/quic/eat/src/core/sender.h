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

#ifndef EAT_SENDER_H
#define EAT_SENDER_H

#include "hlist.h"

#include "packet.h"
#include "packet_sent_manager.h"
#include "connection_notifier.h"
#include "packet_pacing.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_SEND_FLAG_ACK 0x00000001U
#define EAT_SEND_FLAG_CRYPTO 0x00000002U
#define EAT_SEND_FLAG_DATAGRAM 0x00000004U
#define EAT_SEND_FLAG_CONNECTION_CLOSE 0x00000008U
#define EAT_SEND_FLAG_HANDSHAKE_DONE 0x00000010U
#define EAT_SEND_FLAG_PING 0x00000020U
#define EAT_SEND_FLAG_MAX_DATA 0x00000040U
#define EAT_SEND_FLAG_VER_NEG 0x00000080U
#define EAT_SEND_FLAG_DATA_BLOCKED 0x00000200U
#define EAT_SEND_FLAG_PMTU_DISCOVER 0x00000800U

#define EAT_SEND_FLAG_STREAM 0x00010000U
#define EAT_SEND_FLAG_MAX_STREAMS 0x00020000U
#define EAT_SEND_FLAG_STREAMS_BLOCK 0x00040000U
#define EAT_SEND_FLAG_MAX_STREAMS_UNID 0x00080000U
#define EAT_SEND_FLAG_STREAMS_BLOCK_UNID 0x00100000U

// flags allowed to send during the handshake
#define EAT_SEND_FLAG_ALLOWED_HANDSHAKE \
    (EAT_SEND_FLAG_ACK | EAT_SEND_FLAG_CRYPTO | EAT_SEND_FLAG_CONNECTION_CLOSE | EAT_SEND_FLAG_PING)

#define EAT_SEND_FLAG_CONTROL_FRAMES                                                                          \
    (EAT_SEND_FLAG_ACK | EAT_SEND_FLAG_CONNECTION_CLOSE | EAT_SEND_FLAG_HANDSHAKE_DONE | EAT_SEND_FLAG_PING | \
        EAT_SEND_FLAG_MAX_DATA | EAT_SEND_FLAG_DATA_BLOCKED | EAT_SEND_FLAG_MAX_STREAMS |                     \
        EAT_SEND_FLAG_STREAMS_BLOCK | EAT_SEND_FLAG_MAX_STREAMS_UNID | EAT_SEND_FLAG_STREAMS_BLOCK_UNID)

#define EAT_SEND_FLAG_CC_BYPASS (EAT_SEND_FLAG_ACK | EAT_SEND_FLAG_CONNECTION_CLOSE | EAT_SEND_FLAG_VER_NEG)

#define EAT_SEND_FLAG_APP_LIMITED_RELATED \
    (EAT_SEND_FLAG_CONTROL_FRAMES | EAT_SEND_FLAG_CRYPTO | EAT_SEND_FLAG_DATAGRAM)

typedef struct EAT_Sender {
    EAT_PacketSentManager sentManager;
    uint16_t maxPacketLength;

    EAT_EncryptionLevel encryptLevel;
    // The next packet number to use.
    uint64_t nextPacketNumber[EAT_MAX_PKT_NUM_SPACE_COUNT];

    // the absolute offset in the outgoing byte. If this offset is reached then we become flow
    // control blocked until we receive a MAX_DATA.
    uint64_t sendWindow;
    // number of non-duplicate bytes sent to the peer by all streams and ta. At all times, sentBytes <= sendWindow.
    uint64_t sentBytes;
    uint32_t packetCountInUse;

    uint32_t sendFlags;
    uint8_t sendPingAtLevel;
    uint16_t packetsSentPerFlush;  // packets sent per flush operation.
    bool isIoBlocked;
    Hlist pendingPacketList;

    // Number of pending transmissions of PTO
    size_t pendingTimerTransmissionCount;
    uint64_t packetRetransmitted;
    uint64_t packetSend;
} EAT_Sender;

EAT_ErrorCode EAT_SenderInitialize(EAT_Sender *sender);
void EAT_SenderFinalize(EAT_Sender *sender);
void EAT_SenderSetConnectionNotifier(EAT_Sender *sender, EAT_ConnectionNotifier *notifier);
uint64_t EAT_SenderGetLargestSentPacket(EAT_Sender *sender, EAT_EncryptionLevel level);

void EAT_SenderSetEncryptionLevel(EAT_Sender *sender, EAT_EncryptionLevel level);
void EAT_SenderSetMaxPacketLen(EAT_Sender *sender, uint16_t len);

void EAT_SenderUpdateSendWindow(EAT_Sender *sender, uint64_t window);
void EAT_SenderFlush(EAT_Sender *sender);

// Called when bytes are sent to the peer.
void EAT_SenderOnBytesSent(EAT_Sender *sender, uint64_t bytes);
void EAT_SenderOnSerializedPacket(EAT_Sender *sender, EAT_SerializedPacket *packet);
void EAT_SenderOnSerializePacketFailed(EAT_Sender *sender, EAT_SerializedPacket *packet, EAT_ErrorCode errorCode);
void EAT_SenderOnConnectionTeardown(EAT_Sender *sender);

static inline uint64_t EAT_SenderGetRemainingSendWindow(EAT_Sender *sender)
{
    return sender->sendWindow - sender->sentBytes;
}

void EAT_SenderSetSendFlag(EAT_Sender *sender, uint32_t flag);

static inline void EAT_SenderSendCryptoStreamData(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_CRYPTO);
}

static inline void EAT_SenderSendAck(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_ACK);
}

static inline void EAT_SenderSendVerNeg(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_VER_NEG);
}

static inline void EAT_SenderSendMtuDiscoveryFrames(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_PMTU_DISCOVER);
}

static inline void EAT_SenderDatagram(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_DATAGRAM);
}

static inline void EAT_SenderSendConnectionClose(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_CONNECTION_CLOSE);
}

static inline void EAT_SenderSendHandShakeDone(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_HANDSHAKE_DONE);
}

void EAT_SenderMaybeSendPingAtLevel(EAT_Sender *sender, EAT_EncryptionLevel level);
static inline void EAT_SenderSendPing(EAT_Sender *sender)
{
    EAT_SenderMaybeSendPingAtLevel(sender, sender->encryptLevel);
}

static inline void EAT_SenderSendMaxData(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_MAX_DATA);
}

static inline void EAT_SenderSendDataBlocked(EAT_Sender *sender)
{
    EAT_SenderSetSendFlag(sender, EAT_SEND_FLAG_DATA_BLOCKED);
}

static inline uint64_t EAT_SenderGetSendingTime(EAT_Sender *sender, uint64_t now)
{
    return EAT_PacketPacingNextSendingTime(&sender->sentManager.pacing, now, sender->sentManager.inFlightBytes);
}

#ifdef __cplusplus
}
#endif
#endif