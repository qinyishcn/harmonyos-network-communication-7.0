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

#ifndef EAT_PACKET_UNPACKER_H
#define EAT_PACKET_UNPACKER_H

#include <stdint.h>

#include "connection.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_DEFAULT_PACKET_NUMBER_LEN 4

uint16_t EAT_PacketUnpackerDecodeLongHeader(
    EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen, EAT_HeadVersion headVersion);
uint16_t EAT_PacketUnpackerDecodeShortHeader(EAT_PacketHeaderInfo *headerInfo, const uint8_t *buffer,
    uint32_t bufferLen, uint8_t cidLenExpected, EAT_HeadVersion headVersion);

void EAT_PacketUnpackerProcessFrameData(
    EAT_Connection *conn, EAT_Packet *packet, uint8_t *buffer, uint16_t bufferLen, EAT_EncryptionLevel level);

static inline uint16_t EAT_PacketUnpackerDecodeHeader(EAT_PacketHeaderInfo *headerInfo, uint8_t *buffer,
    uint32_t bufferLen, uint8_t cidLenExpected, EAT_HeadVersion headVersion)
{
    EAT_PacketHeader *header = (EAT_PacketHeader *)(void *)buffer;
    if (header->isLong == 1U) {
        return EAT_PacketUnpackerDecodeLongHeader(headerInfo, buffer, bufferLen, headVersion);
    } else {
        return EAT_PacketUnpackerDecodeShortHeader(headerInfo, buffer, bufferLen, cidLenExpected, headVersion);
    }
}

static inline bool EAT_IsHeaderProtectedPkt(EAT_HeadVersion headVersion, uint32_t packetVersion, bool isShortHeader)
{
    // the version of version negotiation packages is 0
    return headVersion == EAT_HEAD_VERSION_IETF_V1 && (isShortHeader || packetVersion != 0);
}

static inline uint16_t EAT_PacketUnpackerDecodeTPHeader(
    EAT_TPPacketHeaderInfo *headerInfo, uint8_t *buffer, uint32_t bufferLen)
{
    if (bufferLen <= sizeof(struct EAT_TPPacketHeader)) {
        return 0U;
    }

    EAT_TPPacketHeader *header = (EAT_TPPacketHeader *)(void *)buffer;
    headerInfo->packetType = (EAT_PacketType)header->packetType;
    headerInfo->packetNumber = ntohl(header->psn);
    (void)memcpy_s(headerInfo->dstCid, EAT_DEFAULT_CID_LEN, header->dstCid, EAT_DEFAULT_CID_LEN);
    (void)memcpy_s(headerInfo->srcCid, EAT_DEFAULT_CID_LEN, header->srcCid, EAT_DEFAULT_CID_LEN);
    return sizeof(struct EAT_TPPacketHeader);
}

static inline void EAT_PacketUnpackerDecodePackerNumber(uint64_t *pktNum, uint8_t pktNumLen, const uint8_t *buffer)
{
    uint8_t *temp = (uint8_t *)pktNum;
    for (uint8_t i = 0; i < pktNumLen; ++i) {
        temp[(pktNumLen - i) - 1] += buffer[i];
    }
}

#ifdef __cplusplus
}
#endif
#endif
