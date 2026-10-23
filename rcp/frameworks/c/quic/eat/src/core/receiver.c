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

#include "receiver.h"
#include "connection.h"
#include "packet_unpacker.h"
#include "clock.h"
#include "api.h"
#include "sender.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_RECEIVER

// The flow control window is doubled when more than (1 / ratio) of the current
// window is delivered to the app within 1 RTT.
#define EAT_RECV_BUFFER_DRAIN_RATIO 4

#define EAT_PACKET_NUM_BITMASK 0x03

#ifndef UINT8_WIDTH
#define UINT8_WIDTH 8
#endif

#define EAT_PACKET_SHORT_HEADER_KEY_PHASE_BIT 2

static inline uint8_t EAT_PacketShortHeaderKeyPhase(const uint8_t *buf)
{
    return (uint8_t)((buf[0] & 0x04) >> EAT_PACKET_SHORT_HEADER_KEY_PHASE_BIT);
}

EAT_ErrorCode EAT_ReceiverInitialize(EAT_Receiver *receiver, uint64_t recvWindow)
{
    EAT_ErrorCode err = EAT_PacketReceivedManagerInitialize(&receiver->receivedManager);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        return err;
    }
    EAT_PacketReceivedManagerSetAckConfig(&receiver->receivedManager,
        receiver->receivedManager.conn->base.config.ackFrequency, EAT_DEFAULT_DELAYED_ACK_TIMEOUT_US);

    receiver->recvWindow = recvWindow;
    receiver->bytesReceived = 0;
    receiver->bytesDeliveredAccumulator = 0;
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        receiver->largestPacketNumber[i] = EAT_FIRST_SENDING_PACKET_NUMBER;
    }
    receiver->receivedPacketList = NULL;
    receiver->receivedPacketListTail = &receiver->receivedPacketList;
    receiver->lastHeader.packetNumber = UINT64_MAX;
    return 0;
}

void EAT_ReceiverFinalize(EAT_Receiver *receiver)
{
    EAT_PacketReceivedManagerFinalize(&receiver->receivedManager);
    EAT_Connection *conn = EAT_CONTAINER_OF(receiver, EAT_Connection, packetReceiver);
    while (receiver->receivedPacketList != NULL) {
        EAT_Packet *packet = receiver->receivedPacketList;
        receiver->receivedPacketList = packet->next;
        EAT_BindingFreeReceivedPacket(conn->binding, packet);
    }
}

// Called when a packet has been received, but before it is validated or parsed.
void EAT_ReceiverOnReceivePackets(EAT_Receiver *receiver, EAT_Packet *receivedPackets, EAT_Packet **receivedPacketsTail)
{
    // inner module, no need to check the parameters, caller ensures that they are correct.
    if (receiver->receivedPacketList == NULL) {
        receiver->receivedPacketListTail = &receiver->receivedPacketList;
    }
    *(receiver->receivedPacketListTail) = receivedPackets;
    receiver->receivedPacketListTail = receivedPacketsTail;
}

static uint64_t EAT_Delta(uint64_t a, uint64_t b)
{
    // Since these are unsigned numbers, we can't just return abs(a - b)
    return (a < b) ? b - a : a - b;
}

static uint64_t EAT_ClosestTo(uint64_t target, uint64_t a, uint64_t b)
{
    return (EAT_Delta(target, a) < EAT_Delta(target, b)) ? a : b;
}

static bool EAT_ReceiverCalculatePacketNumber(
    EAT_Receiver *receive, EAT_PacketType pkt, uint64_t pkn, uint8_t pknLen, uint64_t *res)
{
    EAT_PacketNumberSpace pnSpace = EAT_PktTypeToPktNumSpace(pkt);
    if (pnSpace >= EAT_PKT_NUM_SPC_NUMS) {
        return false;
    }

    uint64_t basePacketNumber = receive->largestPacketNumber[pnSpace];
    const uint64_t epochDelta = UINT64_C(1) << (UINT8_WIDTH * pknLen);
    uint64_t nextPacketNumber = basePacketNumber + 1;
    uint64_t epoch = basePacketNumber & ~(epochDelta - 1);
    uint64_t prevEpoch = epoch - epochDelta;
    uint64_t nextEpoch = epoch + epochDelta;

    *res =
        EAT_ClosestTo(nextPacketNumber, epoch + pkn, EAT_ClosestTo(nextPacketNumber, prevEpoch + pkn, nextEpoch + pkn));
    return true;
}

static inline void EAT_ReceiverUpdateLargestPacketNumber(EAT_Receiver *receive, EAT_PacketType pkt, uint64_t pkn)
{
    EAT_PacketNumberSpace pnSpace = EAT_PktTypeToPktNumSpace(pkt);
    if (pnSpace < EAT_PKT_NUM_SPC_NUMS && receive->largestPacketNumber[pnSpace] < pkn) {
        receive->largestPacketNumber[pnSpace] = pkn;
    }
}
static uint16_t EAT_ProcessPacketTPHeader(
    EAT_Packet *receivedPackets, EAT_Connection *conn, uint64_t *pkn, EAT_PacketType *pkt)
{
    uint8_t *buffer = receivedPackets->buffer;
    uint32_t bufferLen = receivedPackets->length;
    EAT_TPPacketHeaderInfo hInfo = {0};
    uint16_t headerLen = EAT_PacketUnpackerDecodeTPHeader(&hInfo, buffer, bufferLen);
    if (headerLen == 0U || headerLen >= bufferLen) {
        EAT_LOG_WARN("bufferLen error, headLen:%u bufferLen:%u", headerLen, bufferLen);
        return 0;
    }
    if (!EAT_ConnOnPacketHeader(conn, hInfo.srcCid, EAT_DEFAULT_CID_LEN)) {
        EAT_LOG_WARN("connection reject: packet %u type %d", hInfo.packetNumber, (int)hInfo.packetType);
        return 0;
    }
    *pkt = hInfo.packetType;
    *pkn = hInfo.packetNumber;
    return headerLen;
}

static void EAT_ProcessVerNegPacket(EAT_Connection *conn, uint8_t *buffer, uint32_t bufferLen)
{
    uint16_t tempLen =
        sizeof(struct EAT_PacketLongHeader) + conn->dstCid->length + sizeof(uint8_t) + conn->srcCid->length;
    uint32_t supportVersion;
    uint32_t chosenVersion = 0;
    size_t len = (bufferLen - tempLen) / sizeof(uint32_t);
    uint32_t oldVersion = conn->quicVersion;
    for (size_t i = 0; i < len; i++) {
        if (chosenVersion != 0U) {
            break;
        }
        int ret = memcpy_s(&supportVersion, sizeof(supportVersion), buffer + tempLen, sizeof(uint32_t));
        if (ret != EOK) {
            EAT_LOG_ERR("error in memcpy_s, %d", ret);
            return;
        }
        if (htonl(oldVersion) == supportVersion) {
            return;
        }
        tempLen += sizeof(uint32_t);
        for (size_t j = 0; j < EAT_GetSupportedVersionNums(); j++) {
            uint32_t curVer = EAT_GetSupportedVersion(j);
            if (htonl(curVer) == supportVersion) {
                chosenVersion = curVer;
                EAT_LOG_INFO("Version Negotation that includes the current version: %u", chosenVersion);
                break;
            }
        }
    }
    if (chosenVersion == 0U) {
        EAT_ConnTearDown(conn, true, true, EAT_TRANSPORT_ERROR_CONNECTION_REFUSED,
            "Version Negotation contained no supported versions");
    } else {
        EAT_LOG_INFO("Version Negotation restart from the %u to the current version: %u", oldVersion, chosenVersion);
        if (!EAT_ConnStartConnection(conn, chosenVersion)) {
            EAT_ConnTearDown(conn, true, true, EAT_TRANSPORT_ERROR_CONNECTION_REFUSED,
                "Reconnection fails after version negotiation.");
        }
        conn->versionNegotiated = true;
    }
}

static bool EAT_ProcessPacketLongHeaderVersion(
    uint8_t *buffer, uint32_t bufferLen, EAT_Connection *conn, EAT_PacketHeaderInfo *hInfo)
{
    if (hInfo->version == 0) {
        if (conn->base.role == EAT_CLIENT) {
            if (conn->versionNegotiated) {
                return false;
            }
            EAT_LOG_DTL("Client Received Version Negotation");
            EAT_ProcessVerNegPacket(conn, buffer, bufferLen);
            return false;
        }
        EAT_LOG_WARN("Server Received Version Negotation");
        return false;
    }
    if (conn->base.role == EAT_SERVER) {
        if (!EAT_IsSupportedVersion(hInfo->version)) {
            EAT_SenderSendVerNeg(&conn->packetSender);
            EAT_ConnTearDown(conn, true, true, EAT_TRANSPORT_ERROR_CONNECTION_REFUSED, NULL);
            return false;
        }
        if (conn->quicVersion == EAT_QUIC_VERSION_LATEST) {
            conn->quicVersion = hInfo->version;
        }
    }
    if (conn->base.role == EAT_CLIENT) {
        conn->versionNegotiated = true;
    }
    if (hInfo->version != conn->quicVersion) {
        EAT_LOG_WARN("conn:%lu version mismatch: packet=%u, conn=%u", EAT_GetConnSrcCid(conn), hInfo->version,
            conn->quicVersion);
        return false;
    }
    return true;
}

static bool EAT_PacketRemoveHeaderProtection(
    EAT_Connection *conn, EAT_EncryptionLevel encryptLevel, uint16_t headerLen, uint8_t *buffer, uint16_t bufferLen)
{
    // The sample starts 4 bytes after the start of the packet number.
    uint16_t sampleOffset = headerLen + EAT_DEFAULT_PACKET_NUMBER_LEN;
    if (bufferLen < sampleOffset + EAT_HP_SAMPLE_LEN) {
        return false;
    }

    uint8_t mask[EAT_HP_MASK_LEN];
    (void)memset_s(mask, EAT_HP_MASK_LEN, 0, EAT_HP_MASK_LEN);
    EAT_ParameterForGenHp hpParam = {encryptLevel, false, &buffer[sampleOffset], mask, EAT_HP_MASK_LEN};
    EAT_ErrorCode err = EAT_CryptoGenerateHpMask(&conn->crypto, &hpParam);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_WARN("Applying header protection failed.");
        return false;
    }

    // Apply the mask to the 4 (long header) or 5 (short header) least significant bits of the first byte.
    uint8_t bitmask = SHORT_HDR_PROTECT_BITMASK;
    if (EAT_EncryptionLevelToPktType(encryptLevel) != EAT_PKT_TYPE_SHORT) {
        bitmask = LONG_HDR_PROTECT_BITMASK;
    }

    uint8_t *apply = buffer;
    *apply ^= ((mask[0] & bitmask));

    uint16_t pnLength = (buffer[0] & EAT_PACKET_NUM_BITMASK) + 1;
    uint16_t pnOffset = headerLen;
    // Apply the rest of the mask to the packet number.
    apply = &buffer[pnOffset];
    for (uint16_t i = 0; i < pnLength; ++i) {
        apply[i] ^= mask[i + 1];
    }
    return true;
}

static uint16_t EAT_ProcessPacketHeader(
    uint8_t *buffer, uint32_t bufferLen, EAT_Connection *conn, EAT_PacketHeaderInfo *hInfo)
{
    hInfo->disableEncrypt = conn->base.config.disableEncrypt;
    uint16_t headerLen =
        EAT_PacketUnpackerDecodeHeader(hInfo, buffer, bufferLen, conn->cidLength, conn->base.config.headerVersion);
    if (headerLen == 0U || headerLen >= bufferLen) {
        EAT_LOG_WARN("bufferLen error, headLen:%u bufferLen:%u", headerLen, bufferLen);
        return 0;
    }

    if (!EAT_ConnOnPacketHeader(conn, hInfo->srcCid, hInfo->srcCidLen)) {
        EAT_LOG_WARN("connection reject: packet %lu type %d", hInfo->packetNumber, (int)hInfo->packetType);
        return 0;
    }

    if (hInfo->isLong && !EAT_ProcessPacketLongHeaderVersion(buffer, bufferLen, conn, hInfo)) {
        // Skip version check for Retry packets - they use Initial encryption level
        if (hInfo->packetType != EAT_PKT_TYPE_RETRY) {
            return 0;
        }
    }

    // Remove the packet header protection after the payload is decrypted.
    if (!hInfo->disableEncrypt && EAT_IsHeaderProtectedPkt(conn->base.config.headerVersion, hInfo->version,
                                      hInfo->packetType == EAT_PKT_TYPE_SHORT)) {
        EAT_EncryptionLevel level = EAT_PktTypeToEncryptionLevel(hInfo->packetType);
        if (!EAT_ConnIsDecryptionKeyAvailable(conn, level)) {
            EAT_LOG_WARN("decryption key unavailable for pkt %lu of level %d.", hInfo->packetNumber, (int)level);
            return 0;
        }
        EAT_PacketRemoveHeaderProtection(conn, level, headerLen, buffer, bufferLen);
        // calculate packet number for wire after remove header protection
        hInfo->packetNumberLen = (buffer[0] & EAT_PACKET_NUM_BITMASK) + 1;
    }

    if (bufferLen <= headerLen + hInfo->packetNumberLen) {
        return 0;
    }
    EAT_PacketUnpackerDecodePackerNumber(&hInfo->packetNumber, hInfo->packetNumberLen, &buffer[headerLen]);
    headerLen += hInfo->packetNumberLen;
    hInfo->key_phase = EAT_PacketShortHeaderKeyPhase(buffer);
    return headerLen;
}

static void EAT_ReceiverUpdateKeyPhase(EAT_Connection *conn, EAT_PacketType pktType, EAT_EncryptionLevel encryptLevel,
    uint32_t key_phase, uint64_t pkn, uint64_t packetNumber)
{
    /* only QUIC protocol uses key phase */
    if (conn->protocol != EAT_PROTOCOL_QUIC) {
        return;
    }

    /* check if key phase update is needed: SHORT packet + 1RTT + key_phase mismatch + first packet in new phase */
    bool needUpdate = (pktType == EAT_PKT_TYPE_SHORT) &&
        (encryptLevel == EAT_ENCRYPTION_LEVEL_1_RTT) &&
        (key_phase != conn->keyPhase.nextInKeyPhase) &&
        (pkn > conn->keyPhase.keyPhaseRecvPn);

    if (!needUpdate) {
        return;
    }

    EAT_LOG_DTL("key phase update triggered: pktType=SHORT, encryptLevel=1RTT, key_phase=%u, nextInKeyPhase=%u, "
                "pkn=%lu, keyPhaseRecvPn=%lu",
        key_phase, conn->keyPhase.nextInKeyPhase, pkn, conn->keyPhase.keyPhaseRecvPn);

    /* update RX key */
    if (EAT_CryptoDeriveUpdatedKeys(&conn->crypto, EAT_KEY_TYPE_RX_READ) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_WARN("RX key update failed");
        return;
    }

    conn->keyPhase.keyPhaseRecvPn = packetNumber;
    conn->keyPhase.nextInKeyPhase ^= 1;
    EAT_LOG_DTL("RX key updated, keyPhaseRecvPn=%lu, nextInKeyPhase=%u",
        conn->keyPhase.keyPhaseRecvPn, conn->keyPhase.nextInKeyPhase);

    /* update TX key */
    if (EAT_CryptoDeriveUpdatedKeys(&conn->crypto, EAT_KEY_TYPE_TX_WRITE) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_WARN("TX key update failed");
        return;
    }

    conn->keyPhase.curOutKeyPhase ^= 1;
    EAT_LOG_DTL("TX key updated, curOutKeyPhase=%u", conn->keyPhase.curOutKeyPhase);
}


static uint32_t EAT_ReceiverProcessPacket(
    EAT_Receiver *receiver, EAT_Connection *conn, EAT_Packet *receivedPackets, uint8_t *buffer, uint32_t bufferLen)
{
    uint32_t pktLen;
    uint16_t headerLen;  // include |Packet Number fields|
    uint64_t pkn;
    EAT_PacketType pktType;
    uint8_t pknLen;
    EAT_PacketHeaderInfo hInfo = {0};
    if (conn->base.config.headerVersion == EAT_HEAD_VERSION_V1) {
        if ((headerLen = EAT_ProcessPacketTPHeader(receivedPackets, conn, &pkn, &pktType)) == 0) {
            return bufferLen;
        }
        pktLen = bufferLen;
        pknLen = EAT_DEFAULT_PACKET_NUMBER_LEN;
    } else {
        if ((headerLen = EAT_ProcessPacketHeader(buffer, bufferLen, conn, &hInfo)) == 0) {
            return bufferLen;
        }
        pkn = hInfo.packetNumber;
        pktType = hInfo.packetType;
        pknLen = hInfo.packetNumberLen;

        if (pktType == EAT_PKT_TYPE_RETRY) {
            uint8_t *odcid = conn->dstCid->data;
            uint8_t odcidLen = conn->dstCid->length;
            if (!EAT_CryptoVerifyRetryTag(&conn->crypto, odcid, odcidLen, buffer, bufferLen)) {
                EAT_LOG_WARN("conn:%lu Retry tag verification failed", EAT_GetConnSrcCid(conn));
                return bufferLen;
            }

            if (hInfo.retryTokenLen == 0 || hInfo.retryTokenLen > UINT32_MAX) {
                EAT_LOG_WARN("conn:%lu invalid token len=%lu", EAT_GetConnSrcCid(conn), hInfo.retryTokenLen);
                return bufferLen;
            }

            if (conn->token != NULL) {
                (void)memset_s(conn->token, conn->tokenLen, 0, conn->tokenLen);
                free(conn->token);
                conn->token = NULL;
                conn->tokenLen = 0;
            }

            uint32_t retryTokenRcvd = (uint32_t)hInfo.retryTokenLen;
            conn->token = (uint8_t*)malloc(retryTokenRcvd);
            if (conn->token == NULL) {
                EAT_LOG_ERR("conn:%lu failed to allocate token, len=%u", EAT_GetConnSrcCid(conn), retryTokenRcvd);
                return bufferLen;
            }
            (void)memcpy_s(conn->token, retryTokenRcvd, hInfo.retryToken, retryTokenRcvd);
            conn->tokenLen = retryTokenRcvd;

            // Reset connection state for retry
            EAT_ConnOnRetryReceived(conn, hInfo.dstCid, hInfo.dstCidLen);
            return bufferLen;
        }

        pktLen = (uint32_t)(headerLen + hInfo.payloadLength - hInfo.packetNumberLen);
        if (pktLen > bufferLen) {
            EAT_LOG_WARN("packet header length %hu or payload length %hu error, bufferLen %u", headerLen,
                hInfo.payloadLength, bufferLen);
            return bufferLen;
        }
    }
    EAT_LOG_DTL("headerVersion:%d, headerLen:%hu, pktLen %u, bufferLen:%u", (int)conn->base.config.headerVersion,
        headerLen, pktLen, bufferLen);
    EAT_EncryptionLevel encryptLevel = EAT_PktTypeToEncryptionLevel(pktType);
    // calculate packet number for wire after remove header protection
    if (!EAT_ReceiverCalculatePacketNumber(receiver, pktType, pkn, pknLen, &receiver->lastHeader.packetNumber)) {
        EAT_LOG_WARN("fail to calculate packet number from wire value %lu", pkn);
        return pktLen;
    }
    EAT_LOG_DTL("packet:%s, number:%lu, calculated number:%lu, version:%u, dstCidLen:%hhu, srcCidLen:%hhu, "
                "headerLen:%hu, payloadLength:%hu, "
                "key_phase:%u",
        EAT_PacketTypeToStr(hInfo.packetType), hInfo.packetNumber, receiver->lastHeader.packetNumber, hInfo.version,
        hInfo.dstCidLen, hInfo.srcCidLen, headerLen, hInfo.payloadLength, hInfo.key_phase);
    receiver->lastHeader.packetType = pktType;
    receiver->lastHeader.ecn = (EAT_Ecn)receivedPackets->ecn;
    receiver->lastHeader.bufferLen = bufferLen;

    EAT_ReceiverUpdateKeyPhase(conn, pktType, encryptLevel, hInfo.key_phase, receiver->lastHeader.packetNumber,
        receiver->lastHeader.packetNumber);

    EAT_ParameterForEncrypt encryptParam = {encryptLevel, receiver->lastHeader.packetNumber, &buffer[headerLen],
        (uint16_t)(pktLen - headerLen), &buffer[headerLen], headerLen};
    uint32_t outputLen = (uint32_t)EAT_ConnDecryptPacket(conn, &encryptParam);
    if (outputLen == 0) {
        EAT_LOG_WARN("fail to decrypt received packet");
        return pktLen;
    }

    EAT_LOG_DTL("conn %d receive packet type %d number %lu", (int)conn->base.role, (int)pktType,
        receiver->lastHeader.packetNumber);

    conn->base.eat->stats.lastRecvPacket++;
    EAT_ReceiverUpdateLargestPacketNumber(receiver, pktType, receiver->lastHeader.packetNumber);
    EAT_PacketUnpackerProcessFrameData(conn, receivedPackets, &buffer[headerLen], (uint16_t)outputLen, encryptLevel);
    EAT_PacketReceivedManagerOnPacketReceived(
        &receiver->receivedManager, &receiver->lastHeader, receiver->lastReceivedPacketTime);

    return pktLen;
}

static void EAT_ReceiverProcessUdpPacket(EAT_Receiver *receiver, EAT_Packet *receivedPackets)
{
    uint8_t *buffer = receivedPackets->buffer;
    uint32_t bufferLen = receivedPackets->length;
    EAT_Connection *conn = EAT_CONTAINER_OF(receiver, EAT_Connection, packetReceiver);
    receiver->lastReceivedPacketTime = conn->roundStartTime;

    while (bufferLen > 0) {
        uint32_t pktLen = EAT_ReceiverProcessPacket(receiver, conn, receivedPackets, buffer, bufferLen);
        buffer += pktLen;
        bufferLen -= pktLen;
    }
}

void EAT_ReceiverProcessPendingPackets(EAT_Receiver *receiver)
{
    uint16_t packetsConsume = 0;
    EAT_Connection *conn = EAT_CONTAINER_OF(receiver, EAT_Connection, packetReceiver);
    while (1) {
        // connection shutdown
        if ((conn->state.isClosedByPeer == 1U) || (conn->state.isClosedByLocal == 1U)) {
            break;
        }

        if (packetsConsume > conn->base.config.maxPacketsPerRecv) {
            break;
        }

        if (receiver->receivedPacketList == NULL) {
            break;
        }

        EAT_Packet *packet = receiver->receivedPacketList;
        receiver->receivedPacketList = packet->next;
        EAT_ReceiverProcessUdpPacket(receiver, packet);
        EAT_BindingFreeReceivedPacket(conn->binding, packet);
        ++packetsConsume;
    }

    EAT_ConnMaybeSendAck(conn);
}

void EAT_ReceiverOnBytesReceived(EAT_Receiver *receiver, uint64_t bytes)
{
    receiver->bytesReceived += bytes;
    if (receiver->bytesReceived > receiver->recvWindow) {
        EAT_LOG_ERR("bytes %lu over receiver window %lu", receiver->bytesReceived, receiver->recvWindow);
        EAT_Connection *conn = EAT_CONTAINER_OF(receiver, EAT_Connection, packetReceiver);
        EAT_ConnTearDown(conn, true, false, EAT_TRANSPORT_ERROR_FLOW_CONTROL_ERROR, "Flow control violation failed.");
    }
}

void EAT_ReceiverOnBytesDelivered(EAT_Receiver *receiver, uint64_t bytes)
{
    receiver->bytesDeliveredAccumulator += bytes;
    receiver->recvWindow += bytes;
    EAT_Connection *conn = EAT_CONTAINER_OF(receiver, EAT_Connection, packetReceiver);
    if (receiver->bytesDeliveredAccumulator < (conn->base.config.receiveWindow / EAT_RECV_BUFFER_DRAIN_RATIO)) {
        return;
    }
    receiver->bytesDeliveredAccumulator = 0;
    EAT_SenderSendMaxData(&conn->packetSender);
}