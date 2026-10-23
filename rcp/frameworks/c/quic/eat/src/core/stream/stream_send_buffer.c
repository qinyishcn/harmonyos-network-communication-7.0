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

#include "stream_send_buffer.h"

#include "log.h"
#include "utils.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_STREAM_BUFFER

#define MIN_BUFFERED_DATA_THRESHOLD (4 * 1024 * 1024)

#define EAT_MAX_STREAM_LENGTH ((UINT64_C(1) << 62) - 1)

static void EAT_StreamSendBufferReleaseStreamDataNode(EAT_StreamDataNode *node, EAT_StreamSendBuffer *sendBuffer)
{
    free(node->buffer);
    node->buffer = NULL;
    EAT_CacheFree(sendBuffer->streamDataCache, node);
}

bool EAT_StreamSendBufferInitialize(
    EAT_StreamSendBuffer *sendBuffer, uint64_t dataBufferedThreshold, EAT_Cache *streamDataCache)
{
    sendBuffer->streamId = UINT64_MAX;
    sendBuffer->streamDataCache = streamDataCache;
    if (!EAT_StreamDataQueueInit(&sendBuffer->streamDataQueue)) {
        return false;
    }

    if (!EAT_RangeInit(&sendBuffer->offsetsAcked, UINT32_MAX)) {
        EAT_StreamDataQueueUnInit(&sendBuffer->streamDataQueue);
        return false;
    }
    if (!EAT_RangeInit(&sendBuffer->offsetsPendingRetransmit, UINT32_MAX)) {
        EAT_RangeUninit(&sendBuffer->offsetsAcked);
        EAT_StreamDataQueueUnInit(&sendBuffer->streamDataQueue);
        return false;
    }

    sendBuffer->nextSendOffset = 0;
    sendBuffer->streamBytesConsumed = 0;
    sendBuffer->unAckedOffset = 0;

    atomic_init(&sendBuffer->dataBuffered, 0);
    sendBuffer->dataBufferedThreshold = EAT_MAX(dataBufferedThreshold, MIN_BUFFERED_DATA_THRESHOLD);

    return true;
}

void EAT_StreamSendBufferFinalize(EAT_StreamSendBuffer *sendBuffer)
{
    while (true) {
        EAT_StreamDataNode *streamDataNode = EAT_StreamDataQueueFront(&sendBuffer->streamDataQueue);
        if (streamDataNode == NULL) {
            break;
        }
        EAT_StreamDataQueuePopFront(&sendBuffer->streamDataQueue);
        free(streamDataNode->buffer);
        streamDataNode->buffer = NULL;
        EAT_CacheFree(sendBuffer->streamDataCache, streamDataNode);
    }
    EAT_StreamDataQueueUnInit(&sendBuffer->streamDataQueue);
    EAT_RangeUninit(&sendBuffer->offsetsAcked);
    EAT_RangeUninit(&sendBuffer->offsetsPendingRetransmit);
}

bool EAT_StreamSendBufferSaveStreamData(EAT_StreamSendBuffer *sendBuffer, uint8_t *buffer, uint64_t length)
{
    if ((EAT_MAX_STREAM_LENGTH - length) < sendBuffer->nextSendOffset) {
        EAT_LOG_ERR("stream %lu Write too many data, offset %lu, length %lu", sendBuffer->streamId,
            sendBuffer->nextSendOffset, length);
        return false;
    }

    EAT_StreamDataNode *streamDataNode = (EAT_StreamDataNode *)EAT_CacheAlloc(sendBuffer->streamDataCache);
    if (streamDataNode == NULL) {
        EAT_LOG_WARN("stream %lu Failed to allocate stream data node", sendBuffer->streamId);
        return false;
    }

    streamDataNode->startOffset = sendBuffer->nextSendOffset;
    streamDataNode->length = length;
    streamDataNode->buffer = buffer;
    if (!EAT_StreamDataQueuePushBack(&sendBuffer->streamDataQueue, streamDataNode)) {
        EAT_CacheFree(sendBuffer->streamDataCache, streamDataNode);
        EAT_LOG_WARN("stream %lu Failed push stream data to queue", sendBuffer->streamId);
        return false;
    }
    sendBuffer->nextSendOffset += length;

    EAT_LOG_DTL("stream %lu saves data, startOffset: %lu, length: %lu, nextSendOffset: %lu", sendBuffer->streamId,
        streamDataNode->startOffset, streamDataNode->length, sendBuffer->nextSendOffset);

    return true;
}

void EAT_StreamSendBufferGetNextSendDataInfo(
    EAT_StreamSendBuffer *sendBuffer, uint64_t *startOffset, uint64_t *endOffset)
{
    // Finds the possible range of this send or retransmission
    EAT_SubRange *first = EAT_RangeBegin(&sendBuffer->offsetsPendingRetransmit);
    if (first) {
        // Retransmits data first if possible
        *startOffset = first->start;
        *endOffset = first->end;
        EAT_LOG_DTL("stream %lu gets next send (retransmission data), startOffset: %lu, endOffset: %lu",
            sendBuffer->streamId, *startOffset, *endOffset);
    } else {
        *startOffset = sendBuffer->streamBytesConsumed;
        *endOffset = sendBuffer->nextSendOffset;
        EAT_LOG_DTL("stream %lu gets next send (buffering data), startOffset: %lu, endOffset: %lu",
            sendBuffer->streamId, *startOffset, *endOffset);
    }
}

bool EAT_StreamSendBufferCopyStreamData(
    EAT_StreamSendBuffer *sendBuffer, uint8_t *buffer, uint64_t offset, uint64_t totalCopyLength)
{
    // No need to copy data for empty FIN
    if (totalCopyLength == 0) {
        return true;
    }

    if (offset + totalCopyLength > sendBuffer->nextSendOffset) {
        return false;
    }

    uint64_t dataOffset = offset;
    uint64_t toCopy = totalCopyLength;
    uint64_t bytesCopied = 0;
    while (toCopy > 0) {
        EAT_StreamDataNode *streamDataNode = EAT_StreamDataQueueDataAt(&sendBuffer->streamDataQueue, dataOffset);
        if (streamDataNode == NULL) {
            EAT_LOG_ERR("stream %lu fail to get send data at offset %lu, this shouldn't happen",
                sendBuffer->streamId, dataOffset);
            break;
        }
        uint64_t copyIndex = dataOffset - streamDataNode->startOffset;
        uint64_t copyLength = streamDataNode->length - copyIndex;
        copyLength = EAT_MIN(copyLength, toCopy);
        if (memcpy_s(&buffer[bytesCopied], toCopy, &streamDataNode->buffer[copyIndex], copyLength) != EOK) {
            EAT_LOG_WARN(
                "stream %lu copy %lu at offset %lu to buffer failed", sendBuffer->streamId, copyLength, dataOffset);
            return false;
        }
        dataOffset += copyLength;
        bytesCopied += copyLength;
        toCopy -= copyLength;
    }

    return true;
}

void EAT_StreamSendBufferOnStreamDataConsumed(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length)
{
    // note: retransmission and buffered bytes will not be sent in the same frame
    uint64_t consumedEndOffset = offset + length;
    // consume buffered bytes
    if (offset == sendBuffer->streamBytesConsumed) {
        sendBuffer->streamBytesConsumed = consumedEndOffset;
        (void)atomic_fetch_sub(&sendBuffer->dataBuffered, length);
        EAT_LOG_DTL("stream %lu streamBytesConsumed:%lu", sendBuffer->streamId, sendBuffer->streamBytesConsumed);
        return;
    }

    // consume pending retransmission
    if ((consumedEndOffset <= sendBuffer->streamBytesConsumed) &&
        !EAT_RangeDel(&sendBuffer->offsetsPendingRetransmit, offset, consumedEndOffset)) {
        EAT_LOG_WARN("stream %lu del range [%lu, %lu) from offsetsPendingRetransmit failed", sendBuffer->streamId,
            offset, consumedEndOffset);
    }
}

void EAT_StreamSendBufferOnStreamFrameAcked(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length)
{
    uint64_t startOffset = offset;
    uint64_t endOffset = offset + length;

    if (!EAT_RangeDel(&sendBuffer->offsetsPendingRetransmit, startOffset, endOffset)) {
        EAT_LOG_WARN("stream %lu del range [%lu, %lu) from offsetsPendingRetransmit failed", sendBuffer->streamId,
            startOffset, endOffset);
    }

    if (endOffset <= sendBuffer->unAckedOffset) {
        return;
    }

    if (!EAT_RangeAdd(&sendBuffer->offsetsAcked, startOffset, endOffset)) {
        EAT_LOG_WARN(
            "stream %lu add range [%lu, %lu) to offsetsAcked failed", sendBuffer->streamId, startOffset, endOffset);
        return;
    }

    uint64_t unAckedOffset = sendBuffer->unAckedOffset;
    EAT_SubRange *first = EAT_RangeBegin(&sendBuffer->offsetsAcked);
    if (first && (first->start == 0) && (first->end > 0)) {
        sendBuffer->unAckedOffset = first->end;
    }

    if (unAckedOffset != sendBuffer->unAckedOffset) {
        EAT_LOG_DTL("stream %lu unAckedOffset: %lu", sendBuffer->streamId, sendBuffer->unAckedOffset);
        EAT_StreamDataQueueReleaseTo(&sendBuffer->streamDataQueue, sendBuffer->unAckedOffset, sendBuffer,
            EAT_StreamSendBufferReleaseStreamDataNode);
    }
}

bool EAT_StreamSendBufferOnStreamFrameLost(EAT_StreamSendBuffer *sendBuffer, uint64_t offset, uint64_t length)
{
    uint64_t retransmitEndOffset = offset + length;
    // Nothing to do if lost frame is already fully ACKed
    // e.g. Lost frame:   ..[--lost--)..............
    //      ACKed range:  ..[--ACKed--------).......
    if (retransmitEndOffset <= sendBuffer->unAckedOffset) {
        return false;
    }

    EAT_Range lost;
    if (!EAT_RangeInit(&lost, UINT32_MAX)) {
        EAT_LOG_ERR("stream %lu lost offset range [%lu, %lu) init failed\n",
            sendBuffer->streamId, offset, retransmitEndOffset);
        return false;
    }
    // here needn't check the return value of EAT_RangeAdd, because EAT_INITIAL_RANGE_COUNT > 0
    (void)EAT_RangeAdd(&lost, offset, retransmitEndOffset);

    if (!EAT_RangeDelOther(&lost, &sendBuffer->offsetsAcked)) {
        EAT_LOG_ERR("stream %lu lost offset range  [%lu, %lu) remove acked failed\n", sendBuffer->streamId, offset,
            retransmitEndOffset);
        EAT_RangeUninit(&lost);
        return false;
    }

    EAT_SubRange *begin = EAT_RangeBegin(&lost);
    EAT_SubRange *end = EAT_RangeEnd(&lost);
    bool ret = false;
    while (begin != end) {
        if (!EAT_RangeAdd(&sendBuffer->offsetsPendingRetransmit, begin->start, begin->end)) {
            EAT_LOG_WARN("stream %lu add range [%lu, %lu) to offsetsPendingRetransmit failed", sendBuffer->streamId,
                begin->start, begin->end);
        } else {
            ret = true;
        }
        ++begin;
    }
    EAT_RangeUninit(&lost);
    return ret;
}

bool EAT_StreamSendBufferHasPendingData(EAT_StreamSendBuffer *sendBuffer)
{
    return EAT_StreamSendBufferHasPendingNewData(sendBuffer) ||
           EAT_StreamSendBufferHasPendingRetransmission(sendBuffer);
}

bool EAT_StreamSendBufferHasPendingNewData(const EAT_StreamSendBuffer *sendBuffer)
{
    return sendBuffer->streamBytesConsumed < sendBuffer->nextSendOffset;
}

bool EAT_StreamSendBufferHasPendingRetransmission(EAT_StreamSendBuffer *sendBuffer)
{
    return EAT_RangeSize(&sendBuffer->offsetsPendingRetransmit) != 0;
}
