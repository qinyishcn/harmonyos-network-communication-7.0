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

#ifndef URPC_TCP_ADAPTER_H
#define URPC_TCP_ADAPTER_H

#include "dcp_rpc_data_type.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t UrpcTcpNotifyModemInfo(UrpcModemInfo *info);
int32_t UrpcTcpNotifySysNetInfo(SysNetInfo *info);
void UrpcTcpRegisterNetstatCallback(UrpcNotifyNetstatInfo notifyCallback, void *arg);
void UrpcTcpUnRegisterNetstatCallback(void);
int32_t UrpcTcpConnect(UrpcAdapterInfo *info, TransCallback callback);
int32_t UrpcTcpTpConnect(int32_t sessionId, const char *cellularIp);
bool UrpcTcpIsMultiConnection(void);
int32_t UrpcTcpListen(UrpcAdapterInfo *info, TransCallback callback);
int32_t UrpcTcpSend(UrpcAdapterSendInfo *info);
int32_t UrpcTcpClose(int32_t clientId);
void UrpcTcpDestroy(void);
void UrpcTcpTlsSwitch(int32_t value);


#ifdef __cplusplus
}
#endif

#endif /* URPC_TCP_ADAPTER_H */