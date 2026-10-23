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

#ifndef EAT_BINDING_H
#define EAT_BINDING_H

#include <openssl/ssl.h>
#include "packet.h"
#include "hash_map.h"
#include "timer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EAT_Route EAT_Route;
typedef struct EAT_IoHandler EAT_IoHandler;
typedef struct EAT_Connection EAT_Connection;
typedef union EAT_Addr EAT_Addr;
typedef struct EAT_ReceivedPacket EAT_ReceivedPacket;

typedef enum EAT_StatelessOperation { EAT_OPER_TYPE_STATELESS_RESET, EAT_OPER_TYPE_RETRY } EAT_StatelessOperation;

typedef struct EAT_ServerHandler {
    EAT *(*create)(EAT *listener, EAT_Route *route, const uint8_t *dcid, uint8_t len);
    void (*destroy)(EAT *eat);
    EAT_ErrorCode (*accept)(EAT *eat, EAT_Route *route);
    uint32_t (*receivePackets)(EAT *eat, EAT_Packet *packets[], uint32_t count);
    EAT *listener;
} EAT_ServerHandler;

typedef struct EAT_BindingConfig {
    EAT_IoHandler *ioHandler;
    const EAT_ServerHandler *serverHandler;
    uint16_t mtu;
} EAT_BindingConfig;

struct EAT_Binding {
    EAT_IoHandler *ioHandler;
    EAT_Role role;
    EAT_Binding *parent;
    const uint8_t *originCid;
    uint8_t originCidLen;
    uint64_t roundStartTime;
    uint16_t mtu;
    bool enableOutOfBand;
    bool disableEncrypt;
};

typedef struct EAT_ListenerSslCtx {
    SSL_CTX *sslCtx;
    bool initialized;
} EAT_ListenerSslCtx;

typedef struct EAT_ListenerBinding {
    EAT_Binding binding;
    EAT_ServerHandler serverHandler;
    EAT_HashMap eatMap;
    EAT_ListenerSslCtx listenerSslCtx;
    EAT_Timer timeWaitTimer;
    Hlist timeWaitList;
    bool stopAccept;
} EAT_ListenerBinding;

typedef struct EAT_StatelessContext {
    EAT_Binding *binding;
    bool hasBindingRef;
} EAT_StatelessContext;

typedef struct EatServer {
    void *eat;
    EAT_Binding *listenerBinding;
    bool isTimeWait;
    uint32_t timeWaitTimeMs;
    uint8_t *cid;
    uint16_t cidLength;
    uint8_t *terminatePacket;
    uint16_t terminatePacketLen;
    EAT_TimerAlarm *alm;
    HlistNode node;
} EatServer;

EAT_Binding *EAT_BindingCreate(EAT_Role role);

EAT_ErrorCode EAT_BindingInitialize(EAT_Binding *binding, EAT_BindingConfig *config);

EAT_ErrorCode EAT_BindingDestroy(EAT_Binding *binding);

void EAT_BindingProcessStatelessOperation(
    EAT_Binding *binding, EAT_StatelessOperation operationType, EAT_Packet *recvPacketList);

void EAT_BindingReleaseStatelessOperation(EAT_StatelessContext *context, bool hasReturnDatagram);

void EAT_BindingReceive(EAT *eat, EAT_Packet *packets[], uint32_t cnt);
void *EAT_BindingRemoveCid(EAT_Binding *binding, const uint8_t *cid, size_t cidLen);

void *EAT_BindingSetServerTimewait(
    EAT_Binding *binding, const uint8_t *cid, size_t cidLen, uint8_t *terminatePacket, uint16_t terminatePacketLen);

uint32_t EAT_BindingGetActiveServerNum(EAT_Binding *binding);

uint8_t *GetHeadCid(const EAT_Packet *packet, EAT_HeadVersion hdVersion);

static inline void EAT_ListenerBindingStopAccept(EAT_ListenerBinding *binding)
{
    if (binding) {
        binding->stopAccept = true;
    }
}

bool EAT_BindingSendTerminatePacket(EAT_Binding *binding, uint8_t *terminatePacket, uint16_t terminatePacketLen);

uint64_t EAT_ListenerBindingNextProcessTime(EAT_Binding *binding);

static inline EAT_ErrorCode EAT_BindingAllocData(EAT_Binding *binding, EAT_Buffer **pBuffer)
{
    if (binding->ioHandler == NULL || binding->ioHandler->allocBuffer == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    EAT_Buffer *buffer = binding->ioHandler->allocBuffer(binding->ioHandler->io, binding->mtu);
    if (buffer == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    *pBuffer = buffer;
    return EAT_ERROR_CODE_SUCCESS;
}

static inline void EAT_BindingFreeBuffer(EAT_Binding *binding, EAT_Buffer *buffer)
{
    if (binding->ioHandler == NULL || binding->ioHandler->freeBuffer == NULL) {
        return;
    }
    binding->ioHandler->freeBuffer(binding->ioHandler->io, buffer);
}

static inline void EAT_BindingFreeReceivedPacket(EAT_Binding *binding, EAT_Packet *packet)
{
    if (binding->ioHandler == NULL || binding->ioHandler->freeReceivedPacket == NULL) {
        return;
    }
    binding->ioHandler->freeReceivedPacket(binding->ioHandler->io, packet);
}

static inline EAT_ErrorCode EAT_BindingSend(EAT_Binding *binding, EAT_Buffer *buffer, EAT_Ecn ecn)
{
    if (buffer == NULL || binding->ioHandler == NULL || binding->ioHandler->ioSend == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    return binding->ioHandler->ioSend(binding->ioHandler->io, binding->ioHandler->route.remoteAddress, buffer, ecn);
}

static inline EAT_ErrorCode EAT_ListenerSend(EAT_Binding *binding, EAT_Buffer *buffer, EAT_Ecn ecn,
                                             const EAT_Addr *remoteAddress)
{
    if (buffer == NULL || binding->ioHandler == NULL || binding->ioHandler->ioSend == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    return binding->ioHandler->ioSend(binding->ioHandler->io, *remoteAddress, buffer, ecn);
}

// if pended or failed, store the failed data in io and return the corresponding error code
static inline EAT_ErrorCode EAT_BindingFlush(EAT_Binding *binding)
{
    if (binding->ioHandler == NULL || binding->ioHandler->ioFlush == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    return binding->ioHandler->ioFlush(binding->ioHandler->io);
}

#ifdef __cplusplus
}
#endif
#endif  // EAT_BINDING_H
