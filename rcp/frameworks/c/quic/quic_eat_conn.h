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

#ifndef REMOTE_COMMUNICATION_QUIC_EAT_CONN_H
#define REMOTE_COMMUNICATION_QUIC_EAT_CONN_H

#include "eat.h"
#include "quic_eat_setopt.h"

void StartConnectTimer(QuicConnectionContext *conn);
void EndConnectTimer(QuicConnectionContext *conn);
void SetupConnectedCallback(EAT_ApiEventHandler &eventHandler);
void SetupErrorCallback(EAT_ApiEventHandler &eventHandler);
void SetupClosedCallback(EAT_ApiEventHandler &eventHandler);
void SetupStreamCreatedCallback(EAT_ApiEventHandler &eventHandler);
void SetupCertificateVerifyCallback(EAT_ApiEventHandler &eventHandler);
void SetupNewSessionCallback(EAT_ApiEventHandler &eventHandler);
void SetupStreamEventCallback(EAT_ApiEventHandler &eventHandler);
void SetupReceiveStreamDataCallback(EAT_ApiEventHandler &eventHandler);
void SetupEventHandlers(EAT_ApiEventHandler &eventHandler, void *conn);

Rcp_QuicErrorCode GetEatResources(EAT_IoOps **ioOps, EAT_Worker **worker, QuicConnectionContext *ctx);
Rcp_QuicErrorCode InitializeEatConnection(QuicConnectionContext *ctx, Rcp_QuicConnHandle *handle,
                                          const EAT_ApiEventHandler &eventHandler);

EAT_ErrorCode VerifyCertificateWithCallback(QuicConnectionContext *ctx, Rcp_QuicConnHandle *handle,
                                            const unsigned char **certs, size_t *certLens, uint32_t certChainCnt);
EAT_ErrorCode VerifyCertificateWithCustomCert(QuicConnectionContext *ctx, const unsigned char **certs,
                                              size_t *certLens, uint32_t certChainCnt);
EAT_ErrorCode VerifyCertificateWithSystemDefault(QuicConnectionContext *ctx, const unsigned char **certs,
                                                 size_t *certLens, uint32_t certChainCnt);
#endif // REMOTE_COMMUNICATION_QUIC_EAT_CONN_H
