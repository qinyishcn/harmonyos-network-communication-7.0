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

#include "packet_packer.h"
#include "frame.h"

#include <stdint.h>
#include <string.h>

#include "connection.h"

#include "log.h"
#include "securec.h"

#ifdef __OHOS__
#include <linux/stddef.h>
#endif

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_PACKER

static inline EAT_Cache *GetFrameCache(EAT_PacketPacker *packer)
{
    return &packer->conn->freeFrames;
}

static inline void EAT_PacketPackerEncodePackerNumber(uint64_t pktNum, uint8_t pktNumLen, uint8_t *buffer)
{
    uint8_t *temp = (uint8_t *)&pktNum;
    for (uint8_t i = 0; i < pktNumLen; ++i) {
        buffer[i] = temp[pktNumLen - i - 1];
    }
}

static EAT_INLINE uint16_t EAT_RetryTokenSet(
    uint8_t *buffer, uint16_t offset, uint32_t bufferLen, const EAT_PacketHeaderInfo *headerInfo)
{
    uint16_t tempLen = offset;
    EAT_PacketBuffer pb = {
        .base = buffer,
        .offset = offset,
        .length = (uint16_t)bufferLen,
    };
    if ((headerInfo->retryTokenLen != 0) && (headerInfo->retryToken != NULL)) {
        // Retry Token
        tempLen += EAT_EncodeVariableInt(headerInfo->retryTokenLen, &pb);  // retry token length
        int ret = memcpy_s(&buffer[tempLen], bufferLen - tempLen, headerInfo->retryToken, headerInfo->retryTokenLen);
        if (ret != EOK) {
            EAT_LOG_ERR("error in memcpy_s, %d", ret);
            return 0U;
        }
        tempLen += (uint16_t)headerInfo->retryTokenLen;
    } else {
        tempLen += EAT_EncodeVariableInt(0, &pb);  // retry token length
    }
    return tempLen;
}

uint16_t EAT_PacketPackerEncodeLongHeader(
    EAT_PacketPacker *packer, const EAT_PacketHeaderInfo *headerInfo, bool isVerNeg)
{
    uint8_t *buffer = packer->plainText;
    uint32_t bufferLen = packer->maxPlainTextLen;
    uint16_t tempLen = sizeof(struct EAT_PacketLongHeader);
    size_t nums = EAT_GetSupportedVersionNums();
    EAT_PacketLongHeader *header = (EAT_PacketLongHeader *)(void *)buffer;
    header->isLong = 1U;
    header->fixedBit = 1U;
    if (isVerNeg) {
        header->packetNumberLen = 0U;
        header->version = htonl(0);
    } else {
        header->packetType = (uint8_t)headerInfo->packetType;
        header->packetNumberLen = (uint8_t)(headerInfo->packetNumberLen - 1);
        header->version = htonl(headerInfo->version);
    }
    header->rsvBits = 0U;

    // Destination Connection ID
    header->dstCidLen = headerInfo->dstCidLen;
    if (bufferLen < tempLen) {
        return 0U;
    }
    int ret = memcpy_s(&buffer[tempLen], bufferLen - tempLen, headerInfo->dstCid, headerInfo->dstCidLen);
    if (ret != EOK) {
        EAT_LOG_ERR("error in memcpy_s, %d", ret);
        return 0U;
    }
    tempLen += headerInfo->dstCidLen;

    // Source Connection ID
    buffer[tempLen] = headerInfo->srcCidLen;  // source cid length
    tempLen += 1;
    if (bufferLen < tempLen) {
        return 0U;
    }
    ret = memcpy_s(&buffer[tempLen], bufferLen - tempLen, headerInfo->srcCid, headerInfo->srcCidLen);
    if (ret != EOK) {
        EAT_LOG_ERR("error in memcpy_s, %d", ret);
        return 0U;
    }
    tempLen += headerInfo->srcCidLen;

    if (isVerNeg) {
        for (size_t i = 0; i < nums; i++) {
            uint32_t tempVersion = htonl(EAT_GetSupportedVersion(i));
            ret = memcpy_s(buffer + tempLen, sizeof(uint32_t), &tempVersion, sizeof(tempVersion));
            if (ret != EOK) {
                EAT_LOG_ERR("error in memcpy_s, %d", ret);
                return 0U;
            }
            tempLen += sizeof(uint32_t);
        }
        // Version Negotiation Packet hasn't [Length] field
    } else {
        if (headerInfo->packetType == EAT_PKT_TYPE_INITIAL) {
            uint16_t res = EAT_RetryTokenSet(buffer, tempLen, bufferLen, headerInfo);
            if (res == 0U) {
                return 0U;
            }
            tempLen = res;
        }

        // Length
        packer->payloadLengthOffset = tempLen;
        tempLen += sizeof(uint16_t);  // always encode 2 bytes for the length. and will add length in later

        // Packet Number
        EAT_PacketPackerEncodePackerNumber(headerInfo->packetNumber, headerInfo->packetNumberLen, &buffer[tempLen]);
        tempLen += headerInfo->packetNumberLen;
    }
    EAT_LOG_DTL("new packet:%s, headerLen:%hu, version:%u, packetNumber:%lu, dstCidLen:%hhu, srcCidLen:%hhu, "
                "retryTokenLen:%lu",
        EAT_PacketTypeToStr(headerInfo->packetType), tempLen, headerInfo->version, headerInfo->packetNumber,
        headerInfo->dstCidLen, headerInfo->srcCidLen, headerInfo->retryTokenLen);
    return tempLen;
}

static uint16_t EAT_PacketPackerEncodeShortHeader(EAT_PacketPacker *packer, const EAT_PacketHeaderInfo *headerInfo)
{
    uint8_t *buffer = packer->plainText;
    uint32_t bufferLen = packer->maxPlainTextLen;
    uint16_t tempLen = sizeof(struct EAT_PacketShortHeader);
    EAT_PacketShortHeader *header = (EAT_PacketShortHeader *)buffer;
    header->isLong = 0U;
    header->fixedBit = 1U;
    header->spinBit = 0U;  // not support this feature
    header->rsvBits = 0U;
    header->keyPhase = packer->conn->keyPhase.curOutKeyPhase == 1 ? 1U : 0U;
    header->packetNumberLen = (uint8_t)(headerInfo->packetNumberLen - 1);

    if (bufferLen < tempLen) {
        return 0U;
    }
    // Destination Connection ID
    int ret = memcpy_s(&buffer[tempLen], bufferLen - tempLen, headerInfo->dstCid, headerInfo->dstCidLen);
    if (ret != EOK) {
        EAT_LOG_ERR("error in memcpy_s, %d", ret);
        return 0U;
    }
    tempLen += headerInfo->dstCidLen;

    // Packet Number
    EAT_PacketPackerEncodePackerNumber(headerInfo->packetNumber, headerInfo->packetNumberLen, &buffer[tempLen]);
    tempLen += headerInfo->packetNumberLen;
    EAT_LOG_DTL("new packet:%s, headerLen:%hu, version:%u, packetNumber:%lu, dstCidLen:%hhu",
        EAT_PacketTypeToStr(headerInfo->packetType), tempLen, headerInfo->version, headerInfo->packetNumber,
        headerInfo->dstCidLen);
    return tempLen;
}

static inline uint16_t EAT_PacketPackerEncodeHeader(EAT_PacketPacker *packer, const EAT_PacketHeaderInfo *headerInfo)
{
    if (headerInfo->packetType == EAT_PKT_TYPE_SHORT) {
        return EAT_PacketPackerEncodeShortHeader(packer, headerInfo);
    } else {
        return EAT_PacketPackerEncodeLongHeader(packer, headerInfo, false);
    }
}

static inline uint16_t EAT_PacketPackerEncodeVerNegHeader(
    EAT_PacketPacker *packer, const EAT_PacketHeaderInfo *headerInfo)
{
    return EAT_PacketPackerEncodeLongHeader(packer, headerInfo, true);
}

uint16_t EAT_PacketPackerEncodeTPHeader(EAT_PacketPacker *packer, const EAT_TPPacketHeaderInfo *headerInfo)
{
    uint8_t *buffer = packer->plainText;
    uint32_t bufferLen = packer->maxPlainTextLen;
    uint16_t reqLen = sizeof(EAT_TPPacketHeader);
    if (bufferLen < reqLen) {
        return 0;
    }

    EAT_TPPacketHeader *header = (EAT_TPPacketHeader *)(void *)buffer;
    header->packetType = (uint8_t)headerInfo->packetType;
    header->rsvBits = 0U;
    (void)memcpy_s(header->dstCid, EAT_DEFAULT_CID_LEN, headerInfo->dstCid, EAT_DEFAULT_CID_LEN);
    (void)memcpy_s(header->srcCid, EAT_DEFAULT_CID_LEN, headerInfo->srcCid, EAT_DEFAULT_CID_LEN);
    header->psn = htonl(headerInfo->packetNumber);
    EAT_LOG_DTL("TPHeader: new packet:%s, headerLen:%hu, packetNumber:%u", EAT_PacketTypeToStr(headerInfo->packetType),
        reqLen, headerInfo->packetNumber);
    return reqLen;
}

static void EAT_SetPacketHeaderInfo(
    EAT_PacketHeaderInfo *headerInfo, EAT_Connection *conn, EAT_PacketPacker *packer, EAT_EncryptionLevel encryptLevel)
{
    if (packer->isVerNegPacket) {
        headerInfo->version = 0;
    } else {
        headerInfo->packetType = EAT_EncryptionLevelToPktType(encryptLevel);
        headerInfo->version = conn->quicVersion;
        headerInfo->packetNumber = packer->packet->packetNumber;
        headerInfo->packetNumberLen = EAT_PACKET_NUMBER_LEN;  // should be based on BDP
        // Use saved token for Initial packets (received via NEW_TOKEN frame from server)
        if ((headerInfo->packetType == EAT_PKT_TYPE_INITIAL) && (conn->token != NULL) && (conn->tokenLen > 0)) {
            headerInfo->retryTokenLen = conn->tokenLen;
            headerInfo->retryToken = conn->token;
        } else {
            headerInfo->retryTokenLen = 0;
            headerInfo->retryToken = NULL;
        }
    }
    headerInfo->dstCidLen = conn->dstCid->length;
    headerInfo->dstCid = conn->dstCid->data;
    headerInfo->srcCidLen = conn->srcCid->length;
    headerInfo->srcCid = conn->srcCid->data;
}

static inline void EAT_SetTPPacketHeaderInfo(EAT_TPPacketHeaderInfo *headerInfo, EAT_Connection *conn,
    EAT_PacketPacker *packer, EAT_EncryptionLevel encryptLevel)
{
    headerInfo->packetType = EAT_EncryptionLevelToPktType(encryptLevel);
    headerInfo->packetNumber = (uint32_t)packer->packet->packetNumber;
    (void)memcpy_s(headerInfo->dstCid, EAT_DEFAULT_CID_LEN, conn->dstCid->data, EAT_DEFAULT_CID_LEN);
    (void)memcpy_s(headerInfo->srcCid, EAT_DEFAULT_CID_LEN, conn->srcCid->data, EAT_DEFAULT_CID_LEN);
}

EAT_ErrorCode EAT_PacketPackerCreateNewPacket(
    EAT_PacketPacker *packer, EAT_EncryptionLevel encryptLevel, bool isVerNeg)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(encryptLevel);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_Sender *sender = packer->sender;
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);

    packer->packet = EAT_SerializedPacketCreate(conn->binding, conn);
    if (packer->packet == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    packer->plainText = packer->packet->encryptedBuffer->buffer;
    if (conn->base.config.disableEncrypt) {
        packer->maxPlainTextLen = sender->maxPacketLength;
    } else {
        packer->maxPlainTextLen = sender->maxPacketLength - (uint16_t)EAT_CRYPTO_RESERVED_LEN;
    }

    uint16_t headerLength = 0;
    if (!isVerNeg) {
        packer->isVerNegPacket = false;
        packer->encryptLevel = encryptLevel;
        // No padding frame needs to be added to the initial packet returned by the server.
        if (encryptLevel == EAT_ENCRYPTION_LEVEL_INITIAL && EAT_ConnIsClient(conn)) {
            // initial packets should not less than 1200 bytes
            packer->minPlainTextLen = EAT_MAX_PADDING;
        } else {
            packer->minPlainTextLen = 0;
        }

        packer->packet->packetNumber = sender->nextPacketNumber[space];
        sender->nextPacketNumber[space]++;
        packer->packet->unackedNode.packetNumber = packer->packet->packetNumber;
        packer->packet->encryptLevel = encryptLevel;

        if (conn->base.config.headerVersion == EAT_HEAD_VERSION_V1) {
            EAT_TPPacketHeaderInfo headerInfo;
            EAT_SetTPPacketHeaderInfo(&headerInfo, conn, packer, encryptLevel);
            headerLength = EAT_PacketPackerEncodeTPHeader(packer, &headerInfo);
            packer->payloadLength = 0;
        } else {
            EAT_PacketHeaderInfo headerInfo;
            EAT_SetPacketHeaderInfo(&headerInfo, conn, packer, encryptLevel);
            headerLength = EAT_PacketPackerEncodeHeader(packer, &headerInfo);
            packer->payloadLength = headerInfo.packetNumberLen;  // payloadLength (the Packet Number Payload fields)
        }
        packer->packet->isRetransPacket = packer->isRetransPacket;
    } else {
        packer->minPlainTextLen = 0;
        packer->isVerNegPacket = true;
        EAT_PacketHeaderInfo headerInfo;
        EAT_SetPacketHeaderInfo(&headerInfo, conn, packer, encryptLevel);
        headerLength = EAT_PacketPackerEncodeVerNegHeader(packer, &headerInfo);
        packer->payloadLength = 0;
    }
    packer->headerLength = headerLength;
    packer->packetLen = packer->headerLength;
    return EAT_ERROR_CODE_SUCCESS;
}

static inline void EAT_PacketPackerReset(EAT_PacketPacker *packer)
{
    EAT_Sender *sender = packer->sender;
    EAT_PacketPackerFinalize(packer);
    EAT_PacketPackerInitialize(packer, sender);
}

static inline uint16_t EAT_PacketPackerAppendPaddingFrame(EAT_PacketPacker *packer)
{
    if (packer->packetLen >= packer->minPlainTextLen) {
        return 0U;
    }

    uint16_t length = (uint16_t)(packer->minPlainTextLen - packer->packetLen);
    if (memset_s(&packer->plainText[packer->packetLen], (uint16_t)(packer->maxPlainTextLen - packer->packetLen), 0,
            length) != EOK) {
        EAT_LOG_WARN("Padding frame failed.");
        return 0U;
    }
    EAT_LOG_DTL("add padding length: %hu", length);
    packer->payloadLength += length;
    packer->packetLen += length;
    return length;
}

bool EAT_PacketApplyHeaderProtection(EAT_PacketPacker *packer, uint8_t *buffer, uint16_t bufferLen, EAT_Crypto *crypto)
{
    uint16_t pnOffset = packer->headerLength - EAT_PACKET_NUMBER_LEN;
    // The sample starts 4 bytes after the start of the packet number.
    uint16_t sampleOffset = pnOffset + EAT_HP_SAMPLE_AFTER_PN;
    if (bufferLen < sampleOffset + EAT_HP_SAMPLE_LEN) {
        return false;
    }

    uint8_t mask[EAT_HP_MASK_LEN];
    (void)memset_s(mask, EAT_HP_MASK_LEN, 0, EAT_HP_MASK_LEN);
    EAT_ParameterForGenHp hpParam = {packer->encryptLevel, true, &buffer[sampleOffset], mask, EAT_HP_MASK_LEN};

    EAT_Crypto *useCrypto = NULL;
    if (crypto == NULL) {
        EAT_Connection *conn = EAT_CONTAINER_OF(packer->sender, EAT_Connection, packetSender);
        useCrypto = &conn->crypto;
    } else {
        useCrypto = crypto;
    }
    EAT_ErrorCode err = EAT_CryptoGenerateHpMask(useCrypto, &hpParam);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_WARN("Applying header protection failed.");
        return false;
    }

    // Apply the mask to the 4 (long header) or 5 (short header) least significant bits of the first byte.
    uint8_t bitmask = SHORT_HDR_PROTECT_BITMASK;
    if (EAT_EncryptionLevelToPktType(packer->encryptLevel) != EAT_PKT_TYPE_SHORT) {
        bitmask = LONG_HDR_PROTECT_BITMASK;
    }

    uint8_t *apply = buffer;
    *apply ^= ((mask[0] & bitmask));

    // Apply the rest of the mask to the packet number.
    apply = &buffer[pnOffset];
    for (uint16_t i = 0; i < EAT_PACKET_NUMBER_LEN; ++i) {
        apply[i] ^= mask[i + 1];
    }
    return true;
}

void EAT_PacketPackerFlush(EAT_PacketPacker *packer)
{
    EAT_Sender *sender = packer->sender;
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    if (!packer->isVerNegPacket) {
        EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(packer->encryptLevel);
        if (space >= EAT_PKT_NUM_SPC_NUMS) {
            return;
        }

        // if non frame added, just reset packer, this may happened when encryptLevel changed
        if (packer->packetLen == packer->headerLength) {
            if (packer->packet != NULL) {
                sender->nextPacketNumber[space]--;
            }
            EAT_PacketPackerReset(packer);
            return;
        }

        if (packer->minPlainTextLen != 0) {
            (void)EAT_PacketPackerAppendPaddingFrame(packer);
        }

        if (!conn->base.config.disableEncrypt) {
            // AEAD_TAG_LEN should be added to the payload.
            packer->payloadLength += EAT_AEAD_TAG_LEN;
        }

        if (packer->payloadLengthOffset != 0) {
            // always encode 2 bytes for the length.
            uint16_t *payloadLen = (uint16_t *)&packer->plainText[packer->payloadLengthOffset];
            *payloadLen = htons(packer->payloadLength | HEAD_2_BYTES);
        }
    }

    EAT_LOG_DTL("conn %d send packet type %d number %lu payloadLength %hu", (int)conn->base.role,
        (int)packer->encryptLevel, packer->packet->packetNumber, packer->payloadLength);

    EAT_Buffer *encryptedBuffer = packer->packet->encryptedBuffer;
    if (!packer->isVerNegPacket) {
        EAT_ParameterForEncrypt encryptParam = {packer->encryptLevel, packer->packet->packetNumber,
            &encryptedBuffer->buffer[packer->headerLength], (uint16_t)(packer->packetLen - packer->headerLength),
            &encryptedBuffer->buffer[packer->headerLength], packer->headerLength};
        packer->packet->encryptedLen = EAT_ConnEncryptPacket(conn, &encryptParam);
        if (packer->packet->encryptedLen == 0) {
            EAT_LOG_WARN(
                "conn:%lu failed to encrypt Packet %lu", EAT_GetConnSrcCid(conn), packer->packet->packetNumber);
            EAT_SenderOnSerializePacketFailed(sender, packer->packet, EAT_ERROR_CODE_ENCRYPT_ERROR);
            packer->packet = NULL;  // packet is moved to sender
            EAT_PacketPackerReset(packer);
            return;
        }
        // apply packet header protection
        if (conn->base.config.headerVersion == EAT_HEAD_VERSION_IETF_V1 && !conn->base.config.disableEncrypt) {
            EAT_PacketApplyHeaderProtection(packer, encryptedBuffer->buffer, encryptedBuffer->length, NULL);
        }
        packer->packet->encryptedLen += packer->headerLength;
    } else {
        // skip apply packet header protection
        packer->packet->encryptedLen = packer->headerLength;
    }
    encryptedBuffer->length = packer->packet->encryptedLen;
    EAT_SenderOnSerializedPacket(sender, packer->packet);
    packer->packet = NULL;  // packet is moved to sender
    EAT_PacketPackerReset(packer);
}

static EAT_INLINE uint16_t EAT_PacketPackerAppendCore(EAT_PacketPacker *packer, EAT_Frame *frame)
{
    if (EAT_PackerFreeBytes(packer) == 0) {
        return 0U;
    }

    EAT_PacketBuffer pBuffer = {
        .base = packer->plainText,
        .offset = packer->packetLen,
        .length = packer->maxPlainTextLen,
    };
    bool ok = EAT_FrameEncode(frame, &pBuffer);
    if (!ok) {
        EAT_LOG_WARN("EAT_FrameEncode return error");
        return 0U;
    }
    EAT_LOG_DTL("Encode frame :%s", EAT_FrameDebugString(frame));
    uint16_t length = (uint16_t)(pBuffer.offset - packer->packetLen);
    packer->payloadLength += length;
    packer->packetLen = pBuffer.offset;
    EAT_SerializedPacketAddFrame(packer->packet, frame);
    EAT_LOG_DTL("append frame type:%d, length: %hu, packetLen:%hu, payloadLength:%hu", (int)frame->frameType, length,
        packer->packetLen, packer->payloadLength);
    return length;
}

uint16_t EAT_PacketPackerAppendCryptoFrame(EAT_PacketPacker *packer, uint64_t offset, uint64_t length)
{
    uint16_t minFrameSize = EAT_GetMinCryptoFrameSize(offset, length);
    if (EAT_PackerFreeBytes(packer) <= minFrameSize) {
        return 0;
    }

    uint16_t maxWriteLen = (uint16_t)(EAT_PackerFreeBytes(packer) - minFrameSize);
    uint64_t pLen = EAT_MIN((uint64_t)maxWriteLen, length);
    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_CRYPTO, GetFrameCache(packer));
    if (f == NULL) {
        return 0U;
    }

    EAT_CryptoFrame *cFrame = EAT_CryptoFrameCast(f);
    cFrame->level = packer->encryptLevel;
    cFrame->offset = offset;
    cFrame->length = pLen;
    cFrame->cryptoData = NULL;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
        return 0U;
    }
    return (uint16_t)pLen;
}

uint16_t EAT_PacketPackerAppendStreamFrame(
    EAT_PacketPacker *packer, uint64_t streamId, uint64_t offset, uint64_t length, bool fin, bool isLastFrame)
{
    // Uses a general |EAT_FRAME_STREAM| frame type here and actual frame type will be modified in stream frame encode
    // function
    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_STREAM, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_StreamFrame *streamFrame = EAT_StreamFrameCast(f);
    streamFrame->streamId = streamId;
    streamFrame->offset = offset;
    streamFrame->length = length;
    // Sets FIN only if all data can be appended
    streamFrame->fin = fin;
    streamFrame->isLastFrame = isLastFrame;
    // Caller of this function ensures that the remaining space can contain stream frame header and the data with size
    // of |length|
    if (EAT_PacketPackerAppendCore(packer, f) == 0) {
        EAT_FrameDelete(f, GetFrameCache(packer));
        return 0;
    }
    return (uint16_t)length;
}

uint16_t EAT_PacketPackerAppendResetStreamFrame(
    EAT_PacketPacker *packer, uint64_t streamId, uint64_t errorCode, uint64_t finalSize)
{
    uint16_t frameSize = EAT_ResetStreamFrameSize(streamId, errorCode, finalSize);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_RESET_STREAM, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_ResetStreamFrame *resetStreamFrame = EAT_ResetStreamFrameCast(f);
    resetStreamFrame->streamId = streamId;
    resetStreamFrame->errorCode = errorCode;
    resetStreamFrame->finalSize = finalSize;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendStopSendingFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t errorCode)
{
    uint16_t frameSize = EAT_StopSendingFrameSize(streamId, errorCode);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_STOP_SENDING, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_StopSendingFrame *stopSendingFrame = EAT_StopSendingFrameCast(f);
    stopSendingFrame->streamId = streamId;
    stopSendingFrame->errorCode = errorCode;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendMaxStreamDataFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t maxData)
{
    uint16_t frameSize = EAT_MaxStreamDataFrameSize(streamId, maxData);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_MAX_STREAM_DATA, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_MaxStreamDataFrame *maxStreamDataFrame = EAT_MaxStreamDataFrameCast(f);
    maxStreamDataFrame->streamId = streamId;
    maxStreamDataFrame->maxData = maxData;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendStreamDataBlockedFrame(EAT_PacketPacker *packer, uint64_t streamId, uint64_t maxData)
{
    uint16_t frameSize = EAT_StreamDataBlockedFrameSize(streamId, maxData);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_STREAM_DATA_BLOCKED, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_StreamDataBlockedFrame *streamDataBlockedFrame = EAT_StreamDataBlockedFrameCast(f);
    streamDataBlockedFrame->streamId = streamId;
    streamDataBlockedFrame->maxData = maxData;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendMaxStreamsFrame(EAT_PacketPacker *packer, bool bidirectional, uint64_t maxStreamCount)
{
    uint16_t frameSize = EAT_MaxStreamsFrameSize(maxStreamCount);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_FrameType frameType;
    if (bidirectional) {
        frameType = EAT_FRAME_MAX_STREAMS;
    } else {
        frameType = EAT_FRAME_MAX_STREAMS_UNID;
    }
    EAT_Frame *f = EAT_FrameNew(frameType, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_MaxStreamsFrame *maxStreamsFrame = EAT_MaxStreamsFrameCast(f);
    maxStreamsFrame->maxStreamCount = maxStreamCount;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendStreamsBlockedFrame(
    EAT_PacketPacker *packer, bool bidirectional, uint64_t maxStreamCount)
{
    uint16_t frameSize = EAT_StreamsBlockedFrameSize(maxStreamCount);
    if (EAT_PackerFreeBytes(packer) < frameSize) {
        return 0;
    }

    EAT_FrameType frameType;
    if (bidirectional) {
        frameType = EAT_FRAME_STREAMS_BLOCKED;
    } else {
        frameType = EAT_FRAME_STREAMS_BLOCKED_UNID;
    }
    EAT_Frame *f = EAT_FrameNew(frameType, GetFrameCache(packer));
    if (f == NULL) {
        return 0;
    }

    EAT_StreamsBlockedFrame *streamsBlockedFrame = EAT_StreamsBlockedFrameCast(f);
    streamsBlockedFrame->maxStreamCount = maxStreamCount;
    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendPingFrame(EAT_PacketPacker *packer)
{
    if (EAT_PackerFreeBytes(packer) < EAT_PingFrameSize()) {
        return 0U;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_PING, GetFrameCache(packer));
    if (f == NULL) {
        return 0U;
    }

    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendMaxDataFrame(EAT_PacketPacker *packer, uint64_t size)
{
    if (EAT_PackerFreeBytes(packer) < EAT_MaxDataFrameSize(size)) {
        return 0U;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_MAX_DATA, GetFrameCache(packer));
    if (f == NULL) {
        return 0U;
    }
    EAT_MaxDataFrame *mdFrame = EAT_MaxDataFrameCast(f);
    mdFrame->maxDataSize = size;

    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

uint16_t EAT_PacketPackerAppendHandshakeDoneFrame(EAT_PacketPacker *packer)
{
    if (EAT_PackerFreeBytes(packer) < EAT_HandshakeDoneFrameSize()) {
        return 0U;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_HANDSHAKE_DONE, GetFrameCache(packer));
    if (f == NULL) {
        return 0U;
    }

    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

bool EAT_PacketPackerAppendAckFrame(EAT_PacketPacker *packer, EAT_AckFrame *ackFrame)
{
    if (EAT_PacketPackerAppendCore(packer, &ackFrame->frame) == 0U) {
        EAT_LOG_WARN("failed to append ack frame, largestAck %lu", ackFrame->largestAcked);
        return false;
    }

    return true;
}

uint16_t EAT_PacketPackerAppendConnectionCloseFrame(EAT_PacketPacker *packer, EAT_ConnectionCloseFrame *frame)
{
    uint16_t ret = EAT_PacketPackerAppendCore(packer, &frame->frame);
    if (ret != 0U) {
        packer->packet->hasConnectionCloseFrame = true;
    }
    return ret;
}

uint16_t EAT_PacketPackerAppendDatagramFrame(EAT_PacketPacker *packer, uint8_t *data, uint16_t dataLen)
{
    uint64_t pLen = dataLen;
    EAT_DatagramFrame dFrame;
    dFrame.frame.frameType = EAT_FRAME_DATAGRAM_WITH_LEN;
    dFrame.payload = data;
    dFrame.payloadLen = pLen;

    uint16_t tmp = EAT_PacketPackerAppendCore(packer, &dFrame.frame);
    if (tmp == 0U) {
        return 0;
    }
    return (uint16_t)pLen;
}

uint16_t EAT_PacketPackerAppendDataBlockedFrame(EAT_PacketPacker *packer, uint64_t size)
{
    if (EAT_PackerFreeBytes(packer) < EAT_DataBlockedFrameSize(size)) {
        return 0U;
    }

    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_DATA_BLOCKED, GetFrameCache(packer));
    if (f == NULL) {
        return 0U;
    }

    EAT_DataBlockedFrame *dbFrame = EAT_DataBlockedFrameCast(f);
    dbFrame->maxDataSize = size;

    uint16_t tmp = EAT_PacketPackerAppendCore(packer, f);
    if (tmp == 0U) {
        EAT_FrameDelete(f, GetFrameCache(packer));
    }
    return tmp;
}

void EAT_PacketPackerInitialize(EAT_PacketPacker *packer, EAT_Sender *sender)
{
    (void)memset_s(packer, sizeof(EAT_PacketPacker), 0, sizeof(EAT_PacketPacker));
    packer->sender = sender;
    packer->conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    packer->encryptLevel = EAT_ENCRYPTION_LEVEL_NUMS;
    packer->minPlainTextLen = 0;
    packer->maxPlainTextLen = sender->maxPacketLength;
}

void EAT_PacketPackerFinalize(EAT_PacketPacker *packer)
{
    if (packer->packet != NULL) {
        EAT_SerializedPacketDelete(packer->packet, packer->conn);
        packer->packet = NULL;
    }
}
