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

#ifndef EAT_PACKET_PACKER_H
#define EAT_PACKET_PACKER_H

#include "crypto.h"
#include "packet.h"
#include "sender.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_MAX_PADDING EAT_MIN_INITIAL_PACKET_LEN
#define EAT_PACKET_NUMBER_LEN 4
typedef struct EAT_PacketPacker {
    EAT_Connection *conn;
    EAT_Sender *sender;

    uint8_t *plainText;
    uint16_t maxPlainTextLen;
    uint16_t minPlainTextLen;  // for append padding frame
    // Serialization size of header + frames. If there is no queued frames, packetLen is 0.
    uint16_t packetLen;
    uint16_t payloadLengthOffset;
    uint16_t payloadLength;
    uint16_t headerLength;
    EAT_EncryptionLevel encryptLevel;
    EAT_SerializedPacket *packet;
    bool isVerNegPacket;
    bool isRetransPacket;
} EAT_PacketPacker;

void EAT_PacketPackerInitialize(EAT_PacketPacker *packer, EAT_Sender *sender);
void EAT_PacketPackerFinalize(EAT_PacketPacker *packer);

EAT_ErrorCode EAT_PacketPackerCreateNewPacket(
    EAT_PacketPacker *packer, EAT_EncryptionLevel encryptLevel, bool isVerNeg);
// Serializes all appended frames into a single packet
void EAT_PacketPackerFlush(EAT_PacketPacker *packer);

uint16_t EAT_PacketPackerAppendCryptoFrame(EAT_PacketPacker *packer, uint64_t offset, uint64_t length);

// Appends STREAM frame to the packer. The caller ensures that the remaining space can contain STREAM frame header and
// the data with size of |length|
uint16_t EAT_PacketPackerAppendStreamFrame(
    EAT_PacketPacker *packer, uint64_t streamId, uint64_t offset, uint64_t length, bool fin, bool isLastFrame);
uint16_t EAT_PacketPackerAppendResetStreamFrame(
    EAT_PacketPacker *packer, uint64_t streamId, uint64_t errorCode, uint64_t finalSize);
uint16_t EAT_PacketPackerAppendStopSendingFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t errorCode);
uint16_t EAT_PacketPackerAppendMaxStreamDataFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t maxData);
uint16_t EAT_PacketPackerAppendStreamDataBlockedFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t maxData);
uint16_t EAT_PacketPackerAppendMaxStreamsFrame(EAT_PacketPacker *packer, bool bidirectional, uint64_t maxStreamCount);
uint16_t EAT_PacketPackerAppendStreamsBlockedFrame(
    EAT_PacketPacker *packer, bool bidirectional, uint64_t maxStreamCount);

uint16_t EAT_PacketPackerAppendPingFrame(EAT_PacketPacker *packer);
uint16_t EAT_PacketPackerAppendHandshakeDoneFrame(EAT_PacketPacker *packer);
bool EAT_PacketPackerAppendAckFrame(EAT_PacketPacker *packer, EAT_AckFrame *ackFrame);
uint16_t EAT_PacketPackerAppendConnectionCloseFrame(EAT_PacketPacker *packer, EAT_ConnectionCloseFrame *frame);
uint16_t EAT_PacketPackerAppendDatagramFrame(EAT_PacketPacker *packer, uint8_t *data, uint16_t dataLen);
uint16_t EAT_PacketPackerAppendMaxDataFrame(EAT_PacketPacker *packer, uint64_t size);
uint16_t EAT_PacketPackerAppendDataBlockedFrame(EAT_PacketPacker *packer, uint64_t size);

uint16_t EAT_PacketPackerEncodeTPHeader(EAT_PacketPacker *packer, const EAT_TPPacketHeaderInfo *headerInfo);
uint16_t EAT_PacketPackerEncodeLongHeader(
    EAT_PacketPacker *packer, const EAT_PacketHeaderInfo *headerInfo, bool isVerNeg);

bool EAT_PacketApplyHeaderProtection(EAT_PacketPacker *packer, uint8_t *buffer, uint16_t bufferLen, EAT_Crypto *crypto);

// Returns the number of bytes that are available to be used by additional frames in the packet
static inline uint16_t EAT_PackerFreeBytes(EAT_PacketPacker *packer)
{
    if ((packer->maxPlainTextLen == 0) || (packer->packet == NULL)) {
        return 0;
    }

    return (uint16_t)(packer->maxPlainTextLen - packer->packetLen);
}

static inline bool EAT_PacketPackerFlushAndCreateNewPacket(EAT_PacketPacker *packer, EAT_EncryptionLevel encryptLevel)
{
    EAT_PacketPackerFlush(packer);
    return EAT_PacketPackerCreateNewPacket(packer, encryptLevel, false) == EAT_ERROR_CODE_SUCCESS;
}

#ifdef __cplusplus
}
#endif
#endif