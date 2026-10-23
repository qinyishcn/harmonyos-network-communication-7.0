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

#ifndef EAT_STREAM_ID_MANAGER_H
#define EAT_STREAM_ID_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
#include <atomic>
#else
#include <stdatomic.h>
#endif
#include "range.h"

#ifdef __cplusplus
using std::atomic_uint_least64_t;

extern "C" {
#endif

#define EAT_SERVER_INITIATED_STREAM_MASK 0x01
#define EAT_UNIDIRECTIONAL_STREAM_MASK 0x02

typedef struct EAT_StreamIdManager {
    bool isClient;
    bool isUnidirectional;

    /* For self-created streams */
    // Next stream ID to use for self-created stream
    atomic_uint_least64_t nextSelfCreatedStreamId;
    // In a multi-threaded environment, the number of self-created streams being created.
    atomic_uint_least64_t selfCreatedStreamPending;
    // Total count of self-created streams, including those that have been closed
    atomic_uint_least64_t selfCreatedStreamCount;
    // Maximum number of stream that this node can create
    // Note: This limit is first configured during negotiation and can be later updated by receiving MAX_STREAMS frame
    uint64_t selfCreatedStreamMaxCount;

    /* For incoming streams */
    uint64_t incomingStreamCount;     // The number of incoming streams that have been created
    uint64_t maxIncomingStreamCount;  // The maximum number of streams that can be opened by the peer
    uint64_t maxIncomingStreamCountAdvertised;
    uint64_t largestIncomingStreamId;
    EAT_Range closeIncomingStreams;
} EAT_StreamIdManager;

bool EAT_StreamIdManagerInitialize(EAT_StreamIdManager *streamIdManager, bool isClient, bool isUnidirectional);
void EAT_StreamIdManagerFinalize(EAT_StreamIdManager *streamIdManager);

bool EAT_StreamIdManagerCanCreateStream(const EAT_StreamIdManager *streamIdManager);

uint64_t EAT_StreamIdManagerGetSelfCreatedStreamId(EAT_StreamIdManager *streamIdManager);

void EAT_StreamIdManagerUpdateMaxOutgoingStreams(EAT_StreamIdManager *streamIdManager, uint64_t maxCount);

bool EAT_StreamIdManagerOnIncomingStream(EAT_StreamIdManager *streamIdManager, uint64_t streamId);

void EAT_StreamIdManagerOnStreamsBlockedFrame(EAT_StreamIdManager *streamIdManager, uint64_t maxCount);

void EAT_StreamIdManagerOnStreamClosed(EAT_StreamIdManager *streamIdManager, uint64_t streamId);

static inline bool EAT_StreamIdManagerIsOutgoingStream(uint64_t streamId, bool isAtServer)
{
    return ((streamId & EAT_SERVER_INITIATED_STREAM_MASK) == EAT_SERVER_INITIATED_STREAM_MASK) == isAtServer;
}

static inline bool EAT_StreamIdManagerIsIncomingStream(uint64_t streamId, bool isAtServer)
{
    return !EAT_StreamIdManagerIsOutgoingStream(streamId, isAtServer);
}

static inline bool EAT_StreamIdManagerIsUnidirectional(uint64_t streamId)
{
    return (streamId & EAT_UNIDIRECTIONAL_STREAM_MASK) == EAT_UNIDIRECTIONAL_STREAM_MASK;
}

static inline bool EAT_StreamIdManagerIsBidirectional(uint64_t streamId)
{
    return !EAT_StreamIdManagerIsUnidirectional(streamId);
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_STREAM_ID_MANAGER_H
