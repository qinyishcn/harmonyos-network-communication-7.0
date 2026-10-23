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

#include "packet_unpacker.h"

#include <stdint.h>

#include "packet.h"
#include "log.h"
#include "securec.h"

#ifdef __OHOS__
#include <linux/stddef.h>
#endif

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_UNPACKER

static EAT_INLINE bool EAT_PacketUnpackRetryToken(
    EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen, uint16_t *offset)
{
    uint16_t tempLen = *offset;
    if (headerInfo->packetType == EAT_PKT_TYPE_INITIAL) {
        // Retry Token
        EAT_PacketBuffer pb = {
            .base = buffer,
            .offset = tempLen,
            .length = (uint16_t)bufferLen,
        };
        uint16_t lenOfLen = EAT_DecodeVariableInt(&headerInfo->retryTokenLen, &pb);  // retry token length
        if ((lenOfLen == 0U) || (headerInfo->retryTokenLen > UINT16_MAX)) {
            return false;
        }

        tempLen += lenOfLen;
        if (tempLen > UINT16_MAX - headerInfo->retryTokenLen) {
            return false;
        }

        if (headerInfo->retryTokenLen != 0) {
            if (tempLen + headerInfo->retryTokenLen > bufferLen) {
                return false;
            }
            headerInfo->retryToken = &buffer[tempLen];
            tempLen += (uint16_t)headerInfo->retryTokenLen;
        } else {
            headerInfo->retryToken = NULL;
        }

        if (bufferLen <= tempLen) {
            return false;
        }
        *offset = tempLen;
    } else {
        headerInfo->retryTokenLen = 0;
        headerInfo->retryToken = NULL;
    }
    return true;
}

static EAT_INLINE bool EAT_PcaketUnpackPayloadLen(
    EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen, uint16_t *offset)
{
    uint16_t tempLen = *offset;
    EAT_PacketBuffer pb = {
        .base = buffer,
        .offset = tempLen,
        .length = (uint16_t)bufferLen,
    };
    uint64_t tempPayloadLength = 0;
    uint16_t lenOfPayloadLength = EAT_DecodeVariableInt(&tempPayloadLength, &pb);
    if (lenOfPayloadLength == 0) {
        return false;
    }

    if (bufferLen <= (tempLen + lenOfPayloadLength)) {
        return 0U;
    }
    if (tempPayloadLength > UINT16_MAX) {
        return false;
    }
    headerInfo->payloadLength = (uint16_t)tempPayloadLength;
    tempLen += lenOfPayloadLength;
    *offset = tempLen;
    return true;
}

static uint16_t EAT_PacketUnpackBaseHeader(EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen)
{
    if (bufferLen <= sizeof(struct EAT_PacketLongHeader)) {
        return 0U;
    }

    uint16_t tempLen = sizeof(struct EAT_PacketLongHeader);
    EAT_PacketLongHeader *header = (EAT_PacketLongHeader *)(void *)buffer;
    if (header->fixedBit == 0U) {
        return 0U;
    }

    headerInfo->isLong = true;
    headerInfo->packetType = (EAT_PacketType)header->packetType;
    headerInfo->packetNumberLen = header->packetNumberLen + 1;  // packetNumberLen should re-calculate when HP used
    headerInfo->version = ntohl(header->version);

    // Destination Connection ID Length
    headerInfo->dstCidLen = header->dstCidLen;
    if (headerInfo->dstCidLen != 0 &&
        ((headerInfo->dstCidLen < EAT_CID_MIN_LEN) || (headerInfo->dstCidLen > EAT_CID_MAX_LEN))) {
        return 0U;
    }
    // Destination Connection ID
    if (bufferLen <= (tempLen + headerInfo->dstCidLen)) {
        return 0U;
    }
    headerInfo->dstCid = &buffer[tempLen];
    tempLen += headerInfo->dstCidLen;

    // Source Connection ID Length
    if (bufferLen <= (tempLen + sizeof(uint8_t))) {
        return 0U;
    }
    headerInfo->srcCidLen = buffer[tempLen];
    if (headerInfo->srcCidLen != 0 &&
        ((headerInfo->srcCidLen < EAT_CID_MIN_LEN) || (headerInfo->srcCidLen > EAT_CID_MAX_LEN))) {
        // warning log
        return 0U;
    }
    tempLen += sizeof(uint8_t);
    // Source Connection ID
    if (bufferLen <= (tempLen + headerInfo->srcCidLen)) {
        return 0U;
    }
    headerInfo->srcCid = &buffer[tempLen];
    tempLen += headerInfo->srcCidLen;
    return tempLen;
}

uint16_t EAT_PacketUnpackerDecodeLongHeader(
    EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen, EAT_HeadVersion headVersion)
{
    uint16_t tempLen = EAT_PacketUnpackBaseHeader(headerInfo, buffer, bufferLen);
    if (tempLen == 0U) {
        return 0U;
    }

    // Version Negotiation Packet
    if (headerInfo->version == 0U) {
        return tempLen;
    }

    // Reference: RFC 9001 Section 5.8 Retry Packet Integrity
    // Token is raw bytes, length = bufferLen - headerLen - Tag(16B)
    if (headerInfo->packetType == EAT_PKT_TYPE_RETRY) {
        // RFC 9000 Section 17.2.5: Retry Token is variable length, no VarLen prefix
        if (bufferLen <= tempLen + EAT_RETRY_TAG_LEN) {
            return 0U;
        }
        uint32_t tokenLen = bufferLen - tempLen - EAT_RETRY_TAG_LEN;
        if (tokenLen == 0U || tokenLen > UINT16_MAX) {
            return 0U;
        }
        headerInfo->retryTokenLen = tokenLen;
        headerInfo->retryToken = &buffer[tempLen];
        return (uint16_t)(bufferLen - EAT_RETRY_TAG_LEN);
    }

    // Standard Initial/Handshake/0-RTT packet processing
    if (!EAT_PacketUnpackRetryToken(headerInfo, buffer, bufferLen, &tempLen)) {
        return 0U;
    }

    if (!EAT_PcaketUnpackPayloadLen(headerInfo, buffer, bufferLen, &tempLen)) {
        return 0U;
    }

    return tempLen;
}

uint16_t EAT_PacketUnpackerDecodeShortHeader(EAT_PacketHeaderInfo *headerInfo, const uint8_t *buffer,
    uint32_t bufferLen, uint8_t cidLenExpected, EAT_HeadVersion headVersion)
{
    uint16_t tempLen = sizeof(struct EAT_PacketShortHeader);
    if (bufferLen <= tempLen) {
        // warning log
        return 0U;
    }

    EAT_PacketShortHeader *header = (EAT_PacketShortHeader *)buffer;
    if (header->fixedBit != 1U) {
        // warning log
        return 0U;
    }

    headerInfo->packetType = EAT_PKT_TYPE_SHORT;
    headerInfo->packetNumberLen = header->packetNumberLen + 1;  // packetNumberLen should re-calculate when HP used
    if (bufferLen <= (tempLen + cidLenExpected)) {
        // warning log
        return 0U;
    }

    // Destination Connection ID
    headerInfo->dstCid = &buffer[tempLen];
    headerInfo->dstCidLen = cidLenExpected;
    tempLen += cidLenExpected;

    // short header packet don't have these field
    headerInfo->srcCidLen = 0;
    headerInfo->srcCid = NULL;
    headerInfo->retryTokenLen = 0;
    headerInfo->retryToken = NULL;
    headerInfo->isLong = false;
    headerInfo->payloadLength = (uint16_t)(bufferLen - tempLen);  // packet of short type don't coalesced

    return tempLen;
}

void EAT_PacketUnpackerProcessFrameData(
    EAT_Connection *conn, EAT_Packet *packet, uint8_t *buffer, uint16_t bufferLen, EAT_EncryptionLevel level)
{
    uint64_t tp = 0;
    EAT_PacketBuffer buff = {
        .base = buffer,
        .offset = 0,
        .length = bufferLen,
    };

    EAT_Frame *frame;
    EAT_ReceiverSetLastPacketIsAckEliciting(&conn->packetReceiver, false);
    while (EAT_PacketBufferLeft(&buff) > 0) {
        if (EAT_DecodeVariableInt(&tp, &buff) == 0) {
            EAT_ConnOnAbnormalFrame(conn, (EAT_FrameType)tp, "fail to decode frame type.");
            break;
        }
        // The padding frames may not be the last frame.
        if ((EAT_FrameType)tp == EAT_FRAME_PADDING) {
            continue;
        }

        frame = EAT_FrameNew((EAT_FrameType)tp, &conn->freeFrames);
        if (frame == NULL) {
            return;
        }
        if (!EAT_FrameDecode(&buff, frame)) {
            EAT_ConnOnAbnormalFrame(conn, (EAT_FrameType)tp, "fail to decode frame.");
        } else {
            if (frame->frameType != EAT_FRAME_PADDING) {
                EAT_LOG_DTL("Decode frame: %s", EAT_FrameDebugString(frame));
            }
            if (frame->frameType == EAT_FRAME_ACK || frame->frameType == EAT_FRAME_ACK_WITH_ECN) {
                EAT_AckFrame *ackFrame = EAT_AckFrameCast(frame);
                if (conn->protocol == EAT_PROTOCOL_QUIC) {
                    ackFrame->ackDelay = ackFrame->ackDelay *
                        (1ULL << conn->base.transportParametersRemote.ackDelayExponent);
                }
            }
            EAT_ConnOnFrame(conn, frame, level);
            if (EAT_IsAckElicitingFrame((EAT_FrameType)tp)) {
                EAT_ReceiverSetLastPacketIsAckEliciting(&conn->packetReceiver, true);
            }
        }
        EAT_FrameDelete(frame, &conn->freeFrames);
    }
}
