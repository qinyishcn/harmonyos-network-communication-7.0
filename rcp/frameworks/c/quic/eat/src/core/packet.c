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

#include "packet.h"

#include "log.h"
#include "api.h"
#include "binding.h"
#include "connection.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_PACKET

EAT_SerializedPacket *EAT_SerializedPacketCreate(EAT_Binding *binding, EAT_Connection *conn)
{
    EAT_SerializedPacket *pkt = (EAT_SerializedPacket *)EAT_CacheAlloc(&conn->freePackets);
    if (pkt == NULL) {
        return NULL;
    }

    EAT_ErrorCode err = EAT_BindingAllocData(binding, &pkt->encryptedBuffer);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_DTL("error in EAT_BindingAllocData: err %d", (int)err);
        EAT_CacheFree(&conn->freePackets, pkt);
        return NULL;
    }
    ++conn->packetSender.packetCountInUse;

    pkt->flags = 0;
    HLIST_INIT_NODE(&pkt->node);
    pkt->hasConnectionCloseFrame = false;
    pkt->binding = binding;
    HLIST_INIT(&pkt->retransmittableFrames);
    pkt->frameCount = 0;
    pkt->nonRetransmittableFrameCount = 0;
    pkt->largestAckedIfContainsAck = 0;
    pkt->packetOutState = NULL;
    pkt->ecn = EAT_PacketSentManagerGetEcn(&conn->packetSender.sentManager);

    return pkt;
}

void EAT_SerializedPacketDelete(EAT_SerializedPacket *pkt, EAT_Connection *conn)
{
    --conn->packetSender.packetCountInUse;
    EAT_Frame *frame = NULL;
    HLIST_FOR_EACH_POP(frame, EAT_Frame, node, &pkt->retransmittableFrames)
    {
        EAT_FrameDelete(frame, &conn->freeFrames);
    }

    if (pkt->encryptedBuffer) {
        EAT_BindingFreeBuffer(pkt->binding, pkt->encryptedBuffer);
        pkt->encryptedBuffer = NULL;
    }

    if (pkt->packetOutState != NULL) {
        EAT_CacheFree(&conn->packetSender.sentManager.samplerCache, pkt->packetOutState);
        pkt->packetOutState = NULL;
    }
    EAT_CacheFree(&conn->freePackets, pkt);
}

void EAT_SerializedPacketAddFrame(EAT_SerializedPacket *packet, EAT_Frame *frame)
{
    bool isReTransmittable = EAT_IsRetransmittableFrame(frame->frameType);
    packet->frameCount++;
    if (isReTransmittable) {
        HlistAddTail(&packet->retransmittableFrames, &frame->node);
    } else {
        packet->nonRetransmittableFrameCount++;
    }

    if (packet->isAckEliciting != 1 && EAT_IsAckElicitingFrame(frame->frameType)) {
        packet->isAckEliciting = 1;
    }

    if (EAT_IsAckFrame(frame->frameType)) {
        packet->largestAckedIfContainsAck = EAT_AckFrameCast(frame)->largestAcked;
        EAT_LOG_DTL("level %d packet %lu contains ack with largestAcked %lu", (int)packet->encryptLevel,
            packet->packetNumber, packet->largestAckedIfContainsAck);
    }

    EAT_LOG_DTL(
        "packet %lu: encryption level %d, add frame %d to %s frame list, total frames %u, non re-transmittable frame "
        "count %u",
        packet->packetNumber, (int)packet->encryptLevel, (int)frame->frameType,
        isReTransmittable ? "re-transmittable" : "non re-transmittable", packet->frameCount,
        packet->nonRetransmittableFrameCount);
}
