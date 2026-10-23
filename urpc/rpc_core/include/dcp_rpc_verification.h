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

#ifndef DCP_RPC_VERIFICATION_H
#define DCP_RPC_VERIFICATION_H

#include <stdint.h>
#include "dcp_rpc_data.h"

#define NSTACK_DOMAIN_LEN_MAX 1024
#define NSTACK_FILEPATH_LEN_MAX 4096

int32_t UrpcInitProofInfo(UrpcProofInfo *proofInfo);
UrpcProofInfo *UrpcGetProofInfo(void);
void UrpcDeinitProofInfo(void);
bool UrpcOnProofVerify(UrpcProofVerify *proofVerify);
#endif
