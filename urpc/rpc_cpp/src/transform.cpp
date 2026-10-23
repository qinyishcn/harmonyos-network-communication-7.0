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

#include "urpc.h"
#include "dcp_rpc_data.h"
#include "nstackx_error.h"
#include "nstackx_log.h"

#define TAG "NSTACKX_URPC_TRANSFORM"

namespace Transform {
void UrpcRegisterServiceInfoTransform(UrpcFunctionInfo *funcInfo, uint32_t num)
{
    UrpcRegisterServiceInfo(funcInfo, num);
}

int32_t UrpcNotifyModemInfoTransform(UrpcModemInfo *info)
{
    return UrpcNotifyModemInfo(info);
}
}

void UrpcTransform::UrpcRegisterServiceInfo(UrpcFunctionInfo *funcInfo, uint32_t num)
{
    if (funcInfo == nullptr) {
        return;
    }
    return Transform::UrpcRegisterServiceInfoTransform(funcInfo, num);
}

int32_t UrpcTransform::UrpcNotifyModemInfo(UrpcModemInfo *info)
{
    if (info == nullptr) {
        return NSTACKX_EFAILED;
    }
    return Transform::UrpcNotifyModemInfoTransform(info);
}
