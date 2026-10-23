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

#include "connection.h"
#include "clock.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CONN

static void EAT_ConnSetMtuDiscoverAlarm(EAT_Connection *connection)
{
    if (!EAT_ConnIsHandshakeCompleted(connection) || EAT_ConnIsClosed(connection)) {
        return;
    }
    if (connection->mtuDiscovery.state == EAT_IDLE) {
        return;
    }
    uint64_t expirationTime = connection->mtuDiscovery.expires;
    EAT_ConnSetAlarm(connection, EAT_CONN_ALARM_MTU_DISCOVER, expirationTime);
}

static void EAT_ExpireMtuDiscovery(EAT_Connection *connection)
{
    EAT_MtuDiscovery *mtuDiscovery = &connection->mtuDiscovery;

    if (++mtuDiscovery->tries < EAT_DISCOVER_RETRIES) {
        EAT_SenderSendMtuDiscoveryFrames(&connection->packetSender);
        EAT_Rtt rtt = connection->packetSender.sentManager.rtt;
        // PTO = smoothed_rtt + max(4 * rttvar, kGranularity) + max_ack_delay
        uint32_t rttVar = rtt.rttVariation * EAT_PTO_TIME_MULTIPLES;
        uint64_t duration = rtt.smoothedRtt +
            EAT_MAX(rttVar, (uint32_t)connection->base.config.granularityTimeUs << 1) + rtt.maxAckDelay * EAT_US_PER_MS;
        uint64_t pto = EAT_CurrentTimeUs64() + duration;
        mtuDiscovery->expires = pto;
        return;
    }

    mtuDiscovery->maxMtu = mtuDiscovery->mtud;
    EAT_DiscoverMtu(connection);
}

static void EAT_ExpireMtuDelay(EAT_Connection *connection)
{
    EAT_MtuDiscovery *mtuDiscovery = &connection->mtuDiscovery;
    mtuDiscovery->tries = 0;
    for (int i = 0; i < EAT_DISCOVER_RETRIES; i++) {
        mtuDiscovery->mtuPnum[i] = EAT_PNUM_UNSET_PN;
    }

    EAT_SenderSendMtuDiscoveryFrames(&connection->packetSender);
    EAT_Rtt rtt = connection->packetSender.sentManager.rtt;
    // PTO = smoothed_rtt + max(4 * rttvar, kGranularity) + max_ack_delay
    uint32_t rttVar = rtt.rttVariation * EAT_PTO_TIME_MULTIPLES;
    uint64_t duration = rtt.smoothedRtt +
        EAT_MAX(rttVar, (uint32_t)connection->base.config.granularityTimeUs << 1) + rtt.maxAckDelay * EAT_US_PER_MS;
    uint64_t pto = EAT_CurrentTimeUs64() + duration;
    mtuDiscovery->expires = pto;
    mtuDiscovery->state = EAT_MTUD;
}

void EAT_ConnOnMtuDAlarmExpire(EAT_Connection *connection, uint64_t now)
{
    if (!EAT_ConnIsHandshakeCompleted(connection) || EAT_ConnIsClosed(connection)) {
        return;
    }
    if (connection->mtuDiscovery.state == EAT_IDLE) {
        return;
    }
    if (connection->mtuDiscovery.expires > now) {
        return;
    }
    switch (connection->mtuDiscovery.state) {
        case EAT_WAITING:
            EAT_ExpireMtuDelay(connection);
            break;
        case EAT_MTUD:
            EAT_ExpireMtuDiscovery(connection);
            break;
        default:
            break;
    }

    EAT_ConnSetMtuDiscoverAlarm(connection);
    return;
}

void EAT_DiscoverMtu(EAT_Connection *connection)
{
    EAT_MtuDiscovery *mtuDiscovery = &connection->mtuDiscovery;
    if (mtuDiscovery->maxMtu != 0) {
        if (mtuDiscovery->maxMtu - mtuDiscovery->mtu <= EAT_DISCOVER_MTU_PRECISION) {
            EAT_LOG_INFO("Mtu discovery end");
            mtuDiscovery->state = EAT_IDLE;
            return;
        }

        mtuDiscovery->mtud = (mtuDiscovery->mtu + mtuDiscovery->maxMtu) / 2;
    } else {
        mtuDiscovery->mtud = mtuDiscovery->mtu * EXPANSION_FACTOR;
        uint16_t maxMtu = EAT_MIN(mtuDiscovery->maxUdpPayloadSize, connection->base.config.mtu);
        if (mtuDiscovery->mtud >= maxMtu) {
            mtuDiscovery->mtud = maxMtu;
            mtuDiscovery->maxMtu = maxMtu;
        }
    }

    mtuDiscovery->state = EAT_WAITING;
    mtuDiscovery->expires = connection->roundStartTime + EAT_DISCOVER_MTU_DELAY;
    EAT_ConnSetMtuDiscoverAlarm(connection);
}

void EAT_HandleDiscoverMtu(EAT_Connection *connection, uint64_t start, uint64_t end)
{
    uint64_t pnum;
    if (connection->mtuDiscovery.state != EAT_MTUD) {
        return;
    }
    for (int i = 0; i < EAT_DISCOVER_RETRIES; i++) {
        pnum = connection->mtuDiscovery.mtuPnum[i];
        if (pnum == EAT_PNUM_UNSET_PN) {
            break;
        }
        if (pnum < start || pnum >= end) {
            continue;
        }
        EAT_LOG_DTL("after receive ack frame, change mtu from %u to %u", connection->mtuDiscovery.mtu,
            connection->mtuDiscovery.mtud);
        connection->mtuDiscovery.mtu = connection->mtuDiscovery.mtud;
        if (connection->packetSender.maxPacketLength < connection->mtuDiscovery.mtud) {
            // do not set sender maxPacketLength when mtud less than sender maxPacketLength
            EAT_SenderSetMaxPacketLen(&connection->packetSender, connection->mtuDiscovery.mtud);
        }
        EAT_DiscoverMtu(connection);
        break;
    }
}