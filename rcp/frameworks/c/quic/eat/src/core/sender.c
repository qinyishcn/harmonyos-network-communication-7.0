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

#include "sender.h"

#include <stdint.h>

#include "log.h"
#include "connection.h"
#include "packet_received_manager.h"
#include "platform_mutex.h"
#include "clock.h"
#include "packet_packer.h"

#include "stream.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_SENDER

EAT_ErrorCode EAT_SenderInitialize(EAT_Sender *sender)
{
    EAT_LOG_DTL("initializing packet sender");
    EAT_ErrorCode err = EAT_PacketSentManagerInitialize(&sender->sentManager);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        return err;
    }

    sender->maxPacketLength = EAT_DEFAULT_PACKET_LEN;
    sender->encryptLevel = EAT_ENCRYPTION_LEVEL_INITIAL;
    PACKET_NUMBER_SPACE_FOR_EACH(i)
    {
        sender->nextPacketNumber[i] = EAT_FIRST_SENDING_PACKET_NUMBER;
    }

    sender->sendWindow = EAT_DEFAULT_INITIAL_SEND_WINDOW;
    sender->sentBytes = 0U;

    sender->sendFlags = 0U;
    HLIST_INIT(&sender->pendingPacketList);
    sender->pendingTimerTransmissionCount = 0;
    sender->packetRetransmitted = 0;

    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_SenderFinalize(EAT_Sender *sender)
{
    EAT_SerializedPacket *pkt = NULL;
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    HLIST_FOR_EACH_POP(pkt, EAT_SerializedPacket, node, &sender->pendingPacketList)
    {
        EAT_SerializedPacketDelete(pkt, conn);
    }
    EAT_PacketSentManagerFinalize(&sender->sentManager);
    EAT_LOG_DTL("packet sender was destroyed");
}

void EAT_SenderSetConnectionNotifier(EAT_Sender *sender, EAT_ConnectionNotifier *notifier)
{
    EAT_PacketSentManagerSetConnectionNotifier(&sender->sentManager, notifier);
}

uint64_t EAT_SenderGetLargestSentPacket(EAT_Sender *sender, EAT_EncryptionLevel level)
{
    EAT_PacketNumberSpace space = EAT_EncryptionLevelToPktNumSpace(level);
    if (space >= EAT_PKT_NUM_SPC_NUMS) {
        return UINT64_MAX;
    }

    return sender->sentManager.largestSentPackets[space];
}

void EAT_SenderSetEncryptionLevel(EAT_Sender *sender, EAT_EncryptionLevel level)
{
    sender->encryptLevel = level;
}

void EAT_SenderSetMaxPacketLen(EAT_Sender *sender, uint16_t len)
{
    EAT_LOG_DTL("update max packet length from %hu to %hu", sender->maxPacketLength, len);
    sender->maxPacketLength = len;
}

void EAT_SenderUpdateSendWindow(EAT_Sender *sender, uint64_t window)
{
    if (window <= sender->sendWindow) {
        return;
    }

    EAT_LOG_DTL("update send window to %lu", window);
    sender->sendWindow = window;
}

static void EAT_SenderProactivelySendPing(EAT_Sender *sender, EAT_Connection *conn)
{
    // 判断是否需要发送可重传帧（一个PING）来请求对端的ack
    if (!EAT_ConnIsNeedToSendRetransFrames(conn)) {
        return;
    }

    EAT_ConnResetPktNumWithNoRetransFrames(conn);
    EAT_SenderSendPing(sender);
}

static bool EAT_SenderConsumeAck(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    EAT_ConnSetAckAlarm(conn);
    EAT_PacketReceivedManager *receivedManager = &conn->packetReceiver.receivedManager;
    uint64_t now = EAT_CurrentTimeUs64();
    conn->state.timeOfLastSentAck = now;
    EAT_PacketNumberSpace space = EAT_PacketReceivedManagerGetNeedAckSpace(receivedManager, now);
    if (space == EAT_PKT_NUM_SPC_NUMS) {  // no ack need to send
        sender->sendFlags &= ~EAT_SEND_FLAG_ACK;
        return true;
    }

    if (EAT_EncryptionLevelToPktNumSpace(packer->encryptLevel) != space) {
        return true;
    }

    EAT_AckFrame *ackFrame = EAT_PacketReceivedManagerGetAckFrame(receivedManager, space, now);
    if (ackFrame == NULL) {
        sender->sendFlags &= ~EAT_SEND_FLAG_ACK;
        return true;
    }

    uint16_t requiredLength = EAT_FrameGetSize(&ackFrame->frame);
    if (EAT_PackerFreeBytes(packer) < requiredLength) {
        return false;
    }

    // try to append ack frame to current packet
    EAT_LOG_DTL("appending ack frame with largestAcked %lu in space %d", ackFrame->largestAcked, (int)space);
    if (!EAT_PacketPackerAppendAckFrame(packer, ackFrame)) {
        return false;
    }

    sender->sendFlags &= ~EAT_SEND_FLAG_ACK;
    EAT_PacketReceivedManagerOnAckSent(receivedManager, space, ackFrame, now);

    if (conn->base.config.updateRangeWithPeerKnowsLargestAck) {
        EAT_SenderProactivelySendPing(sender, conn);
    }
    return true;
}

static inline bool EAT_SenderIsWriteBlocked(EAT_Sender *sender, EAT_Connection *conn)
{
    return (sender->packetsSentPerFlush >= conn->base.config.maxPacketsPerSend) || sender->isIoBlocked;
}

static inline bool EAT_SenderIsCongestionControlCanSend(EAT_Sender *sender, EAT_Connection *conn)
{
    if (!EAT_ConnIsCongestionControlEnabled(conn)) {
        return true;
    }
    return EAT_CongestionSenderCanSend(&sender->sentManager.ccSender, sender->sentManager.inFlightBytes);
}

static bool EAT_SenderCanGeneratePacket(EAT_Sender *sender, EAT_Connection *conn)
{
    if (EAT_SenderIsWriteBlocked(sender, conn) || sender->packetCountInUse >= EAT_PACKET_NUMBER_QUEUE_MAX_SIZE) {
        return false;
    }

    if (sender->pendingTimerTransmissionCount > 0 || EAT_PacketSentManagerIsInPowerStart(&sender->sentManager)) {
        return true;
    }

    if (EAT_ConnIsPacingAlarmSet(conn)) {
        return false;
    }

    return EAT_SenderIsCongestionControlCanSend(sender, conn);
}

static void EAT_SenderMtuDiscoveryFrames(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if (EAT_SenderIsWriteBlocked(sender, conn)) {
        return;
    }

    EAT_PacketPackerFlushAndCreateNewPacket(packer, EAT_ENCRYPTION_LEVEL_1_RTT);
    if (conn->base.config.disableEncrypt) {
        packer->minPlainTextLen = conn->mtuDiscovery.mtud;
        packer->maxPlainTextLen = conn->mtuDiscovery.mtud;
    } else {
        packer->minPlainTextLen = conn->mtuDiscovery.mtud - (uint16_t)EAT_CRYPTO_RESERVED_LEN;
        packer->maxPlainTextLen = conn->mtuDiscovery.mtud - (uint16_t)EAT_CRYPTO_RESERVED_LEN;
    }
    if (EAT_PacketPackerAppendPingFrame(packer) != 0U) {
        conn->mtuDiscovery.mtuPnum[conn->mtuDiscovery.tries] = packer->packet->packetNumber;
        sender->sendFlags &= ~EAT_SEND_FLAG_PMTU_DISCOVER;
    }
    EAT_PacketPackerFlush(packer);
}

static void EAT_SenderConsumeCryptoData(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    while (EAT_SenderCanGeneratePacket(sender, conn)) {
        EAT_EncryptionLevel level = EAT_ENCRYPTION_LEVEL_NUMS;
        uint64_t offset = 0;
        uint64_t length = 0;
        EAT_CryptoGetPendingCryptoDataInfo(&conn->crypto, &level, &offset, &length);
        if ((length == 0) || (level == EAT_ENCRYPTION_LEVEL_NUMS)) {
            break;
        }

        if ((packer->encryptLevel != level) && !EAT_PacketPackerFlushAndCreateNewPacket(packer, level)) {
            EAT_LOG_WARN("fail to create new packet for crypto frame of level %d.", (int)level);
            break;
        }

        uint16_t cryptoHeaderLen = EAT_GetMinCryptoFrameSize(offset, length);
        uint16_t freeBytes = EAT_PackerFreeBytes(packer);
        if (freeBytes <= cryptoHeaderLen) {
            if (!EAT_PacketPackerFlushAndCreateNewPacket(packer, level)) {
                EAT_LOG_WARN("fail to create new packet for crypto of level %d.", (int)level);
                break;
            }
            freeBytes = EAT_PackerFreeBytes(packer);
        }

        uint64_t maxWriteLen = (uint64_t)(freeBytes - cryptoHeaderLen);
        if (length > maxWriteLen) {
            // re-calculate length to write base on the free bytes of current packet
            length = maxWriteLen;
            // re-calculate header length base on the max data can write to current packet
            cryptoHeaderLen = EAT_GetMinCryptoFrameSize(offset, maxWriteLen);
        }

        uint8_t *buffer = &packer->plainText[packer->packetLen + cryptoHeaderLen];
        if (!EAT_CryptoReadPendingCryptoData(&conn->crypto, level, offset, length, buffer)) {
            EAT_LOG_WARN("Failed to copy crypto data to packet buffer, offset: %lu, length: %lu", offset, length);
            break;
        }

        if (EAT_PacketPackerAppendCryptoFrame(packer, offset, length) > 0) {
            EAT_CryptoOnCryptoDataConsumed(&conn->crypto, level, offset, length);
        }
    }

    if (!EAT_CryptoHasPendingCryptoData(&conn->crypto)) {
        sender->sendFlags &= ~EAT_SEND_FLAG_CRYPTO;
    }
}

static bool EAT_SenderSentConnectionClose(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    EAT_FrameType frameType = (conn->state.isClosedByApp == 1U) && (conn->state.isClosedByPeer == 0U)
                                  ? EAT_FRAME_CONNECTION_CLOSE_BY_APP
                                  : EAT_FRAME_CONNECTION_CLOSE;
    if (conn->closeDetailLen > UINT16_MAX) {
        EAT_LOG_WARN("closeDetailLen %u exceeds maximum, truncating", conn->closeDetailLen);
        return false;
    }
    uint16_t length = EAT_ConnectionCloseFrameSize(
        frameType, conn->closeErrorCode, (uint16_t)conn->closeDetailLen, conn->abnormalFrame);
    if (EAT_PackerFreeBytes(packer) < length) {
        return false;
    }

    EAT_Frame *f = EAT_FrameNew(frameType, &conn->freeFrames);
    if (f == NULL) {
        return false;
    }
    EAT_ConnectionCloseFrame *frame = EAT_ConnectionCloseFrameCast(f);
    frame->errorCode = conn->closeErrorCode;
    frame->frameType = conn->abnormalFrame;
    frame->reasonPhraseLength = conn->closeDetailLen;
    frame->reasonPhrase = conn->closeDetail;
    if (EAT_PacketPackerAppendConnectionCloseFrame(packer, frame) != 0U) {
        sender->sendFlags &= ~EAT_SEND_FLAG_CONNECTION_CLOSE;
        return true;
    }
    EAT_FrameDelete(f, &conn->freeFrames);
    return false;
}

static inline bool EAT_SenderCreateNewPacket(
    EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if (!EAT_SenderCanGeneratePacket(sender, conn)) {
        return false;
    }

    return (EAT_PacketPackerCreateNewPacket(packer, sender->encryptLevel, false) == EAT_ERROR_CODE_SUCCESS);
}

static inline bool EAT_SenderCreateVerNegPacket(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if (!EAT_SenderCanGeneratePacket(sender, conn)) {
        return false;
    }
    return (EAT_PacketPackerCreateNewPacket(packer, sender->encryptLevel, true) == EAT_ERROR_CODE_SUCCESS);
}

static void EAT_SenderConsumeStreamControlData(
    EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer, EAT_Stream *stream)
{
    while ((stream->streamSendFlags & EAT_STREAM_SEND_FLAG_CONTROL_FRAMES) != 0U) {
        if ((EAT_PackerFreeBytes(packer) <= MIN_FRAME_SIZE) &&
            !EAT_SenderCreateNewPacket(sender, conn, packer)) {
            break;
        }

        uint32_t streamSendFlags = stream->streamSendFlags;
        if ((streamSendFlags & EAT_STREAM_SEND_FLAG_RESET) != 0) {
            if (EAT_PacketPackerAppendResetStreamFrame(
                    packer, stream->streamId, (uint64_t)stream->resetError, stream->sentBytes) == 0U) {
                EAT_PacketPackerFlush(packer);
                continue;
            }
            stream->streamSendFlags &= ~EAT_STREAM_SEND_FLAG_RESET;
        }

        if ((streamSendFlags & EAT_STREAM_SEND_FLAG_STOP_SENDING) != 0) {
            if (EAT_PacketPackerAppendStopSendingFrame(packer, stream->streamId, stream->stopSendingError) == 0U) {
                EAT_PacketPackerFlush(packer);
                continue;
            }
            stream->streamSendFlags &= ~EAT_STREAM_SEND_FLAG_STOP_SENDING;
        }

        if ((streamSendFlags & EAT_STREAM_SEND_FLAG_MAX_DATA) != 0) {
            if (EAT_PacketPackerAppendMaxStreamDataFrame(
                    packer, stream->streamId, stream->receiveBuffer.windowOffset) == 0U) {
                EAT_PacketPackerFlush(packer);
                continue;
            }
            stream->streamSendFlags &= ~EAT_STREAM_SEND_FLAG_MAX_DATA;
        }

        if ((streamSendFlags & EAT_STREAM_SEND_FLAG_DATA_BLOCKED) != 0) {
            if (EAT_PacketPackerAppendStreamDataBlockedFrame(packer, stream->streamId, stream->sendWindowOffset) ==
                0U) {
                EAT_PacketPackerFlush(packer);
                continue;
            }
            stream->streamSendFlags &= ~EAT_STREAM_SEND_FLAG_DATA_BLOCKED;
        }
    }
}

static void EAT_SenderConsumeStreamData(
    EAT_Stream *stream, EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    bool needCreateNewPacket = (packer->headerLength == 0);
    while (EAT_StreamCanWriteData(stream, EAT_SenderGetRemainingSendWindow(sender))) {
        if (needCreateNewPacket && !EAT_SenderCreateNewPacket(sender, conn, packer)) {
            break;
        }

        uint64_t offset = 0;
        uint64_t length = 0;
        // Indicates whether the next data block is the last block
        bool fin = false;
        EAT_StreamGetNextSendDataInfo(stream, EAT_SenderGetRemainingSendWindow(sender), &offset, &length, &fin);

        // Every STREAM frame is the last frame in the packet
        // protection to work; otherwise, padding will be added. Now, if an empty FIN is sent, |streamFrameHeaderSize +
        // totalCopyLength| is 2. Tests that case later and see whether this check need to be added
        uint16_t streamFrameHeaderSize = EAT_GetMinStreamFrameSize(stream->streamId, offset, true);
        if (EAT_PackerFreeBytes(packer) <= streamFrameHeaderSize) {
            EAT_PacketPackerFlush(packer);
            if (!EAT_SenderCreateNewPacket(sender, conn, packer)) {
                break;
            }
        }

        uint8_t *buffer = &packer->plainText[packer->packetLen + streamFrameHeaderSize];
        uint64_t bufferLength = EAT_PackerFreeBytes(packer) - streamFrameHeaderSize;
        // Determine the number of bytes we need to copy to the packet buffer
        uint64_t totalCopyLength = (bufferLength < length) ? bufferLength : length;
        if (!EAT_StreamCopyStreamData(stream, buffer, offset, totalCopyLength)) {
            EAT_LOG_ERR("Failed to copy stream data to packet buffer, stream ID: %lu, offset: %lu, copyLength: %lu",
                stream->streamId, offset, totalCopyLength);
            return;
        }

        // If all the last data block of stream is copied, FIN should be set in this STREAM frame
        uint16_t consumeBytes = EAT_PacketPackerAppendStreamFrame(
            packer, stream->streamId, offset, totalCopyLength, fin && (totalCopyLength == length), true);
        bool finConsumed = (fin && consumeBytes == length);

        uint64_t streamSentBytesBefore = stream->sentBytes;
        // Updates stream-level flow control send window
        EAT_StreamOnStreamDataConsumed(stream, offset, consumeBytes, finConsumed);

        uint64_t streamSentBytesIncrement = stream->sentBytes - streamSentBytesBefore;
        if (streamSentBytesIncrement > 0) {
            // Updates connection-level flow control send window
            EAT_SenderOnBytesSent(&conn->packetSender, streamSentBytesIncrement);
        }

        // Directly flushes every packet with STREAM frame
        if (consumeBytes > 0 || finConsumed) {
            EAT_PacketPackerFlush(packer);
            needCreateNewPacket = true;
        }
    }

    if (!EAT_StreamHasPendingStreamData(stream)) {
        // Finish sending and retransmitting all data in this stream
        stream->streamSendFlags &= ~EAT_STREAM_SEND_FLAG_DATA;
    }
}

static void EAT_SenderWriteStreamFrames(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if ((packer->encryptLevel != EAT_ENCRYPTION_LEVEL_NUMS) && (packer->encryptLevel != sender->encryptLevel)) {
        EAT_PacketPackerFlush(packer);
    }

    // When 0-RTT was rejected, wait for encryptLevel to upgrade to 1-RTT before sending stream data
    // The stream data has been marked for retransmission via EAT_ConnMarkAllStreamDataForRetransmit
    if (conn->earlyDataRejected && packer->encryptLevel == EAT_ENCRYPTION_LEVEL_0_RTT) {
        EAT_LOG_DTL("0-RTT rejected, waiting for 1-RTT to retransmit stream data");
        sender->sendFlags &= ~EAT_SEND_FLAG_STREAM;
        return;
    }

    sender->sendFlags &= ~EAT_SEND_FLAG_STREAM;

    uint32_t streamToProcess = conn->activeStreamList.size;

    EAT_Stream *stream = NULL;
    EAT_Stream *next = NULL;

    HLIST_FOR_EACH_SAFE(stream, next, EAT_Stream, node, &conn->activeStreamList)
    {
        if (streamToProcess == 0) {
            break;
        }

        // Skips streams with nothing to send
        if (stream->streamSendFlags == 0) {
            --streamToProcess;
            continue;
        }

        EAT_SenderConsumeStreamControlData(sender, conn, packer, stream);
        if ((stream->streamSendFlags & EAT_STREAM_SEND_FLAG_DATA) != 0) {
            EAT_SenderConsumeStreamData(stream, sender, conn, packer);
        }

        // Adds back |EAT_SEND_FLAG_STREAM| if one stream has remaining data to send
        if (stream->streamSendFlags != 0U) {
            sender->sendFlags |= EAT_SEND_FLAG_STREAM;
        }

        --streamToProcess;

        // Moves processed stream to the end of the list for fairness
        HlistDelNode(&stream->node);
        HlistAddTail(&conn->activeStreamList, &stream->node);
    }
}

static void EAT_SenderConsumeDatagram(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if ((packer->encryptLevel != EAT_ENCRYPTION_LEVEL_NUMS) && (packer->encryptLevel != sender->encryptLevel)) {
        EAT_PacketPackerFlush(packer);
    }

    bool needCreateNewPacket = (packer->headerLength == 0);  // packet not created
    while (HLIST_FIRST(&conn->datagramList) != NULL) {
        if (needCreateNewPacket) {
            if (!EAT_SenderCreateNewPacket(sender, conn, packer)) {
                break;
            }
            needCreateNewPacket = false;
        }

        struct HlistNode *node = HLIST_FIRST(&conn->datagramList);
        DatagramItem *datagram = EAT_CONTAINER_OF(node, DatagramItem, node);
        if (EAT_PackerFreeBytes(packer) < EAT_DatagramFrameSize((uint16_t)datagram->dataLen)) {
            if (packer->packetLen > packer->headerLength) {
                EAT_PacketPackerFlush(packer);
                needCreateNewPacket = true;
            } else {  // empty packet
                EAT_LOG_WARN("datagram %hu too large, drop it. packet payload max size %hu", datagram->dataLen,
                    EAT_PackerFreeBytes(packer));
                HlistDelNode(node);
                free(datagram);
            }
            continue;
        }

        uint16_t ret = EAT_PacketPackerAppendDatagramFrame(packer, datagram->data, datagram->dataLen);
        if (ret != 0) {
            // free datagram, it is non retransmit-able
            HlistDelNode(node);
            free(datagram);
        } else {
            break;
        }
    }

    if (HLIST_FIRST(&conn->datagramList) == NULL) {
        sender->sendFlags &= ~EAT_SEND_FLAG_DATAGRAM;
    }
}

static bool EAT_SenderConsumePing(EAT_Sender *sender, EAT_PacketPacker *packer)
{
    if ((sender->sendPingAtLevel & (UINT8_C(1) << (uint32_t)packer->encryptLevel)) == 0U) {
        return true;
    }

    if (EAT_PacketPackerAppendPingFrame(packer) == 0U) {
        return false;
    }

    sender->sendPingAtLevel &= ~(UINT8_C(1) << (uint32_t)packer->encryptLevel);
    if (sender->sendPingAtLevel == 0U) {
        sender->sendFlags &= ~EAT_SEND_FLAG_PING;
    }

    return true;
}

static bool EAT_SenderPrepareForControlFrame(
    EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer, uint32_t sendFlags)
{
    EAT_EncryptionLevel encryptLevel = sender->encryptLevel;
    if (sendFlags & EAT_SEND_FLAG_ACK) {
        EAT_PacketReceivedManager *receivedManager = &conn->packetReceiver.receivedManager;
        EAT_PacketNumberSpace space = EAT_PacketReceivedManagerGetNeedAckSpace(receivedManager, EAT_CurrentTimeUs64());
        EAT_EncryptionLevel level = EAT_PktNumSpaceToEncryptionLevel(space);
        if (level < encryptLevel) {
            encryptLevel = level;  // lower encrypt level data has high priority
        }
    }

    if (sendFlags & EAT_SEND_FLAG_PING) {
        EAT_EncryptionLevel level;
        for (level = EAT_ENCRYPTION_LEVEL_INITIAL; level < EAT_ENCRYPTION_LEVEL_NUMS; ++level) {
            if ((sender->sendPingAtLevel & (UINT8_C(1) << (uint32_t)level)) != 0U) {
                encryptLevel = level;
                break;
            }
        }
        if (level < encryptLevel) {
            encryptLevel = level;  // lower encrypt level data has high priority
        }
    }

    if ((packer->encryptLevel == encryptLevel) && (EAT_PackerFreeBytes(packer) >= MIN_FRAME_SIZE)) {
        return true;
    }

    return EAT_PacketPackerFlushAndCreateNewPacket(packer, encryptLevel);
}

static bool EAT_SenderWrite1RttOnlyControlFrames(
    EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer, uint32_t sendFlags)
{
    // shorts frame has high priority
    if ((sendFlags & EAT_SEND_FLAG_HANDSHAKE_DONE) != 0U) {
        if (EAT_PacketPackerAppendHandshakeDoneFrame(packer) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_HANDSHAKE_DONE;
    }

    if ((sendFlags & EAT_SEND_FLAG_MAX_DATA) != 0U) {
        if (EAT_PacketPackerAppendMaxDataFrame(packer, conn->packetReceiver.recvWindow) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_MAX_DATA;
    }

    if ((sendFlags & EAT_SEND_FLAG_DATA_BLOCKED) != 0U) {
        if (EAT_PacketPackerAppendDataBlockedFrame(packer, sender->sendWindow) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_DATA_BLOCKED;
    }

    if ((sendFlags & EAT_SEND_FLAG_MAX_STREAMS) != 0U) {
        if (EAT_PacketPackerAppendMaxStreamsFrame(
                packer, true, conn->bidirectionalStreamIdManager.maxIncomingStreamCountAdvertised) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_MAX_STREAMS;
    }

    if ((sendFlags & EAT_SEND_FLAG_MAX_STREAMS_UNID) != 0U) {
        if (EAT_PacketPackerAppendMaxStreamsFrame(
            packer, false, conn->unidirectionalStreamIdManager.maxIncomingStreamCountAdvertised) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_MAX_STREAMS_UNID;
    }

    if ((sendFlags & EAT_SEND_FLAG_STREAMS_BLOCK) != 0U) {
        if (EAT_PacketPackerAppendStreamsBlockedFrame(
                packer, true, conn->bidirectionalStreamIdManager.selfCreatedStreamMaxCount) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_STREAMS_BLOCK;
    }

    if ((sendFlags & EAT_SEND_FLAG_STREAMS_BLOCK_UNID) != 0U) {
        if (EAT_PacketPackerAppendStreamsBlockedFrame(
            packer, false, conn->unidirectionalStreamIdManager.selfCreatedStreamMaxCount) == 0U) {
            return false;
        }
        sender->sendFlags &= ~EAT_SEND_FLAG_STREAMS_BLOCK_UNID;
    }
    return true;
}

static void EAT_SenderVerNeg(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    if (!EAT_SenderIsWriteBlocked(sender, conn) && EAT_SenderCreateVerNegPacket(sender, conn, packer)) {
        uint32_t sendFlags = sender->sendFlags;
        sendFlags &= EAT_SEND_FLAG_CC_BYPASS;

        if (sendFlags == 0U) {
            return;
        }

        // ran out of room of current packet
        EAT_PacketPackerFlush(packer);
        if (!EAT_SenderIsCongestionControlCanSend(sender, conn)) {
            sendFlags &= ~EAT_SEND_FLAG_VER_NEG;
        }
    }
}

static void EAT_SenderWriteControlFrames(EAT_Sender *sender, EAT_Connection *conn, EAT_PacketPacker *packer)
{
    while (!EAT_SenderIsWriteBlocked(sender, conn)) {
        uint32_t sendFlags = sender->sendFlags & EAT_SEND_FLAG_CONTROL_FRAMES;
        if (sender->encryptLevel < EAT_ENCRYPTION_LEVEL_1_RTT) {
            sendFlags &= EAT_SEND_FLAG_ALLOWED_HANDSHAKE;
        }

        if (!EAT_SenderIsCongestionControlCanSend(sender, conn)) {
            // cc blocked.
            sendFlags &= EAT_SEND_FLAG_CC_BYPASS;
        }

        if (sendFlags == 0U) {
            break;
        }

        if (!EAT_SenderPrepareForControlFrame(sender, conn, packer, sendFlags)) {
            break;
        }

        // ack has high priority
        if (((sendFlags & EAT_SEND_FLAG_ACK) != 0U) && !EAT_SenderConsumeAck(sender, conn, packer)) {
            // ran out of room of current packet
            EAT_PacketPackerFlush(packer);
            continue;
        }

        if ((sendFlags & EAT_SEND_FLAG_CONNECTION_CLOSE) != 0U) {
            bool ret = EAT_SenderSentConnectionClose(sender, conn, packer);
            EAT_PacketPackerFlush(packer);
            if (ret) {
                break;  // connection close sent
            }
            // ran out of room of current packet
            continue;
        }

        if (((sendFlags & EAT_SEND_FLAG_PING) != 0U) && !EAT_SenderConsumePing(sender, packer)) {
            // ran out of room of current packet
            EAT_PacketPackerFlush(packer);
            continue;
        }

        if (packer->encryptLevel != EAT_ENCRYPTION_LEVEL_1_RTT) {
            continue;
        }

        // Everything below this should be sent with 1_RTT encrypt level
        if (!EAT_SenderWrite1RttOnlyControlFrames(sender, conn, packer, sendFlags)) {
            EAT_PacketPackerFlush(packer);
        }
    }
}

static void EAT_SenderOnPacketSent(EAT_Sender *sender, EAT_Connection *conn, EAT_SerializedPacket *packet)
{
    ++sender->packetsSentPerFlush;
    packet->encryptedBuffer = NULL;  // buffer owner moved to binding
    packet->sentTime = EAT_CurrentTimeUs64();
    EAT_ConnOnPacketSent(conn, packet);
    if ((sender->pendingTimerTransmissionCount > 0) && (packet->isAckEliciting == 1)) {
        sender->pendingTimerTransmissionCount = 0;
    }
    if (packet->isRetransPacket) {
        sender->packetRetransmitted++;
    } else {
        sender->packetSend++;
    }
    EAT_PacketSentManagerOnPacketSent(&sender->sentManager, packet);  // packet owner moved to sent manager
    EAT_ConnSetPacingAlarm(conn);
}

static void EAT_SenderCheckIfApplicationLimited(EAT_Sender *sender)
{
    if (((sender->sendFlags & EAT_SEND_FLAG_APP_LIMITED_RELATED) != 0U) ||  // still has data to send
        sender->isIoBlocked) {                                              // io blocked
        return;
    }

    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    if (EAT_ConnIsCongestionControlEnabled(conn)) {
        EAT_PacketSentManagerOnApplicationLimited(&sender->sentManager);
    }
}

void EAT_SenderFlushPacket(EAT_Sender *sender)
{
    if (HLIST_EMPTY(&sender->pendingPacketList)) {
        return;
    }

    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    HlistNode *node = HLIST_FIRST(&sender->pendingPacketList);
    while (node != NULL) {
        EAT_SerializedPacket *packet = EAT_CONTAINER_OF(node, EAT_SerializedPacket, node);
        node = node->next;

        if (EAT_ConnIsClosed(conn) && !packet->hasConnectionCloseFrame) {
            EAT_LOG_WARN("conn:%lu error state:%u", EAT_GetConnSrcCid(conn), conn->state.flags);
            HlistDelNode(&packet->node);
            EAT_SerializedPacketDelete(packet, conn);
            break;
        }
        EAT_ErrorCode err = EAT_BindingSend(conn->binding, packet->encryptedBuffer, packet->ecn);
        if (err != EAT_ERROR_CODE_SUCCESS) {  // io maybe blocked
            sender->isIoBlocked = true;
            EAT_LOG_DTL("conn:%lu io blocked error:%d", EAT_GetConnSrcCid(conn), (int)err);
            break;
        }

        HlistDelNode(&packet->node);
        EAT_SenderOnPacketSent(sender, conn, packet);
    }

    EAT_SenderCheckIfApplicationLimited(sender);
    if ((sender->sendFlags == 0U) && (sender->packetsSentPerFlush > 0U)) {  // no more data to send.
        (void)EAT_BindingFlush(conn->binding);
        EAT_ConnSetKeepAliveAlarm(conn);
    }
}

void EAT_SenderFlush(EAT_Sender *sender)
{
    sender->packetsSentPerFlush = 0;
    sender->isIoBlocked = false;
    EAT_SenderFlushPacket(sender);
    if ((sender->isIoBlocked) || (sender->sendFlags == 0U)) {
        // io is blocking, suspend packet creating.
        // no more data to send.
        return;
    }

    // write data to packets in the following order:
    //   0. Version Negotiation Packet
    //   1. Connection wide control data.
    //   2. Crypto data.
    //   3. Path MTU discovery packets.
    //   4. transaction data.
    //   5. datagram data.
    //   6. Stream (control and application) data.
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    EAT_PacketPacker packer;
    EAT_PacketPackerInitialize(&packer, sender);
    if ((sender->sendFlags & EAT_SEND_FLAG_VER_NEG) != 0) {
        EAT_SenderVerNeg(sender, conn, &packer);
    }

    if ((sender->sendFlags & EAT_SEND_FLAG_CONTROL_FRAMES) != 0) {
        EAT_SenderWriteControlFrames(sender, conn, &packer);
        EAT_ConnSetAckAlarm(conn);
    }

    if ((sender->sendFlags & EAT_SEND_FLAG_CRYPTO) != 0) {
        EAT_SenderConsumeCryptoData(sender, conn, &packer);
    }

    if ((sender->encryptLevel == EAT_ENCRYPTION_LEVEL_1_RTT) &&
        (sender->sendFlags & EAT_SEND_FLAG_PMTU_DISCOVER) != 0) {
        EAT_SenderMtuDiscoveryFrames(sender, conn, &packer);
    }

    if ((sender->encryptLevel == EAT_ENCRYPTION_LEVEL_1_RTT) || (sender->encryptLevel == EAT_ENCRYPTION_LEVEL_0_RTT)) {
        if ((sender->sendFlags & EAT_SEND_FLAG_STREAM) != 0) {
            EAT_SenderWriteStreamFrames(sender, conn, &packer);
        }
        if ((sender->sendFlags & EAT_SEND_FLAG_DATAGRAM) != 0) {
            EAT_SenderConsumeDatagram(sender, conn, &packer);
        }
    }

    EAT_PacketPackerFlush(&packer);
    EAT_PacketPackerFinalize(&packer);
    EAT_SenderCheckIfApplicationLimited(sender);
    if (sender->packetsSentPerFlush > 0U) {
        EAT_ConnSetKeepAliveAlarm(conn);
        (void)EAT_BindingFlush(conn->binding);
    }
}

static void EAT_SenderUpdatePktCountWithNoRetransFrames(EAT_Connection *conn, EAT_SerializedPacket *serializedPacket)
{
    if (!conn->base.config.updateRangeWithPeerKnowsLargestAck) {
        return;
    }

    // 刷新连续发送无可重传帧的报文数
    if (serializedPacket->isAckEliciting) {
        conn->pktCountWithNoRetransFrames = 0;
    } else {
        ++conn->pktCountWithNoRetransFrames;
    }
}

void EAT_SenderOnSerializedPacket(EAT_Sender *sender, EAT_SerializedPacket *packet)
{
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    EAT_ConnOnPacketSerialized(conn, packet);
    EAT_SenderUpdatePktCountWithNoRetransFrames(conn, packet);
    EAT_ErrorCode err = EAT_BindingSend(conn->binding, packet->encryptedBuffer, packet->ecn);
    if (err != EAT_ERROR_CODE_SUCCESS) {  // io maybe blocked
        EAT_LOG_DTL("conn:%lu io blocked with error:%d", EAT_GetConnSrcCid(conn), (int)err);
        HlistAddTail(&sender->pendingPacketList, &packet->node);
        sender->isIoBlocked = true;
        return;
    }
    EAT_SenderOnPacketSent(sender, conn, packet);
}

void EAT_SenderOnSerializePacketFailed(EAT_Sender *sender, EAT_SerializedPacket *packet, EAT_ErrorCode errorCode)
{
    // packet should add to sentManager even if serialize failed
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    EAT_ConnOnPacketSentError(conn, packet, errorCode);
    EAT_ConnOnPacketSerialized(conn, packet);
    packet->sentTime = EAT_CurrentTimeUs64();
    EAT_PacketSentManagerOnPacketSent(&sender->sentManager, packet);  // packet owner moved to sent manager
}

void EAT_SenderSetSendFlag(EAT_Sender *sender, uint32_t flag)
{
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    if (EAT_ConnIsClosed(conn) && (flag != EAT_SEND_FLAG_CONNECTION_CLOSE)) {
        return;
    }

    sender->sendFlags |= flag;
}

void EAT_SenderMaybeSendPingAtLevel(EAT_Sender *sender, EAT_EncryptionLevel level)
{
    EAT_Connection *conn = EAT_CONTAINER_OF(sender, EAT_Connection, packetSender);
    if (EAT_ConnIsClosed(conn)) {
        return;
    }

    if (!sender->sentManager.conn->base.eat->enableOutOfBand) {
        if (!EAT_ConnIsEncryptionKeyAvailable(conn, level)) {
            EAT_LOG_WARN(
                "failed to send ping at level %u because the encryption key it not available", (uint32_t)level);
            return;
        }
    }

    sender->sendFlags |= EAT_SEND_FLAG_PING;
    sender->sendPingAtLevel |= UINT8_C(1) << (uint32_t)level;
}

void EAT_SenderOnConnectionTeardown(EAT_Sender *sender)
{
    // Remove all flags for things we aren't allowed to send once the connection has been closed.
    sender->sendFlags &= EAT_SEND_FLAG_CONNECTION_CLOSE | EAT_SEND_FLAG_ACK;
    sender->sendPingAtLevel = 0U;
}

void EAT_SenderOnBytesSent(EAT_Sender *sender, uint64_t bytes)
{
    sender->sentBytes += bytes;
    if (sender->sentBytes == sender->sendWindow) {
        EAT_SenderSendDataBlocked(sender);
    } else if (sender->sentBytes > sender->sendWindow) {
        EAT_LOG_WARN("Trying to send an extra %lu bytes, while sendWindow %lu", sender->sentBytes - sender->sendWindow,
            sender->sendWindow);
    }
}
