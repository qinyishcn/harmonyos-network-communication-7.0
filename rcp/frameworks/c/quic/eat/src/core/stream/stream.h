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

#ifndef EAT_STREAM_H
#define EAT_STREAM_H

#include <stdint.h>

#include "eat.h"
#include "hlist.h"
#include "frame.h"
#include "stream_send_buffer.h"
#include "stream_receive_buffer.h"

#ifdef __cplusplus
using std::atomic_bool;

extern "C" {
#endif

#define EAT_STREAM_SEND_FLAG_DATA 0x00000001U
#define EAT_STREAM_SEND_FLAG_RESET 0x00000002U
#define EAT_STREAM_SEND_FLAG_MAX_DATA 0x00000004U
#define EAT_STREAM_SEND_FLAG_DATA_BLOCKED 0x00000008U
#define EAT_STREAM_SEND_FLAG_STOP_SENDING 0x00000010U
#define EAT_STREAM_TYPE_MASK 0x03

#define EAT_STREAM_SEND_FLAG_CONTROL_FRAMES                                                           \
    (EAT_STREAM_SEND_FLAG_RESET | EAT_STREAM_SEND_FLAG_MAX_DATA | EAT_STREAM_SEND_FLAG_DATA_BLOCKED | \
        EAT_STREAM_SEND_FLAG_STOP_SENDING)

typedef struct EAT_Connection EAT_Connection;

typedef enum EAT_StreamType {
    STREAM_CLIENT_BID = 0,
    STREAM_SERVER_BID = 1,
    STREAM_CLIENT_UNI = 2,
    STREAM_SERVER_UNI = 3,
} EAT_StreamType;

typedef struct EAT_Stream {
    HlistNode node;

    // Handle ID for this stream, used for user API and callback
    uint32_t streamHandleId;

    // ID of the actual stream, compatible with QUIC stream ID
    uint64_t streamId;

    uint64_t createdTime;  // Timestamp of stream creation

    EAT_Connection *conn;

    bool canRead;
    bool readClosed;
    bool writeClosed;
    bool finReceived;
    uint64_t finRecvTime;  // Timestamp of when fin is received
    bool contributesToConnectionFlowControl;
    uint32_t userBlockBytes; // the size left to receiving of current receiving user data block.
    // Indicates the pending stream-related frame to send
    uint32_t streamSendFlags;
    bool isQuicStream;

    // Indicates whether FIN is set by the stream user
    bool finBuffered;
    // Indicates whether FIN is in flight (sent but not ACKed or lost)
    bool finInFlight;
    // Indicates whether FIN is ACKed
    bool finAcked;
    // Indicates whether FIN is sent
    bool finSent;

    // Indicates whether RESET_STREAM frame is acked
    bool resetAcked;
    // Indicates whether RESET_STREAM frame is sent
    bool resetSent;
    // Error code of RESET_STREAM frame
    uint64_t resetError;
    // Indicates whether STOP_SENDING frame is sent
    bool stopSendingSent;
    // Error code of STOP_SENDING frame
    uint64_t stopSendingError;

    // Error code received from peer (for GetStreamInfo)
    atomic_bool rstReceived;
    uint64_t peerResetError;        // Error code from peer's RESET_STREAM frame
    atomic_bool stopSendingReceived;
    uint64_t peerStopSendingError;  // Error code from peer's STOP_SENDING frame

    // Absolute stream offset that this stream can send based on flow control. If this offset is reached, then this
    // stream become flow-control blocked until a MAX_STREAM_DATA frame is received
    uint64_t sendWindowOffset;
    // Number of stream offset that has been sent. At all times, sentBytes <= sendWindowOffset.
    uint64_t sentBytes;

    EAT_StreamSendBuffer sendBuffer;
    EAT_StreamReceiveBuffer receiveBuffer;

    void *userObject;
} EAT_Stream;

EAT_Stream *EAT_StreamCreate(EAT_Connection *conn, uint32_t streamHandleId, const EAT_StreamConfig *streamConfig);

// Assigns the |streamId| and updates |sendWindowOffset| accordingly
void EAT_StreamAssignStreamId(EAT_Stream *stream, uint64_t streamId);

void EAT_StreamDestroy(EAT_Stream *stream);

// Resets stream with |appError|, sends RST and STOP_SENDING stream if haven't sent
void EAT_StreamReset(EAT_Stream *stream, uint64_t appError);

// Shuts down the specified direction(s) of the stream.
void EAT_StreamShutdown(EAT_Stream *stream, EAT_QuicStreamShutdown shutdown, uint64_t appError);

// Closes the write side of stream when RESET_FRAME or FIN is ACKed. Closes and destroys the stream if read side was
// closed before
void EAT_StreamCloseWriteSide(EAT_Stream *stream);

// Closes the read side of stream when RESET_FRAME or FIN is received. Closes and destroys the stream if write
// was closed before
void EAT_StreamCloseReadSide(EAT_Stream *stream);

// Saves stream data for later send and retransmit
bool EAT_StreamSaveStreamData(EAT_Stream *stream, uint8_t *buffer, uint64_t length, bool fin);

// Checks whether stream data can be sent according to flow control
bool EAT_StreamCanWriteData(EAT_Stream *stream, uint64_t connectionSendWindow);

// Gets the information of next stream data block based on flow control window
void EAT_StreamGetNextSendDataInfo(
    EAT_Stream *stream, uint64_t connectionSendWindow, uint64_t *offset, uint64_t *length, bool *fin);

// Copies stream data starting at |offset| with length |totalCopyLength| to |buffer|. The caller ensure that
// |totalCopyLength| will not surpass |buffer|'s size
bool EAT_StreamCopyStreamData(EAT_Stream *stream, uint8_t *buffer, uint64_t offset, uint64_t totalCopyLength);

// Indicates that stream data from |offset| to |offset| + |length| is consumed to send. |finConsumed| indicates whether
// FIN is consumed to send
void EAT_StreamOnStreamDataConsumed(EAT_Stream *stream, uint64_t offset, uint64_t length, bool finConsumed);

void EAT_StreamOnStreamFrameAcked(EAT_Stream *stream, const EAT_StreamFrame *frame);

bool EAT_StreamOnStreamFrameLost(EAT_Stream *stream, const EAT_StreamFrame *frame);

bool EAT_StreamHasPendingStreamData(EAT_Stream *stream);

// Indicates whether FIN need to be sent (buffered but not in flight or ACked)
bool EAT_StreamHasPendingFin(EAT_Stream *stream);

uint64_t EAT_StreamGetRemainingSendWindow(EAT_Stream *stream);

void EAT_StreamOnStreamFrame(EAT_Stream *stream, const EAT_StreamFrame *frame);
void EAT_StreamOnResetStreamFrame(EAT_Stream *stream, const EAT_ResetStreamFrame *frame);
void EAT_StreamOnStopSendingFrame(EAT_Stream *stream, const EAT_StopSendingFrame *frame);
void EAT_StreamOnMaxStreamDataFrame(EAT_Stream *stream, uint64_t maxData);
void EAT_StreamOnDataBlockedFrame(EAT_Stream *stream, uint64_t maxData);

void EAT_StreamOnUnrecoverableError(EAT_Stream *stream, EAT_StreamErrorCode error);

void EAT_StreamOnCanCommitData(EAT_Stream *stream);

bool EAT_StreamCanSendData(bool isClient, EAT_StreamType type);
bool EAT_StreamCanRecvData(bool isClient, EAT_StreamType type);
void EAT_SetQuicStreamDirectionOpt(EAT_Stream *stream, bool isClient);

static inline EAT_StreamType EAT_GetStreamType(uint64_t streamId)
{
    return (EAT_StreamType)(streamId & EAT_STREAM_TYPE_MASK);
}

#ifdef __cplusplus
}
#endif

#endif
