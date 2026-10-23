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

#include "stream.h"

#include "log.h"
#include "sender.h"
#include "connection.h"
#include "api.h"
#include "clock.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_STREAM

static void EAT_StreamDoRead(EAT_Stream *stream);

EAT_Stream *EAT_StreamCreate(EAT_Connection *conn, uint32_t streamHandleId, const EAT_StreamConfig *streamConfig)
{
    EAT_Stream *stream = calloc(1, sizeof(EAT_Stream));
    if (stream == NULL) {
        return NULL;
    }

    if (!EAT_StreamSendBufferInitialize(
            &stream->sendBuffer, streamConfig->bufferedDataThreshold, &conn->streamSendDataNodes)) {
        free(stream);
        return NULL;
    }

    if (!EAT_StreamReceiveBufferInit(&stream->receiveBuffer, EAT_STREAM_DEFAULT_RECV_WINDOW,
        &conn->streamRecvDataBlocks)) {
        EAT_StreamSendBufferFinalize(&stream->sendBuffer);
        free(stream);
        return NULL;
    }

    HLIST_INIT_NODE(&stream->node);

    stream->streamHandleId = streamHandleId;
    stream->streamId = 0;
    stream->createdTime = EAT_CurrentTimeUs64();
    stream->conn = conn;

    stream->canRead = true;
    stream->readClosed = false;
    stream->writeClosed = false;
    stream->finReceived = false;
    stream->finRecvTime = 0;
    stream->contributesToConnectionFlowControl = true;

    stream->streamSendFlags = 0;

    stream->finBuffered = false;
    stream->finInFlight = false;
    stream->finAcked = false;

    stream->finSent = false;
    stream->resetAcked = false;

    stream->resetSent = false;
    stream->resetError = EAT_STREAM_NO_ERROR;
    stream->stopSendingSent = false;
    stream->stopSendingError = EAT_STREAM_NO_ERROR;

    atomic_init(&stream->rstReceived, false);
    stream->peerResetError = 0;
    atomic_init(&stream->stopSendingReceived, false);
    stream->peerStopSendingError = 0;

    stream->sendWindowOffset = 0;
    stream->sentBytes = 0;
    stream->userObject = NULL;

    return stream;
}

void EAT_StreamAssignStreamId(EAT_Stream *stream, uint64_t streamId)
{
    stream->streamId = streamId;
    uint64_t sendWindowOffset = 0;
    uint64_t recvWindowOffset = 0;
    if (EAT_StreamIdManagerIsBidirectional(streamId)) {
        if (EAT_StreamIdManagerIsIncomingStream(streamId, stream->conn->base.role == EAT_SERVER)) {
            // send window is set by peer , receive window is set by local.
            sendWindowOffset = stream->conn->base.transportParametersRemote.initialMaxStreamDataBidiLocal;
            recvWindowOffset = stream->conn->base.config.transportParametersLocal.initialMaxStreamDataBidiLocal;
        } else {
            sendWindowOffset = stream->conn->base.transportParametersRemote.initialMaxStreamDataBidiRemote;
            recvWindowOffset = stream->conn->base.config.transportParametersLocal.initialMaxStreamDataBidiRemote;
        }
    } else {
        stream->sendWindowOffset = stream->conn->base.transportParametersRemote.initialMaxStreamDataUni;
        sendWindowOffset = stream->conn->base.transportParametersRemote.initialMaxStreamDataUni;
        recvWindowOffset = stream->conn->base.config.transportParametersLocal.initialMaxStreamDataUni;
    }
    stream->sendWindowOffset = sendWindowOffset;
    stream->receiveBuffer.windowOffset = recvWindowOffset;
    stream->sendBuffer.streamId = streamId;
    stream->receiveBuffer.streamId = streamId;
}

void EAT_StreamDestroy(EAT_Stream *stream)
{
    EAT_StreamSendBufferFinalize(&stream->sendBuffer);
    EAT_StreamReceiveBufferFinalize(&stream->receiveBuffer);
    free(stream);
}

static void EAT_StreamSendReset(EAT_Stream *stream, uint64_t resetError)
{
    if (!stream->resetSent) {
        EAT_LOG_DTL("stream %lu send reset, resetError %lu", stream->streamId, resetError);
        stream->resetSent = true;
        stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_RESET;
        EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
        stream->resetError = resetError;
    }
}

static void EAT_StreamSendStopSending(EAT_Stream *stream, uint64_t stopSendingError)
{
    if (!stream->stopSendingSent) {
        EAT_LOG_DTL("stream %lu send stop sending, stopSendingError %lu", stream->streamId, stopSendingError);
        stream->stopSendingSent = true;
        stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_STOP_SENDING;
        EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
        stream->stopSendingError = stopSendingError;
    }
}

void EAT_StreamReset(EAT_Stream *stream, uint64_t appError)
{
    EAT_StreamSendReset(stream, appError);
    EAT_StreamSendStopSending(stream, appError);
}

void EAT_StreamShutdown(EAT_Stream *stream, EAT_QuicStreamShutdown shutdown, uint64_t appError)
{
    if (shutdown & EAT_STREAM_SHUTDOWN_READ) {
        // Close read side: send STOP_SENDING frame to tell peer to stop sending
        EAT_StreamSendStopSending(stream, appError);
    }
    if (shutdown & EAT_STREAM_SHUTDOWN_WRITE) {
        // Close write side: send RESET_STREAM frame to tell peer we won't send more data
        EAT_StreamSendReset(stream, appError);
    }
}

void EAT_StreamCloseWriteSide(EAT_Stream *stream)
{
    if (stream->writeClosed) {
        return;
    }
    stream->writeClosed = true;
    EAT_LOG_DTL("stream %lu closes write side", stream->streamId);

    if (stream->readClosed) {
        EAT_ConnOnStreamClosed(stream->conn, stream);
    }
}

void EAT_StreamCloseReadSide(EAT_Stream *stream)
{
    if (stream->readClosed) {
        return;
    }
    stream->readClosed = true;
    EAT_LOG_DTL("stream %lu closes read side", stream->streamId);

    if (stream->writeClosed) {
        EAT_ConnOnStreamClosed(stream->conn, stream);
    }
}

bool EAT_StreamSaveStreamData(EAT_Stream *stream, uint8_t *buffer, uint64_t length, bool fin)
{
    EAT_LOG_DTL("stream %lu send data, Offset: %lu, length: %lu, fin: %d", stream->streamId,
        stream->sendBuffer.nextSendOffset, length, fin);
    if (stream->finBuffered || stream->resetSent || stream->writeClosed) {
        EAT_LOG_WARN("stream %lu Failed to save more stream data, FIN buffered %d or RST sent %d or writeClosed %d",
            stream->streamId, (int)stream->finBuffered, (int)stream->resetSent, stream->writeClosed);
        return false;
    }

    if ((length > 0) && !EAT_StreamSendBufferSaveStreamData(&stream->sendBuffer, buffer, length)) {
        return false;
    }

    stream->finBuffered = fin;
    stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_DATA;
    EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
    return true;
}

bool EAT_StreamCanWriteData(EAT_Stream *stream, uint64_t connectionSendWindow)
{
    // Stops sending or retransmitting data on reset stream
    if (stream->resetSent) {
        return false;
    }

    // Checks whether there is stream data to retransmit, which should not be blocked by flow control
    if (EAT_StreamSendBufferHasPendingRetransmission(&stream->sendBuffer)) {
        return true;
    }

    if (!EAT_StreamSendBufferHasPendingNewData(&stream->sendBuffer)) {
        // If there is no new stream data to send, checks where there is empty FIN to send, which should not be blocked
        // by flow control
        return EAT_StreamHasPendingFin(stream);
    }

    // If there is new data to send, checks whether connection-level and stream-level flow control allow
    return (EAT_StreamGetRemainingSendWindow(stream) != 0) && (connectionSendWindow != 0);
}

void EAT_StreamGetNextSendDataInfo(
    EAT_Stream *stream, uint64_t connectionSendWindow, uint64_t *offset, uint64_t *length, bool *fin)
{
    uint64_t startOffset = 0;
    uint64_t endOffset = 0;
    EAT_StreamSendBufferGetNextSendDataInfo(&stream->sendBuffer, &startOffset, &endOffset);

    // Adjusts end offset based on stream-level flow control window
    if (endOffset > stream->sendWindowOffset) {
        endOffset = stream->sendWindowOffset;
    }

    // Adjusts end offset based on connection-level flow control window
    uint64_t connectionAllowedOffset = stream->sentBytes + connectionSendWindow;
    if (endOffset > connectionAllowedOffset) {
        endOffset = connectionAllowedOffset;
    }

    *offset = startOffset;
    *length = endOffset - startOffset;
    // Sets |fin| to true if endOffset is the last data and FIN is pending to send
    *fin = (endOffset == stream->sendBuffer.nextSendOffset) && EAT_StreamHasPendingFin(stream);

    EAT_LOG_DTL("stream %lu next send, offset: %lu, length: %lu, fin: %d", stream->streamId, *offset, *length, *fin);
}

bool EAT_StreamCopyStreamData(EAT_Stream *stream, uint8_t *buffer, uint64_t offset, uint64_t totalCopyLength)
{
    return EAT_StreamSendBufferCopyStreamData(&stream->sendBuffer, buffer, offset, totalCopyLength);
}

void EAT_StreamOnStreamDataConsumed(EAT_Stream *stream, uint64_t offset, uint64_t length, bool finConsumed)
{
    EAT_LOG_DTL(
        "stream %lu data consumed, offset: %lu, length: %lu, fin: %d", stream->streamId, offset, length, finConsumed);
    if (finConsumed) {
        stream->finInFlight = true;
        stream->finSent = true;
    }

    if (length > 0) {
        EAT_StreamSendBufferOnStreamDataConsumed(&stream->sendBuffer, offset, length);
        stream->sentBytes = stream->sendBuffer.streamBytesConsumed;
        if (stream->sentBytes == stream->sendWindowOffset) {
            EAT_LOG_DTL("stream %lu data blocked, sendWindowOffset:%lu", stream->streamId, stream->sendWindowOffset);
            stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_DATA_BLOCKED;
            EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
        }
    }
}

void EAT_StreamOnStreamFrameAcked(EAT_Stream *stream, const EAT_StreamFrame *frame)
{
    EAT_LOG_DTL("stream %lu data acked, offset: %lu, length: %lu, fin: %d", stream->streamId, frame->offset,
        frame->length, frame->fin);
    if (frame->fin) {
        stream->finAcked = true;
        stream->finInFlight = false;
    }

    if (frame->length > 0) {
        EAT_StreamSendBufferOnStreamFrameAcked(&stream->sendBuffer, frame->offset, frame->length);
    }

    // Closes the write side if all data and FIN are ACKed
    if (stream->sendBuffer.unAckedOffset == stream->sendBuffer.nextSendOffset && stream->finAcked) {
        EAT_StreamCloseWriteSide(stream);
    }
}

bool EAT_StreamOnStreamFrameLost(EAT_Stream *stream, const EAT_StreamFrame *frame)
{
    EAT_LOG_DTL("Stream %lu data lost, offset: %lu, length: %lu, fin: %d", stream->streamId, frame->offset,
        frame->length, frame->fin);
    bool ret = false;
    if (frame->fin) {
        // Need to resend FIN
        stream->finInFlight = false;
    }

    if (frame->length > 0) {
        ret = EAT_StreamSendBufferOnStreamFrameLost(&stream->sendBuffer, frame->offset, frame->length);
    }

    if (EAT_StreamHasPendingStreamData(stream)) {
        stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_DATA;
        EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
    }
    return ret;
}

bool EAT_StreamHasPendingStreamData(EAT_Stream *stream)
{
    return EAT_StreamSendBufferHasPendingData(&stream->sendBuffer) || EAT_StreamHasPendingFin(stream);
}

bool EAT_StreamHasPendingFin(EAT_Stream *stream)
{
    return stream->finBuffered && !stream->finInFlight && !stream->finAcked;
}

uint64_t EAT_StreamGetRemainingSendWindow(EAT_Stream *stream)
{
    return stream->sendWindowOffset - stream->sentBytes;
}

void EAT_StreamOnStreamFrame(EAT_Stream *stream, const EAT_StreamFrame *frame)
{
    if (stream->readClosed) {
        return;
    }

    EAT_LOG_DTL("stream %lu recv stream frame, offset:%lu length:%lu fin:%d", stream->streamId, frame->offset,
        frame->length, (int)frame->fin);
    EAT_StreamErrorCode err = EAT_StreamReceiveBufferOnStreamFrame(
        &stream->receiveBuffer, frame->offset, frame->length, frame->streamData, frame->fin);
    if (err != EAT_STREAM_NO_ERROR) {
        EAT_StreamOnUnrecoverableError(stream, err);
        return;
    }

    if (stream->canRead && EAT_StreamReceiveBufferIsDataAvailable(&stream->receiveBuffer)) {
        EAT_StreamDoRead(stream);
    }
}

void EAT_StreamOnResetStreamFrame(EAT_Stream *stream, const EAT_ResetStreamFrame *frame)
{
    EAT_LOG_DTL("stream %lu recv reset stream frame, error code:%lu finalize offset:%lu", stream->streamId,
        frame->errorCode, frame->finalSize);
    if (frame->finalSize > EAT_MAX_STREAM_LENGTH) {
        EAT_LOG_ERR("stream %lu Reset frame stream finalSize %lu overflow.", stream->streamId, frame->finalSize);
        return;
    }

    if ((stream->receiveBuffer.closeOffset != EAT_STREAM_MAX_CLOSE_OFFSET) &&
        (frame->finalSize != stream->receiveBuffer.closeOffset)) {
        EAT_LOG_ERR("stream %lu Reset frame stream finalSize %lu different from close offset %lu.", stream->streamId,
            frame->finalSize, stream->receiveBuffer.closeOffset);
        return;
    }

    if (frame->finalSize > stream->receiveBuffer.windowOffset) {
        EAT_LOG_WARN("stream %lu, Reset frame stream finalSize %lu, beyond recv window %lu", stream->streamId,
            frame->finalSize, stream->receiveBuffer.windowOffset);
        return;
    }

    // Save peer's error code for GetStreamInfo
    stream->peerResetError = frame->errorCode;
    atomic_store(&stream->rstReceived, true);

    // Notify upper layer
    EAT_ConnOnStreamResetReceived(stream->conn, stream);

    // Closes stream's read side when RESET_FRAME is received
    EAT_StreamCloseReadSide(stream);
}

void EAT_StreamOnStopSendingFrame(EAT_Stream *stream, const EAT_StopSendingFrame *frame)
{
    if (stream->writeClosed) {
        return;
    }

    // Save peer's error code for GetStreamInfo
    stream->peerStopSendingError = frame->errorCode;
    atomic_store(&stream->stopSendingReceived, true);

    // Notify upper layer
    EAT_ConnOnStreamStopSendingReceived(stream->conn, stream);

    EAT_StreamSendReset(stream, (EAT_StreamErrorCode)frame->errorCode);
}

void EAT_StreamOnMaxStreamDataFrame(EAT_Stream *stream, uint64_t maxData)
{
    if (maxData > stream->sendWindowOffset) {
        EAT_LOG_DTL("stream %lu, update send window to %lu", stream->streamId, maxData);
        stream->sendWindowOffset = maxData;
    }
}

static void EAT_StreamSendMaxData(EAT_Stream *stream)
{
    stream->streamSendFlags |= EAT_STREAM_SEND_FLAG_MAX_DATA;
    EAT_SenderSetSendFlag(&stream->conn->packetSender, EAT_SEND_FLAG_STREAM);
}

void EAT_StreamOnDataBlockedFrame(EAT_Stream *stream, uint64_t maxData)
{
    if (maxData < stream->receiveBuffer.windowOffset) {
        EAT_StreamSendMaxData(stream);
    }
}

void EAT_StreamOnUnrecoverableError(EAT_Stream *stream, EAT_StreamErrorCode error)
{
    EAT_StreamReset(stream, error);
}

void EAT_StreamOnFinRead(EAT_Stream *stream)
{
    stream->finReceived = true;
    stream->finRecvTime = EAT_CurrentTimeUs64();
    // Closes stream's read side when FIN is received
    EAT_StreamCloseReadSide(stream);
}

static void EAT_StreamMarkBytesRead(EAT_Stream *stream, uint64_t bytesRead)
{
    if (stream->contributesToConnectionFlowControl) {
        EAT_Connection *conn = stream->conn;
        EAT_ReceiverOnBytesDelivered(&conn->packetReceiver, bytesRead);
    }

    EAT_LOG_DTL(
        "stream %lu mark read offset %lu, length %lu", stream->streamId, stream->receiveBuffer.readOffset, bytesRead);
    EAT_StreamReceiveBufferMarkRead(&stream->receiveBuffer, bytesRead);
    uint64_t windowOffset =
        EAT_StreamReceiveBufferMaybeUpdateWindow(&stream->receiveBuffer, stream->receiveBuffer.windowOffset);
    if (windowOffset > 0) {
        EAT_LOG_DTL("stream %lu update receive window to %lu,", stream->streamId, windowOffset);
        EAT_StreamSendMaxData(stream);
    }
}

static void EAT_StreamAdjustStreamDataByBlockSize(EAT_Stream *stream, EAT_StreamData *streamData)
{
    uint32_t bytesNeed = stream->userBlockBytes;
    uint32_t iovLen = 0;
    for (uint32_t i = 0; i < streamData->iovLen; ++i) {
        if (bytesNeed == 0) {
            break;
        }

        if (streamData->iov[i].length <= bytesNeed) {
            bytesNeed -= streamData->iov[i].length;
        } else {
            streamData->iov[i].length = bytesNeed;
            streamData->fin = false;
            bytesNeed = 0;
        }
        ++iovLen;
    }
    streamData->iovLen = iovLen;
}

static bool EAT_StreamMaybeSubmitDataByBlock(EAT_Stream *stream, EAT_StreamData *streamData, uint64_t bytesRead)
{
    EAT *eat = stream->conn->base.eat;
    if (eat->eventHandler.onGetStreamDataBlockSize == NULL && eat->eventHandler.onGetQuicStreamDataBlockSize == NULL) {
        return true;
    }

    // onGetStreamDataBlockSize not null (user wants EAT to commit data according to user data block size),
    // and current data is the first part of user data block (userBlockBytes is 0).
    // call onGetStreamDataBlockSize to let the user calculate the size in bytes of the current receiving block.
    if ((stream->userBlockBytes == 0) && (bytesRead != 0)) {
        uint32_t userBlockBytes = 0;
        if (eat->eventHandler.onGetStreamDataBlockSize != NULL) {
            userBlockBytes = eat->eventHandler.onGetStreamDataBlockSize(
                eat, eat->eventHandler.user, stream->streamHandleId, streamData);
        } else {
            userBlockBytes = eat->eventHandler.onGetQuicStreamDataBlockSize(
                eat, stream->userObject, stream->streamId, streamData);
        }
        // current readable is not enough to calculate block size.
        if (userBlockBytes == 0) {
            return false;
        }
        if (userBlockBytes > (stream->receiveBuffer.closeOffset - stream->receiveBuffer.readOffset)) {
            EAT_LOG_WARN("stream:%lu, userBlockBytes overflow, readOffset %lu, closeOffset %lu, userBlockBytes %u",
                stream->streamId, stream->receiveBuffer.readOffset, stream->receiveBuffer.closeOffset, userBlockBytes);
            return false;
        }
        stream->userBlockBytes = userBlockBytes;
    }

    // bytes read less than block size, wait more data
    if (bytesRead < stream->userBlockBytes) {
        if (streamData->fin) {
            EAT_LOG_WARN("stream:%lu, userBlockBytes:%u large than bytesRead:%lu will fin read.", stream->streamId,
                stream->userBlockBytes, bytesRead);
            return true;
        }

        // iov array (size 16) can't hold all data of current block, just submit the read part.
        uint64_t readable = stream->receiveBuffer.writeOffset - stream->receiveBuffer.readOffset;
        if (readable >= stream->userBlockBytes) {
            EAT_LOG_DTL("stream:%lu, userBlockBytes over threshold, readable:%lu, userBlockBytes:%u, bytesRead:%lu",
                stream->streamId, readable, stream->userBlockBytes, bytesRead);
            return true;
        }
        return false;
    }

    if (bytesRead > stream->userBlockBytes) {
        EAT_StreamAdjustStreamDataByBlockSize(stream, streamData);
    }

    return true;
}

static void EAT_StreamDoRead(EAT_Stream *stream)
{
    const uint32_t iovCnt = 16;
    EAT_IoVec iov[iovCnt];

    EAT *eat = stream->conn->base.eat;
    if ((!eat->eventHandler.onReceiveStreamData && !eat->eventHandler.onReceiveQuicStreamData) || stream->resetSent) {
        return;
    }

    while (true) {
        EAT_StreamData streamData;
        streamData.iov = iov;
        streamData.iovLen = iovCnt;
        streamData.fin = false;
        uint64_t bytesRead = EAT_StreamReceiveBufferGetReadableRegions(
            &stream->receiveBuffer, iov, &streamData.iovLen, &streamData.fin, stream->userBlockBytes);
        if ((bytesRead == 0) && !streamData.fin) {
            break;
        }
        if (!EAT_StreamMaybeSubmitDataByBlock(stream, &streamData, bytesRead)) {
            break;
        }
        uint64_t readSize = 0;
        if (eat->eventHandler.onReceiveStreamData != NULL) {
            readSize =
                eat->eventHandler.onReceiveStreamData(eat, eat->eventHandler.user, stream->streamHandleId, &streamData);
        } else {
            readSize =
                eat->eventHandler.onReceiveQuicStreamData(eat, stream->userObject, stream->streamId, &streamData);
        }
        if ((bytesRead != 0) && (readSize == 0)) {
            // stop commit received data to user util user notify stream can read by |EAT_StreamCanRead|
            stream->canRead = false;
            break;
        }
        if (readSize > bytesRead) {
            readSize = bytesRead;
        }
        EAT_StreamMarkBytesRead(stream, readSize);
        if (stream->userBlockBytes >= readSize) {
            stream->userBlockBytes -= readSize;
        } else {
            stream->userBlockBytes = 0;
        }
    }

    if (EAT_StreamReceiveBufferIsClosed(&stream->receiveBuffer)) {
        EAT_StreamOnFinRead(stream);
    }
}

void EAT_StreamOnCanCommitData(EAT_Stream *stream)
{
    stream->canRead = true;
    EAT_StreamDoRead(stream);
}

bool EAT_StreamCanSendData(bool isClient, EAT_StreamType type)
{
    if (type == STREAM_CLIENT_BID || type == STREAM_SERVER_BID) {
        return true;
    }
    if (isClient) {
        return type == STREAM_CLIENT_UNI;
    }
    return type == STREAM_SERVER_UNI;
}

bool EAT_StreamCanRecvData(bool isClient, EAT_StreamType type)
{
    if (type == STREAM_CLIENT_BID || type == STREAM_SERVER_BID) {
        return true;
    }
    if (isClient) {
        return type == STREAM_SERVER_UNI;
    }
    return type == STREAM_CLIENT_UNI;
}

void EAT_SetQuicStreamDirectionOpt(EAT_Stream *stream, bool isClient)
{
    if (stream == NULL) {
        return;
    }

    EAT_StreamType streamType = EAT_GetStreamType(stream->streamId);
    if (EAT_StreamCanRecvData(isClient, streamType)) {
        stream->readClosed = false;
        stream->canRead = true;
    } else {
        stream->readClosed = true;
        stream->canRead = false;
    }

    if (EAT_StreamCanSendData(isClient, streamType)) {
        stream->writeClosed = false;
    } else {
        stream->writeClosed = true;
    }
}