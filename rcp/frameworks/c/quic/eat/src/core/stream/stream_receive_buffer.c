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

#include "stream_receive_buffer.h"
#include "log.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_STREAM_BUFFER

#define EAT_STREAM_BUFFER_BLK_GROWTH 4
#define EAT_STREAM_BUFFER_BLK_GROWTH_SHIFT 2
#define EAT_STREAM_RECV_BUFFER_DRAIN_RATIO 2

bool EAT_StreamReceiveBufferInit(EAT_StreamReceiveBuffer *recvBuffer, uint64_t initWindow, EAT_Cache *blockCache)
{
    if (!EAT_RangeInit(&recvBuffer->bytesReceived, UINT32_MAX)) {
        return false;
    }

    recvBuffer->streamId = UINT64_MAX;
    recvBuffer->windowOffset = initWindow;
    recvBuffer->maxCapacityBytes = (initWindow == UINT64_MAX) ? EAT_STREAM_DEFAULT_RECV_WINDOW : initWindow;
    recvBuffer->closeOffset = EAT_STREAM_MAX_CLOSE_OFFSET;
    recvBuffer->highestOffset = 0;
    recvBuffer->writeOffset = 0;
    recvBuffer->readOffset = 0;
    recvBuffer->isClosed = false;

    recvBuffer->blockStartOffset = 0;
    recvBuffer->blockStartIndex = 0;
    recvBuffer->blockCount = 0;
    recvBuffer->blocks = NULL;

    recvBuffer->blockCache = blockCache;
    return true;
}

void EAT_StreamReceiveBufferFinalize(EAT_StreamReceiveBuffer *recvBuffer)
{
    EAT_StreamReceiveBufferReleaseAllBlocks(recvBuffer);
    EAT_RangeUninit(&recvBuffer->bytesReceived);
}

static EAT_StreamErrorCode EAT_StreamReceiveBufferUpdateCloseOffset(
    EAT_StreamReceiveBuffer *recvBuffer, uint64_t offset)
{
    if (offset < recvBuffer->highestOffset) {
        EAT_LOG_ERR("stream %lu received final offset %lu less than highestOffset %lu", recvBuffer->streamId, offset,
            recvBuffer->highestOffset);
        return EAT_STREAM_ERROR_SEQUENCER_INVALID_STATE;
    }

    if ((recvBuffer->closeOffset != EAT_STREAM_MAX_CLOSE_OFFSET) && (offset < recvBuffer->closeOffset)) {
        EAT_LOG_ERR("stream %lu received invalids final offset %lu", recvBuffer->streamId, offset);
        return EAT_STREAM_ERROR_SEQUENCER_INVALID_STATE;
    }

    recvBuffer->closeOffset = offset;
    return EAT_STREAM_NO_ERROR;
}

static bool EAT_StreamReceiveBufferMaybeAddMoreBlocks(EAT_StreamReceiveBuffer *recvBuffer)
{
    // calculate how many blocks need
    uint64_t capacityExp = recvBuffer->highestOffset - recvBuffer->blockStartOffset;
    uint64_t blocksExp = (capacityExp + EAT_STREAM_BUFFER_BLK_SIZE_MASK) >> EAT_STREAM_BUFFER_BLK_SIZE_SHIFT;
    if (blocksExp <= recvBuffer->blockCount) {
        return true;
    }

    // blockCount is multiple of 4
    uint64_t blockCount = ((blocksExp + (EAT_STREAM_BUFFER_BLK_GROWTH - 1)) >> EAT_STREAM_BUFFER_BLK_GROWTH_SHIFT) <<
                           EAT_STREAM_BUFFER_BLK_GROWTH_SHIFT;
    EAT_StreamBufferBlock **blocks = calloc(blockCount, sizeof(EAT_StreamBufferBlock *));
    if (blocks == NULL) {
        EAT_LOG_ERR("stream %lu failed to alloc blocks", recvBuffer->streamId);
        return false;
    }

    if (recvBuffer->blocks) {
        // move the original blocks in array |recvBuffer->blocks| to new block array |blocks|,
        // and release the |recvBuffer->blocks| memory
        uint64_t j = recvBuffer->blockStartIndex;
        for (uint64_t i = 0; i < recvBuffer->blockCount; ++i) {
            blocks[i] = recvBuffer->blocks[j];
            ++j;
            if (j == recvBuffer->blockCount) {
                j = 0;
            }
        }
        free(recvBuffer->blocks);
    }

    recvBuffer->blockStartIndex = 0;
    recvBuffer->blockCount = blockCount;
    recvBuffer->blocks = blocks;
    return true;
}

static bool EAT_StreamReceiveBufferWriteData(
    EAT_StreamReceiveBuffer *recvBuffer, uint64_t offset, uint16_t length, const uint8_t *data)
{
    if (!EAT_StreamReceiveBufferMaybeAddMoreBlocks(recvBuffer)) {
        return false;
    }

    // calculate write-byte-offset (in stream wide) to start write
    uint64_t wrOffset = EAT_MAX(offset, recvBuffer->writeOffset);
    uint16_t remaining = (uint16_t)(offset + length - wrOffset);  // calculate how many data to write this time
    const uint8_t *src = &data[wrOffset - offset];                // skip the data already writen

    // calculate block offset (start from |recvBuffer->blockStartIndex|) to write |data| to
    uint64_t wrBlock = (wrOffset - recvBuffer->blockStartOffset) >> EAT_STREAM_BUFFER_BLK_SIZE_SHIFT;
    // the write-byte-offset (in stream wide) of the first byte in wrBlock
    uint64_t blockStartOffset = recvBuffer->blockStartOffset + wrBlock * EAT_STREAM_BUFFER_BLK_SIZE;
    // |recvBuffer->blocks| is ring array, so here should calculate the block index
    wrBlock = (wrBlock + recvBuffer->blockStartIndex) % recvBuffer->blockCount;
    while (remaining > 0) {
        EAT_StreamBufferBlock *block = recvBuffer->blocks[wrBlock];
        if (block == NULL) {
            block = EAT_CacheAlloc(recvBuffer->blockCache);
            if (block == NULL) {
                EAT_LOG_ERR("stream %lu failed to alloc block entries", recvBuffer->streamId);
                return false;
            }
            recvBuffer->blocks[wrBlock] = block;
        }
        // copy |data| to the correct location of the block
        uint16_t offsetInBlk = (uint16_t)(wrOffset - blockStartOffset);
        uint16_t copyLen = EAT_MIN((uint16_t)(EAT_STREAM_BUFFER_BLK_SIZE - offsetInBlk), remaining);
        if (memcpy_s(&block->buffer[offsetInBlk], EAT_STREAM_BUFFER_BLK_SIZE - offsetInBlk, src, copyLen) != EOK) {
            EAT_LOG_ERR("stream %lu copy failed, wrBlock:%lu blockStartOffset:%lu offsetInBlk:%hu copyLen:%hu",
                recvBuffer->streamId, wrBlock, blockStartOffset, offsetInBlk, copyLen);
            return false;
        }
        remaining -= copyLen;
        wrOffset += copyLen;
        src += copyLen;
        blockStartOffset += EAT_STREAM_BUFFER_BLK_SIZE;
        ++wrBlock;
        if (wrBlock == recvBuffer->blockCount) {  // ring array
            wrBlock = 0;
        }
    }
    return true;
}

static void EAT_StreamReceiveBufferMaybeClose(EAT_StreamReceiveBuffer *recvBuffer)
{
    if (recvBuffer->readOffset != recvBuffer->closeOffset) {
        return;
    }

    if (!recvBuffer->isClosed) {
        recvBuffer->isClosed = true;
    }
}

static EAT_StreamErrorCode EAT_StreamReceiveBufferCheckStreamFrame(
    const EAT_StreamReceiveBuffer *recvBuffer, uint64_t offset, uint16_t length, bool fin)
{
    if ((offset > EAT_MAX_STREAM_LENGTH) || ((EAT_MAX_STREAM_LENGTH - length) < offset)) {
        EAT_LOG_ERR("stream %lu Receive stream frame reaches max stream length. frame offset %lu length %hu",
            recvBuffer->streamId, offset, length);
        return EAT_STREAM_ERROR_LENGTH_OVERFLOW;
    }

    uint64_t nextOffset = offset + length;
    if (nextOffset > recvBuffer->closeOffset) {
        EAT_LOG_ERR("stream %lu, frame offset %lu length %hu, beyond close offset %lu", recvBuffer->streamId, offset,
            length, recvBuffer->closeOffset);
        return EAT_STREAM_ERROR_DATA_BEYOND_CLOSE_OFFSET;
    }
    if ((length > 0) && (nextOffset > recvBuffer->windowOffset)) {
        EAT_LOG_WARN("stream %lu, frame offset %lu length %hu, beyond recv window %lu", recvBuffer->streamId, offset,
            length, recvBuffer->windowOffset);
        return EAT_STREAM_ERROR_RECEIVED_TOO_MUCH_DATA;
    }

    if ((length == 0) && !fin) {
        EAT_LOG_ERR("stream %lu Received empty stream frame without fin", recvBuffer->streamId);
        return EAT_STREAM_ERROR_EMPTY_STREAM_FRAME_NO_FIN;
    }

    // Write beyond the current range this buffer is covering.
    if (nextOffset > (recvBuffer->readOffset + recvBuffer->maxCapacityBytes)) {
        EAT_LOG_ERR("stream %lu frame offset %lu length %hu, beyond capacity %lu", recvBuffer->streamId, offset,
            length, recvBuffer->readOffset + recvBuffer->maxCapacityBytes);
        return EAT_STREAM_ERROR_LENGTH_OVERFLOW;
    }
    return EAT_STREAM_NO_ERROR;
}

EAT_StreamErrorCode EAT_StreamReceiveBufferOnStreamFrame(
    EAT_StreamReceiveBuffer *recvBuffer, uint64_t offset, uint16_t length, const uint8_t *data, bool fin)
{
    EAT_StreamErrorCode err = EAT_StreamReceiveBufferCheckStreamFrame(recvBuffer, offset, length, fin);
    if (err != EAT_STREAM_NO_ERROR) {
        return err;
    }

    if (recvBuffer->isClosed) {
        EAT_LOG_DTL("stream %lu, recv buffer close was set", recvBuffer->streamId);
        return EAT_STREAM_NO_ERROR;
    }

    uint64_t nextOffset = offset + length;
    if (recvBuffer->highestOffset < nextOffset) {
        recvBuffer->highestOffset = nextOffset;
    }
    if (fin) {
        err = EAT_StreamReceiveBufferUpdateCloseOffset(recvBuffer, nextOffset);
        if (err != EAT_STREAM_NO_ERROR) {
            return err;
        }

        if (length == 0) {
            return EAT_STREAM_NO_ERROR;
        }
    }

    if (nextOffset <= recvBuffer->writeOffset) {  // duplicate data
        return EAT_STREAM_NO_ERROR;
    }

    if (!EAT_StreamReceiveBufferWriteData(recvBuffer, offset, length, data)) {
        return EAT_STREAM_ERROR_SEQUENCER_INVALID_STATE;
    }

    if (EAT_RangeAdd(&recvBuffer->bytesReceived, offset, nextOffset) == NULL) {
        EAT_LOG_ERR("stream %lu Received empty stream frame without fin", recvBuffer->streamId);
        return EAT_STREAM_ERROR_TOO_MANY_DATA_INTERVALS;
    }

    EAT_SubRange *first = EAT_RangeBegin(&recvBuffer->bytesReceived);
    if (first && (first->start == 0) && (first->end > 0)) {
        recvBuffer->writeOffset = first->end;
    }
    return EAT_STREAM_NO_ERROR;
}

uint64_t EAT_StreamReceiveBufferGetReadableRegions(
    EAT_StreamReceiveBuffer *recvBuffer, EAT_IoVec *iov, uint32_t *iovLen, bool *fin, uint64_t bytesDesired)
{
    // no more data to read
    if (recvBuffer->readOffset == recvBuffer->writeOffset) {
        *iovLen = 0;
        *fin = (recvBuffer->readOffset == recvBuffer->closeOffset) && !recvBuffer->isClosed;
        return 0;
    }

    uint64_t bytesOut = 0;
    uint64_t readableBytes = recvBuffer->writeOffset - recvBuffer->readOffset;
    uint64_t toRead = readableBytes;
    if (bytesDesired > 0) {
        // readable bytes less than |bytesDesired| and fin not received, don't read
        if ((readableBytes < bytesDesired) && (recvBuffer->writeOffset != recvBuffer->closeOffset)) {
            *iovLen = 0;
            *fin = false;
            return 0;
        }
        toRead = EAT_MIN(readableBytes, bytesDesired);
    }
    uint64_t rdBlock = (recvBuffer->readOffset - recvBuffer->blockStartOffset) >> EAT_STREAM_BUFFER_BLK_SIZE_SHIFT;
    rdBlock = (rdBlock + recvBuffer->blockStartIndex) % recvBuffer->blockCount;
    uint32_t iovCnt = 0;
    for (uint32_t i = 0; i < *iovLen; ++i) {
        EAT_StreamBufferBlock *block = recvBuffer->blocks[rdBlock];
        if ((block == NULL) || (toRead == 0)) {
            if ((block == NULL) && (toRead != 0)) {
                EAT_LOG_ERR("stream %lu fail to get received data (blocks[%lu] null), this shouldn't happen. "
                            "readOffset %lu, writeOffset %lu, bytesOut %lu",
                    recvBuffer->streamId, rdBlock, recvBuffer->readOffset, recvBuffer->writeOffset, bytesOut);
            }
            break;
        }

        uint64_t bytes;
        if (i == 0) {
            // Get first block,
            // 1. the readable region maybe within the block, deal with it separately.
            // 2. the readable region is in the middle or trailer part of the block.
            //  schematic diagram as blow (3 scenario):
            //  a. |already read:now to read:empty|
            //  b. |already read:now to read|
            //  c. |now to read:empty|
            uint64_t offsetInBlk = recvBuffer->readOffset & EAT_STREAM_BUFFER_BLK_SIZE_MASK;
            iov[i].data = (void *)&block->buffer[offsetInBlk];
            bytes = EAT_MIN(toRead, (EAT_STREAM_BUFFER_BLK_SIZE - offsetInBlk));
        } else {
            // Get readable regions of the rest blocks till either 2nd to last block
            // before gap is met or |iov| is filled. For these blocks, one whole block is a region.
            //  schematic diagram as blow (2 scenario):
            //  a. |now to read|
            //  b. |now to read:empty|
            iov[i].data = (void *)block->buffer;
            bytes = EAT_MIN(toRead, EAT_STREAM_BUFFER_BLK_SIZE);
        }
        iov[i].length = (uint16_t)bytes;
        toRead -= bytes;
        bytesOut += bytes;
        ++iovCnt;
        ++rdBlock;
        if (rdBlock == recvBuffer->blockCount) {
            rdBlock = 0;
        }
    }
    *iovLen = iovCnt;
    *fin = (bytesOut == readableBytes) && (recvBuffer->writeOffset == recvBuffer->closeOffset);
    return bytesOut;
}

uint64_t EAT_StreamReceiveBufferMaybeUpdateWindow(EAT_StreamReceiveBuffer *recvBuffer, uint64_t flowControlWindow)
{
    if (recvBuffer->writeOffset == recvBuffer->closeOffset) {
        // stop adjust stream flow controller if all data received.
        return 0;
    }

    uint64_t availableWindow = recvBuffer->windowOffset - recvBuffer->readOffset;
    if (availableWindow >= flowControlWindow / EAT_STREAM_RECV_BUFFER_DRAIN_RATIO) {
        return 0;
    }

    recvBuffer->windowOffset += flowControlWindow - availableWindow;
    return recvBuffer->windowOffset;
}

void EAT_StreamReceiveBufferMarkRead(EAT_StreamReceiveBuffer *recvBuffer, uint64_t bytesRead)
{
    uint64_t readableBytes = recvBuffer->writeOffset - recvBuffer->readOffset;
    if ((bytesRead == 0) || (readableBytes == 0)) {
        // maybe read fin
        EAT_StreamReceiveBufferMaybeClose(recvBuffer);
        return;
    }

    recvBuffer->readOffset += EAT_MIN(bytesRead, readableBytes);

    for (uint64_t i = 0; i < recvBuffer->blockCount; ++i) {
        uint64_t blockStartOffset = recvBuffer->blockStartOffset + EAT_STREAM_BUFFER_BLK_SIZE;
        if (blockStartOffset > recvBuffer->readOffset) {
            break;
        }
        // the whole block becomes empty (the 8K data in this block had been read), release it
        recvBuffer->blockStartOffset = blockStartOffset;                                         // fix blockStartOffset
        EAT_CacheFree(recvBuffer->blockCache, recvBuffer->blocks[recvBuffer->blockStartIndex]);  // free block
        recvBuffer->blocks[recvBuffer->blockStartIndex] = NULL;
        // move |recvBuffer->blockStartIndex| forward
        recvBuffer->blockStartIndex = recvBuffer->blockStartIndex + 1;
        if (recvBuffer->blockStartIndex == recvBuffer->blockCount) {  // ring array
            recvBuffer->blockStartIndex = 0;
        }
    }

    EAT_StreamReceiveBufferMaybeClose(recvBuffer);
}

void EAT_StreamReceiveBufferReleaseAllBlocks(EAT_StreamReceiveBuffer *recvBuffer)
{
    if (recvBuffer->blockCount == 0) {
        return;
    }
    for (uint64_t i = 0; i < recvBuffer->blockCount; ++i) {
        if (recvBuffer->blocks[i]) {
            EAT_CacheFree(recvBuffer->blockCache, recvBuffer->blocks[i]);
            recvBuffer->blocks[i] = NULL;
        }
    }
    free(recvBuffer->blocks);
    recvBuffer->blockStartIndex = 0;
    recvBuffer->blockCount = 0;
    recvBuffer->blocks = NULL;
}
