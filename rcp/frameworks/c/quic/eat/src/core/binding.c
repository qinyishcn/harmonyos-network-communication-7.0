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

#include "binding.h"

#include <stdlib.h>
#include "connection.h"
#include "packet.h"
#include "securec.h"
#include "clock.h"
#include "packet_unpacker.h"
#include "packet_packer.h"
#include "crypto.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_BINDING
#define EAT_SERVER_TIMEWAIT_TIME_MS (30 * 1000)

typedef struct EatCid {
    uint8_t *id;
    size_t length;
    EAT_HeadVersion headerVersion;
} EatCid;

static unsigned BuildStatelessReset(EAT_Binding *binding, EAT_Packet *recvPacketList);
static unsigned BuildRetry(EAT_Binding *binding, EAT_Packet *recvPacketList);
static void EAT_FreeBinding(EAT_Binding *binding);
static EAT_Binding *CreateListenerBinding(void);

static void EAT_BindingReceiveForServer(
    EAT_Binding *binding, EAT_Packet *packets[], uint32_t cnt, EAT_HeadVersion hdVersion);
static void EAT_BindingReleasePackets(EAT_Binding *binding, EAT_Packet *packets[], uint32_t cnt);
static void EAT_BindingDispatchRecvPackets(
    EAT_Binding *binding, EatCid *cid, EAT_Packet *packets[], uint32_t cnt, bool hasInitialPkt);

static void EAT_DestroyEatServer(EatServer *s);

EAT_Binding *EAT_BindingCreate(EAT_Role role)
{
    EAT_Binding *binding = NULL;
    switch (role) {
        case EAT_SERVER:
            binding = (EAT_Binding *)EAT_ALLOC(sizeof(EAT_Binding), EAT_MEM_NORMAL_BINDING);
            break;
        case EAT_CLIENT:
            binding = (EAT_Binding *)EAT_ALLOC(sizeof(EAT_Binding), EAT_MEM_DEFAULT);
            break;
        case EAT_LISTENER:
            binding = CreateListenerBinding();
            break;
        default:
            return NULL;
    };
    if (binding) {
        binding->originCid = NULL;
        binding->originCidLen = 0;
        binding->role = role;
        binding->parent = NULL;
        binding->mtu = EAT_MIN_MTU;
    }
    return binding;
}

EAT_ErrorCode EAT_BindingInitialize(EAT_Binding *binding, EAT_BindingConfig *config)
{
    if (config->ioHandler == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (binding == NULL ||
        (binding->role != EAT_SERVER && binding->role != EAT_LISTENER && binding->role != EAT_CLIENT)) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    binding->ioHandler = config->ioHandler;
    if (binding->role == EAT_LISTENER) {
        if (config->serverHandler == NULL || config->serverHandler->accept == NULL ||
            config->serverHandler->listener == NULL) {
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
        EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
        listenerBinding->serverHandler = *config->serverHandler;
    }
    binding->mtu = config->mtu;
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_Binding *CreateListenerBinding(void)
{
    EAT_Binding *binding;
    EAT_ListenerBinding *listenerBinding =
        (EAT_ListenerBinding *)EAT_ALLOC(sizeof(EAT_ListenerBinding), EAT_MEM_DEFAULT);
    if (listenerBinding == NULL) {
        return NULL;
    }
    if (!EAT_TimerInitialize(&listenerBinding->timeWaitTimer, EAT_CurrentTimeUs64())) {
        EAT_FREE(listenerBinding, EAT_MEM_DEFAULT);
        return NULL;
    }
    const uint32_t defaultHashMapSize = 100;
    if (!EAT_HashMapInitialize(&listenerBinding->eatMap, defaultHashMapSize, 0)) {
        EAT_FREE(listenerBinding, EAT_MEM_DEFAULT);
        return NULL;
    }
    listenerBinding->listenerSslCtx.sslCtx = SSL_CTX_new(TLS_method());
    listenerBinding->listenerSslCtx.initialized = false;
    binding = &listenerBinding->binding;
    listenerBinding->stopAccept = false;
    HLIST_INIT(&listenerBinding->timeWaitList);

    return binding;
}

static void EAT_FreeListenerBinding(EAT_Binding *binding)
{
    EAT_ListenerBinding *ls = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    SSL_CTX_free(ls->listenerSslCtx.sslCtx);
    EAT_HashMapDestroy(&ls->eatMap, (EAT_HashMapValueDestructor)EAT_DestroyEatServer);
    EAT_TimerFinalize(&ls->timeWaitTimer);
    if (ls->timeWaitList.size != 0) {
        EAT_LOG_ERR("Listener binding not fully clear");
    }
    EAT_FREE(ls, EAT_MEM_DEFAULT);
}

static void EAT_FreeBinding(EAT_Binding *binding)
{
    if (binding->originCid != NULL) {
        free((void *)binding->originCid);
        binding->originCid = NULL;
        binding->originCidLen = 0;
    }
    switch (binding->role) {
        case EAT_SERVER:
            EAT_FREE(binding, EAT_MEM_NORMAL_BINDING);
            break;
        case EAT_CLIENT:
            EAT_FREE(binding, EAT_MEM_DEFAULT);
            break;
        case EAT_LISTENER:
            EAT_FreeListenerBinding(binding);
            break;
        default:
            EAT_LOG_ERR("invalid binding role: %d", (uint32_t)binding->role);
            break;
    };
}

EAT_ErrorCode EAT_BindingDestroy(EAT_Binding *binding)
{
    if (binding != NULL) {
        EAT_FreeBinding(binding);
    }
    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_BindingProcessStatelessOperation(
    EAT_Binding *binding, EAT_StatelessOperation operationType, EAT_Packet *recvPacketList)
{
    unsigned bytes = 0;
    switch (operationType) {
        case EAT_OPER_TYPE_STATELESS_RESET:
            bytes = BuildStatelessReset(binding, recvPacketList);
            break;
        case EAT_OPER_TYPE_RETRY:
            bytes = BuildRetry(binding, recvPacketList);
            break;
        default:
            EAT_LOG_WARN("invalid operation type");
    }

    if (bytes != 0) {
        (void)EAT_BindingFlush(binding);
    }
}

static unsigned BuildRetry(EAT_Binding *binding, EAT_Packet *recvPacketList)
{
    return EAT_DEFAULT_PACKET_LEN;
}

static unsigned BuildStatelessReset(EAT_Binding *binding, EAT_Packet *recvPacketList)
{
    return EAT_DEFAULT_PACKET_LEN;
}

void EAT_BindingReleaseStatelessOperation(EAT_StatelessContext *context, bool hasReturnDatagram)
{}

void EAT_BindingReceive(EAT *eat, EAT_Packet *packets[], uint32_t cnt)
{
    EAT_Binding *binding = eat->binding;
    EAT_HeadVersion hdVersion = eat->headerVersion;
    // binding is inner module, no need to check the parameters, caller ensures that they are correct.
    const EAT_Role role = binding->role;
    if (eat->conn != NULL && (role == EAT_CLIENT || role == EAT_SERVER)) {
        EAT_Connection *conn = EAT_ConnectionCast(eat->conn);
        if (EAT_ConnOnReceivePackets(conn, packets, cnt) == EAT_ERROR_CODE_SUCCESS) {
            return;
        }
    } else if (role == EAT_LISTENER) {
        EAT_BindingReceiveForServer(binding, packets, cnt, hdVersion);
        return;
    } else {
        EAT_LOG_ERR("this binding should not receive data, EAT role is: %d", (uint32_t)binding->role);
    }
    EAT_BindingReleasePackets(binding, packets, cnt);
}

static void EAT_BindingReceiveForServer(
    EAT_Binding *binding, EAT_Packet *packets[], uint32_t cnt, EAT_HeadVersion hdVersion)
{
    EatCid preCid = {};
    preCid.length = EAT_CID_LEN;
    preCid.headerVersion = hdVersion;
    uint32_t j = 0;
    uint32_t i = 0;
    bool hasInitialPkt = false;

    for (; i < cnt; ++i) {
        uint8_t *cid = GetHeadCid(packets[i], hdVersion);
        if ((preCid.id != NULL) && (memcmp(cid, preCid.id, EAT_CID_LEN) != 0)) {
            EAT_BindingDispatchRecvPackets(binding, &preCid, &packets[j], i - j, hasInitialPkt);
            j = i;
            hasInitialPkt = false;
        }

        preCid.id = cid;
        switch (hdVersion) {
            case EAT_HEAD_VERSION_IETF_V1: {
                EAT_PacketHeader *header = (EAT_PacketHeader *)(void *)packets[i]->buffer;
                if (header->isLong && (header->longHeader.packetType == (uint8_t)EAT_PKT_TYPE_INITIAL)) {
                    hasInitialPkt = true;
                }
                break;
            }
            case EAT_HEAD_VERSION_V1: {
                EAT_TPPacketHeader *header = (EAT_TPPacketHeader *)(void *)packets[i]->buffer;
                if (header->packetType == (uint8_t)EAT_PKT_TYPE_INITIAL) {
                    hasInitialPkt = true;
                }
                break;
            }
            case EAT_HEAD_VERSION_MAX:
            default:
                break;
        }
    }

    if (j != i) {
        EAT_BindingDispatchRecvPackets(binding, &preCid, &packets[j], i - j, hasInitialPkt);
    }
}

static void EAT_BindingReleasePackets(EAT_Binding *binding, EAT_Packet *packets[], uint32_t cnt)
{
    for (uint32_t i = 0; i < cnt; ++i) {
        EAT_BindingFreeReceivedPacket(binding, packets[i]);
    }
}

static EatServer *EAT_CreateEatServer(EAT_Binding *binding, uint8_t *cid)
{
    EatServer *server = (EatServer *)EAT_ALLOC_WITH_ZERO(sizeof(EatServer), EAT_MEM_DEFAULT);
    if (server == NULL) {
        return NULL;
    }
    server->cid = (uint8_t *)EAT_ALLOC(EAT_CID_LEN, EAT_MEM_DEFAULT);
    if (server->cid == NULL) {
        EAT_FREE(server, EAT_MEM_DEFAULT);
        return NULL;
    }
    (void)memcpy_s(server->cid, EAT_CID_LEN, cid, EAT_CID_LEN);
    server->cidLength = EAT_CID_LEN;
    server->timeWaitTimeMs = EAT_SERVER_TIMEWAIT_TIME_MS;
    server->listenerBinding = binding;
    HlistDelNode(&server->node);
    return server;
}

static void EAT_DestroyEatServer(EatServer *s)
{
    if (!s) {
        return;
    }

    HlistDelNode(&s->node);
    if (s->cid) {
        EAT_FREE(s->cid, EAT_MEM_DEFAULT);
        s->cid = NULL;
    }
    if (s->terminatePacket != NULL) {
        free(s->terminatePacket);
        s->terminatePacket = NULL;
        s->terminatePacketLen = 0;
    }
    EAT_FREE(s, EAT_MEM_DEFAULT);
}

static EatServer *EAT_EatServerFailed(EAT_ListenerBinding *listenerBinding, EatServer *server, EAT *serverEat)
{
    if (server != NULL) {
        EAT_DestroyEatServer(server);
        server = NULL;
    }
    if (serverEat != NULL) {
        listenerBinding->serverHandler.destroy(serverEat);
        serverEat = NULL;
    }
    return server;
}

static void EAT_InitLongHeaderInfoForConnCloseFrame(EAT_PacketHeaderInfo *headerInfo)
{
    headerInfo->packetNumberLen = EAT_PACKET_NUMBER_LEN;
    headerInfo->packetNumber = 0;
}

static uint16_t EAT_BindEncodeFrameHeader(EAT_PacketPacker *packer, EAT_Buffer *frameBuffer, EAT_Packet *packet,
    EAT_HeadVersion headerVersion, uint8_t *dstCid)
{
    packer->plainText = frameBuffer->buffer;
    packer->maxPlainTextLen = EAT_MIN_MTU - EAT_CRYPTO_RESERVED_LEN;
    uint16_t headerLength;
    if (headerVersion == EAT_HEAD_VERSION_IETF_V1) {
        EAT_PacketHeaderInfo headerInfo = {};
        if (EAT_PacketUnpackerDecodeHeader(&headerInfo, packet->buffer, packet->length, EAT_CID_LEN, headerVersion) ==
            0) {
            return 0;
        }
        EAT_InitLongHeaderInfoForConnCloseFrame(&headerInfo);
        headerLength = EAT_PacketPackerEncodeLongHeader(packer, &headerInfo, false);
        packer->payloadLength = headerInfo.packetNumberLen;
        (void)memcpy_s(dstCid, EAT_CID_LEN, headerInfo.dstCid, EAT_CID_LEN);
    } else if (headerVersion == EAT_HEAD_VERSION_V1) {
        EAT_TPPacketHeaderInfo headerInfo = {};
        if (EAT_PacketUnpackerDecodeTPHeader(&headerInfo, packet->buffer, packet->length) == 0) {
            return 0;
        }
        headerLength = EAT_PacketPackerEncodeTPHeader(packer, &headerInfo);
        packer->payloadLength = 0;
        (void)memcpy_s(dstCid, EAT_CID_LEN, (uint8_t *)headerInfo.dstCid, EAT_CID_LEN);
    } else {
        return 0;
    }

    return headerLength;
}

static bool EAT_BindEncodeConnCloseFrame(EAT_PacketBuffer *pBuffer, uint64_t errorCode, const char *errorReason)
{
    EAT_Frame *f = EAT_FrameNew(EAT_FRAME_CONNECTION_CLOSE, NULL);
    if (f == NULL) {
        EAT_LOG_ERR("EAT_FrameNew failed");
        return false;
    }

    EAT_ConnectionCloseFrame *frame = EAT_ConnectionCloseFrameCast(f);
    frame->errorCode = errorCode;
    frame->frameType = EAT_FRAME_CONNECTION_CLOSE;
    frame->reasonPhrase = errorReason;
    frame->reasonPhraseLength = (uint32_t)(strlen(errorReason) + 1);
    if (!EAT_FrameEncode(f, pBuffer)) {
        EAT_LOG_ERR("EAT_FrameEncode return error");
        free(f);
        return false;
    }

    free(f);
    return true;
}

static bool EAT_EncodePackerPayloadLength(EAT_PacketPacker *packer, EAT_Buffer *frameBuffer)
{
    if (packer->payloadLengthOffset != 0) {
        EAT_PacketBuffer pb = {
            .base = frameBuffer->buffer,
            .offset = packer->payloadLengthOffset,
            .length = EAT_MIN_MTU - EAT_CRYPTO_RESERVED_LEN,
        };
        if (EAT_EncodeVariableInt(packer->payloadLength, &pb) == 0) {
            return false;
        }
    }
    return true;
}

static EAT_ErrorCode EAT_EncryptConnCloseFramePacket(
    uint8_t *dstCid, EAT_Buffer *frameBuffer, uint16_t *encryptedLen, uint16_t headerLength, Secret *sec)
{
    EAT_ErrorCode err = EAT_ERROR_CODE_SUCCESS;
    EAT_ParameterForEncrypt encryptParam = {EAT_ENCRYPTION_LEVEL_INITIAL, 0, &frameBuffer->buffer[headerLength],
        (uint16_t)(frameBuffer->length - headerLength), &frameBuffer->buffer[headerLength], headerLength};
    err = EAT_CryptoEncryptInitialPacket(dstCid, &encryptParam, encryptedLen, sec);
    return err;
}

static void EAT_InitCryptoForConnCloseFrame(EAT_Crypto *crypto, uint8_t *dstCid)
{
    crypto->writeSecrets[EAT_ENCRYPTION_LEVEL_INITIAL] = EAT_CreateInitialSecretForConnCloseFrame(dstCid);
}

static bool EAT_EncryptConnClosePkt(EAT_PacketPacker *packer, EAT_Buffer *frameBuffer, uint8_t *dstCid,
    uint16_t headerLength, EAT_HeadVersion headerVersion)
{
    uint16_t encryptedLen = 0;
    EAT_Crypto crypto = {};
    EAT_InitCryptoForConnCloseFrame(&crypto, dstCid);
    if (EAT_EncryptConnCloseFramePacket((uint8_t *)dstCid, frameBuffer, &encryptedLen, headerLength,
        crypto.writeSecrets[EAT_ENCRYPTION_LEVEL_INITIAL]) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("error in EAT_CryptoEncryptInitialPacket: %d", (int)EAT_ERROR_CODE_ENCRYPT_ERROR);
        EAT_CryptoFinalize(&crypto);
        return false;
    }
    frameBuffer->length = encryptedLen + headerLength;
    if (headerVersion == EAT_HEAD_VERSION_IETF_V1 &&
        !EAT_PacketApplyHeaderProtection(packer, frameBuffer->buffer, frameBuffer->length, &crypto)) {
        EAT_CryptoFinalize(&crypto);
        return false;
    }
    EAT_CryptoFinalize(&crypto);
    return true;
}

static bool EAT_BindSendConnCloseFrame(EAT_Binding *binding, EAT_Packet *packet, EAT_HeadVersion headerVersion,
    uint64_t errorCode, const char *errorReason)
{
    EAT_Buffer *frameBuffer = NULL;
    EAT_ErrorCode err = EAT_BindingAllocData(binding, &frameBuffer);
    if (err != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("error in EAT_BindingAllocData: err %d", (int)err);
        return false;
    }

    uint8_t dstCid[EAT_CID_LEN] = {0};
    EAT_PacketPacker packer = {0};
    uint16_t headerLength = EAT_BindEncodeFrameHeader(&packer, frameBuffer, packet, headerVersion, (uint8_t *)dstCid);
    if (headerLength == 0) {
        goto FAILED;
    }
    packer.headerLength = headerLength;
    EAT_PacketBuffer pBuffer = {
        .base = frameBuffer->buffer,
        .offset = headerLength,
        .length = EAT_MIN_MTU - EAT_CRYPTO_RESERVED_LEN,
    };
    if (!EAT_BindEncodeConnCloseFrame(&pBuffer, errorCode, errorReason)) {
        goto FAILED;
    }

    frameBuffer->length = pBuffer.offset;
    uint16_t paddingLength = (uint16_t)(pBuffer.length - frameBuffer->length);
    if (paddingLength > 0) {
        (void)memset_s(pBuffer.base + pBuffer.offset, paddingLength, 0, paddingLength);
    }
    frameBuffer->length += paddingLength;

    packer.payloadLength += (uint16_t)(frameBuffer->length - headerLength);
    if (!binding->disableEncrypt) {
        packer.payloadLength += EAT_AEAD_TAG_LEN;
    }
    if (!EAT_EncodePackerPayloadLength(&packer, frameBuffer)) {
        goto FAILED;
    }

    if (!binding->disableEncrypt &&
        !EAT_EncryptConnClosePkt(&packer, frameBuffer, dstCid, headerLength, headerVersion)) {
        goto FAILED;
    }

    if (EAT_ListenerSend(binding, frameBuffer, ECN_NON_ECT, &(packet->route.remoteAddress)) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("error in EAT_ListenerSend: %d", (int)err);
        goto FAILED;
    }
    return true;

FAILED:
    EAT_BindingFreeBuffer(binding, frameBuffer);
    return false;
}

static EatServer *EAT_BindRestoreServer(EAT_Binding *binding, EatCid *cid, EAT_Packet *packets[], EatServer *server)
{
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    EAT_Route *route = &packets[0]->route;
    EAT *serverEat =
        listenerBinding->serverHandler.create(listenerBinding->serverHandler.listener, route, cid->id, EAT_CID_LEN);
    if (serverEat == NULL) {
        return EAT_EatServerFailed(listenerBinding, server, serverEat);
    }
    server->eat = (void *)serverEat;
    EAT_ErrorCode ret = listenerBinding->serverHandler.accept(serverEat, route);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        return EAT_EatServerFailed(listenerBinding, server, serverEat);
    }
    return server;
}

static EatServer *EAT_BindCreateServer(EAT_Binding *binding, EatCid *cid, EAT_Packet *packets[])
{
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    const EAT_Vector key = {.length = cid->length, .buffer = cid->id};
    EatServer *server = EAT_CreateEatServer(binding, cid->id);
    if (server == NULL) {
        return NULL;
    }

    EAT_Route *route = &packets[0]->route;
    EAT *serverEat =
        listenerBinding->serverHandler.create(listenerBinding->serverHandler.listener, route, cid->id, EAT_CID_LEN);
    if (serverEat == NULL) {
        goto FAILED;
    }
    server->eat = (void *)serverEat;
    void *conflict = NULL;
    if (!EAT_HashMapInsert(&listenerBinding->eatMap, key, server, (void **)&conflict)) {
        // eat not initialize, stateless RST to peer
        EAT_LOG_ERR("insert hash map failed");
        goto FAILED;
    }

    EAT_ErrorCode ret = listenerBinding->serverHandler.accept(serverEat, route);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        if (ret == EAT_ERROR_CODE_CONFLICT_TPGN) {
            if (!EAT_BindSendConnCloseFrame(binding, packets[0], cid->headerVersion,
                EAT_TRANSPORT_ERROR_CONFLICT_TPGN_ERROR, "tpgn is conflicted in server")) {
                    EAT_LOG_FATAL("send connection close frame for tpgn conflict failed");
                }
        }
        if (EAT_HashMapRemove(&listenerBinding->eatMap, key) == NULL) {
            EAT_LOG_FATAL("remove hash map failed");
        }
        goto FAILED;
    }
    return server;
FAILED:
    return EAT_EatServerFailed(listenerBinding, server, serverEat);
}

bool EAT_BindingSendTerminatePacket(EAT_Binding *binding, uint8_t *terminatePacket, uint16_t terminatePacketLen)
{
    EAT_Buffer *buffer = NULL;
    if (EAT_BindingAllocData(binding, &buffer) != EAT_ERROR_CODE_SUCCESS) {
        return false;
    }
    if (memcpy_s(buffer->buffer, binding->mtu, terminatePacket, terminatePacketLen) != EOK) {
        EAT_BindingFreeBuffer(binding, buffer);
        return false;
    }
    buffer->length = terminatePacketLen;
    if (EAT_BindingSend(binding, buffer, ECN_NON_ECT) != EAT_ERROR_CODE_SUCCESS) {
        EAT_BindingFreeBuffer(binding, buffer);
        return false;
    }
    (void)EAT_BindingFlush(binding);
    return true;
}

static void EAT_BindingDispatchRecvPackets(
    EAT_Binding *binding, EatCid *cid, EAT_Packet *packets[], uint32_t cnt, bool hasInitialPkt)
{
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    EAT_HashMap *eatMap = &listenerBinding->eatMap;
    const EAT_Vector key = {.length = cid->length, .buffer = cid->id};
    EatServer *server = EAT_HashMapFind(eatMap, key);
    if (server == NULL) {
        if (!listenerBinding->stopAccept && hasInitialPkt) {
            server = EAT_BindCreateServer(binding, cid, packets);
        }
    }

    if (binding->enableOutOfBand) {
        if (server == NULL) {
            server = EAT_BindCreateServer(binding, cid, packets);
        }
        if (server != NULL && server->eat == NULL) {
            server = EAT_BindRestoreServer(binding, cid, packets, server);
            if (server != NULL) {
                server->isTimeWait = false;
            }
        }
    }

    if (server == NULL) {
        EAT_BindingProcessStatelessOperation(binding, EAT_OPER_TYPE_STATELESS_RESET, NULL);
        EAT_BindingReleasePackets(binding, packets, cnt);
        return;
    }

    // server is timewaiting send terminate packet (Connection Close), RFC 9000 10.2
    if (server->isTimeWait) {
        if (server->terminatePacket != NULL && server->terminatePacketLen != 0 &&
            !EAT_BindingSendTerminatePacket(binding, server->terminatePacket, server->terminatePacketLen)) {
            // send terminate failed , send RST
            EAT_BindingProcessStatelessOperation(binding, EAT_OPER_TYPE_STATELESS_RESET, NULL);
        }
        EAT_BindingReleasePackets(binding, packets, cnt);
        return;
    }

    uint32_t ret = listenerBinding->serverHandler.receivePackets(server->eat, packets, cnt);
    if (ret < cnt) {
        EAT_BindingReleasePackets(binding, &packets[ret], cnt - ret);
    }
}

uint8_t *GetHeadCid(const EAT_Packet *packet, EAT_HeadVersion hdVersion)
{
    uint8_t *cid = NULL;
    switch (hdVersion) {
        case EAT_HEAD_VERSION_IETF_V1: {
            EAT_PacketHeader *header = (EAT_PacketHeader *)(void *)packet->buffer;
            if (header->isLong) {
                cid = (uint8_t *)(&header->longHeader + 1);
            } else {
                cid = (uint8_t *)(&header->shortHeader + 1);
            }
            break;
        }
        case EAT_HEAD_VERSION_V1: {
            EAT_TPPacketHeader *header = (EAT_TPPacketHeader *)(void *)packet->buffer;
            cid = (uint8_t *)(&header->dstCid[0]);
            break;
        }
        case EAT_HEAD_VERSION_MAX:
        default:
            break;
    }
    return cid;
}

static void EAT_ServerTimeWaitExpire(void *arg, uint64_t now)
{
    EatServer *server = (EatServer *)arg;
    if (server == NULL) {
        return;
    }

    if ((void *)server != EAT_BindingRemoveCid(server->listenerBinding, server->cid, server->cidLength)) {
        EAT_LOG_FATAL("Hashmap remove not the same server or server not in hashmap.");
    }
    HlistDelNode(&server->node);
    EAT_DestroyEatServer(server);
    server = NULL;
}

void *EAT_BindingSetServerTimewait(
    EAT_Binding *binding, const uint8_t *cid, size_t cidLen, uint8_t *terminatePacket, uint16_t terminatePacketLen)
{
    if (cid == NULL || binding == NULL) {
        return NULL;
    }
    EatServer *server = NULL;
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    EAT_HashMap *map = &EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding)->eatMap;
    EAT_Vector key = {cidLen, (void *)cid};
    if ((server = EAT_HashMapFind(map, key)) == NULL) {
        EAT_LOG_WARN("cid find failed");
        EAT_LOG_HEX(EAT_LOG_LVL_DETAIL, cid, (uint32_t)cidLen);
        return NULL;
    }
    void *eat = server->eat;
    server->isTimeWait = true;
    server->eat = NULL;
    if (terminatePacket != NULL && terminatePacketLen > 0) {
        server->terminatePacket = terminatePacket;
        server->terminatePacketLen = terminatePacketLen;
    }
    if (server->timeWaitTimeMs > 0) {
        server->isTimeWait = true;
        HlistAddTail(&listenerBinding->timeWaitList, &server->node);
        uint64_t expirationTime = server->timeWaitTimeMs * 1000 + EAT_CurrentTimeUs64();
        server->alm =
            EAT_TimerSetAlarm(&listenerBinding->timeWaitTimer, expirationTime, server, EAT_ServerTimeWaitExpire);
    } else {
        if (binding->enableOutOfBand) {
            return eat;
        }
        if ((void *)server != EAT_BindingRemoveCid(binding, cid, cidLen)) {
            EAT_LOG_FATAL("Hashmap remove not the same server or server not in hashmap.");
        }
        free(server);
        server = NULL;
    }
    return eat;
}

void *EAT_BindingRemoveCid(EAT_Binding *binding, const uint8_t *cid, size_t cidLen)
{
    if (cid == NULL) {
        EAT_LOG_WARN("removing empty cid");
        return NULL;
    }
    EatServer *server = NULL;
    EAT_HashMap *map = &EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding)->eatMap;
    EAT_Vector key = {cidLen, (void *)cid};
    server = EAT_HashMapFind(map, key);
    if (server != NULL) {
        EAT *eat = (EAT *)server->eat;
        if (binding->enableOutOfBand && eat != NULL && eat->enableOutOfBand) {
            return server;
        }
    }

    if ((server = EAT_HashMapRemove(map, key)) == NULL) {
        EAT_LOG_ERR("cid remove failed");
        EAT_LOG_HEX(EAT_LOG_LVL_DETAIL, cid, (uint32_t)cidLen);
        return NULL;
    }

    return server;
}

uint32_t EAT_BindingGetActiveServerNum(EAT_Binding *binding)
{
    if (binding == NULL) {
        return 0;
    }
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    if (listenerBinding->timeWaitList.size > listenerBinding->eatMap.entryList.size) {
        EAT_LOG_ERR("listener binding timewait servers more than all servers");
        return 0;
    }
    return listenerBinding->eatMap.entryList.size - listenerBinding->timeWaitList.size;
}

uint64_t EAT_ListenerBindingNextProcessTime(EAT_Binding *binding)
{
    if (binding == NULL) {
        return UINT64_MAX;
    }
    EAT_ListenerBinding *listenerBinding = EAT_CONTAINER_OF(binding, EAT_ListenerBinding, binding);
    return listenerBinding->timeWaitTimer.nextExpirationTime;
}
