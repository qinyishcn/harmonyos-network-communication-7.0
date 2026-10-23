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

#include "stream_id_manager.h"
#include "connection.h"
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_STREAM_ID_MANAGER

#define EAT_STREAM_ID_INCREMENT 4ULL

#define EAT_CLIENT_UNIDIRECTIONAL_STREAM_INITIAL_ID 2
#define EAT_CLIENT_BIDIRECTIONAL_STREAM_INITIAL_ID 0
#define EAT_SERVER_UNIDIRECTIONAL_STREAM_INITIAL_ID 3
#define EAT_SERVER_BIDIRECTIONAL_STREAM_INITIAL_ID 1

#define EAT_INVALID_STREAM_ID UINT64_MAX
#define EAT_MAX_STREAM_COUNT ((0xffffffff >> 2) + 1)
#define EAT_MAX_STREAMS_WINDOW_DIVISOR 2

static uint32_t EAT_StreamIdManagerGetInitialOutgoingStreamId(bool isClient, bool isUnidirectional)
{
    if (isClient) {
        return (isUnidirectional) ? EAT_CLIENT_UNIDIRECTIONAL_STREAM_INITIAL_ID
                                  : EAT_CLIENT_BIDIRECTIONAL_STREAM_INITIAL_ID;
    }

    return (isUnidirectional) ? EAT_SERVER_UNIDIRECTIONAL_STREAM_INITIAL_ID
                              : EAT_SERVER_BIDIRECTIONAL_STREAM_INITIAL_ID;
}

static EAT_Connection *EAT_FindConnectionByStreamIdManager(EAT_StreamIdManager *streamIdManager)
{
    if (streamIdManager->isUnidirectional) {
        return EAT_CONTAINER_OF(streamIdManager, EAT_Connection, unidirectionalStreamIdManager);
    } else {
        return EAT_CONTAINER_OF(streamIdManager, EAT_Connection, bidirectionalStreamIdManager);
    }
}

bool EAT_StreamIdManagerInitialize(EAT_StreamIdManager *streamIdManager, bool isClient, bool isUnidirectional)
{
    streamIdManager->isClient = isClient;
    streamIdManager->isUnidirectional = isUnidirectional;

    // Calculate the correct connection pointer based on streamIdManager address
    EAT_Connection *conn = EAT_FindConnectionByStreamIdManager(streamIdManager);
    atomic_init(&streamIdManager->nextSelfCreatedStreamId,
        EAT_StreamIdManagerGetInitialOutgoingStreamId(isClient, isUnidirectional));
    atomic_init(&streamIdManager->selfCreatedStreamPending, 0);
    atomic_init(&streamIdManager->selfCreatedStreamCount, 0);

    if (isUnidirectional) {
        streamIdManager->selfCreatedStreamMaxCount = conn->base.transportParametersRemote.initialMaxStreamsUni;
        streamIdManager->maxIncomingStreamCount = conn->base.config.transportParametersLocal.initialMaxStreamsUni;
    } else {
        streamIdManager->selfCreatedStreamMaxCount = conn->base.transportParametersRemote.initialMaxStreamsBidi;
        streamIdManager->maxIncomingStreamCount = conn->base.config.transportParametersLocal.initialMaxStreamsBidi;
    }
    streamIdManager->incomingStreamCount = 0;
    streamIdManager->maxIncomingStreamCountAdvertised = streamIdManager->maxIncomingStreamCount;
    streamIdManager->largestIncomingStreamId = EAT_INVALID_STREAM_ID;
    return EAT_RangeInit(&streamIdManager->closeIncomingStreams, UINT32_MAX);
}

void EAT_StreamIdManagerFinalize(EAT_StreamIdManager *streamIdManager)
{
    EAT_RangeUninit(&streamIdManager->closeIncomingStreams);
}

bool EAT_StreamIdManagerCanCreateStream(const EAT_StreamIdManager *streamIdManager)
{
    return atomic_load(&streamIdManager->selfCreatedStreamCount) < streamIdManager->selfCreatedStreamMaxCount;
}

uint64_t EAT_StreamIdManagerGetSelfCreatedStreamId(EAT_StreamIdManager *streamIdManager)
{
    uint64_t streamId = atomic_fetch_add(&streamIdManager->nextSelfCreatedStreamId, EAT_STREAM_ID_INCREMENT);
    return streamId;
}

void EAT_StreamIdManagerUpdateMaxOutgoingStreams(EAT_StreamIdManager *streamIdManager, uint64_t maxCount)
{
    if (maxCount > streamIdManager->selfCreatedStreamMaxCount) {
        uint64_t maxOutgoingStream = streamIdManager->selfCreatedStreamMaxCount;
        streamIdManager->selfCreatedStreamMaxCount = maxCount;
        if (maxOutgoingStream == atomic_load(&streamIdManager->selfCreatedStreamCount)) {
            EAT_Connection *conn = EAT_FindConnectionByStreamIdManager(streamIdManager);
            EAT_ConnOnCanCreateNewOutgoingStream(conn, !streamIdManager->isUnidirectional);
        }
    }
}

static uint32_t EAT_StreamIdManagerFirstIncomingStreamId(EAT_StreamIdManager *streamIdManager)
{
    return EAT_StreamIdManagerGetInitialOutgoingStreamId(!streamIdManager->isClient, streamIdManager->isUnidirectional);
}

static bool EAT_StreamIdManagerIsClosedStream(EAT_StreamIdManager *streamIdManager, uint64_t streamId)
{
    return EAT_RangeHasValue(&streamIdManager->closeIncomingStreams, streamId / EAT_STREAM_ID_INCREMENT);
}

bool EAT_StreamIdManagerOnIncomingStream(EAT_StreamIdManager *streamIdManager, uint64_t streamId)
{
    if ((streamIdManager->largestIncomingStreamId != EAT_INVALID_STREAM_ID) &&
        (streamId <= streamIdManager->largestIncomingStreamId)) {
        if (EAT_StreamIdManagerIsClosedStream(streamIdManager, streamId)) {
            return false;
        }
        return true;
    }

    uint64_t leastNewStreamId = (streamIdManager->largestIncomingStreamId == EAT_INVALID_STREAM_ID)
                                    ? EAT_StreamIdManagerFirstIncomingStreamId(streamIdManager)
                                    : streamIdManager->largestIncomingStreamId + EAT_STREAM_ID_INCREMENT;
    uint64_t incrementCount = (streamId - leastNewStreamId) / EAT_STREAM_ID_INCREMENT + 1;
    uint64_t incomingStreamCount = streamIdManager->incomingStreamCount + incrementCount;
    if (incomingStreamCount > streamIdManager->maxIncomingStreamCount) {
        return false;
    }

    streamIdManager->incomingStreamCount = incomingStreamCount;
    streamIdManager->largestIncomingStreamId = streamId;
    return true;
}

void EAT_StreamIdManagerOnStreamsBlockedFrame(EAT_StreamIdManager *streamIdManager, uint64_t maxCount)
{
    if (maxCount >= streamIdManager->maxIncomingStreamCountAdvertised) {
        return;
    }
    EAT_Connection *conn = EAT_FindConnectionByStreamIdManager(streamIdManager);
    EAT_ConnSendMaxStreams(conn, !streamIdManager->isUnidirectional, streamIdManager->maxIncomingStreamCountAdvertised);
}

void EAT_StreamIdManagerOnStreamClosed(EAT_StreamIdManager *streamIdManager, uint64_t streamId)
{
    if (EAT_StreamIdManagerIsOutgoingStream(streamId, !streamIdManager->isClient)) {
        return;
    }

    // add stream id to closed range
    // here use "streamId / EAT_STREAM_ID_INCREMENT" to chang discontinuative stream_id to continuative u32 value:
    // 0,4,8,12... -> 0,1,2,3,...
    // 1,5,9,13... -> 0,1,2,3,...
    EAT_RangeAddValue(&streamIdManager->closeIncomingStreams, streamId / EAT_STREAM_ID_INCREMENT);

    if (streamIdManager->maxIncomingStreamCount == EAT_MAX_STREAM_COUNT) {
        return;
    }

    // One stream closed, and another one can be opened.
    streamIdManager->maxIncomingStreamCount++;
    if ((streamIdManager->maxIncomingStreamCountAdvertised - streamIdManager->incomingStreamCount) >
        (streamIdManager->maxIncomingStreamCount / EAT_MAX_STREAMS_WINDOW_DIVISOR)) {
        return;
    }

    streamIdManager->maxIncomingStreamCountAdvertised = streamIdManager->maxIncomingStreamCount;
    EAT_Connection *conn = EAT_FindConnectionByStreamIdManager(streamIdManager);
    EAT_ConnSendMaxStreams(conn, !streamIdManager->isUnidirectional, streamIdManager->maxIncomingStreamCountAdvertised);
}
