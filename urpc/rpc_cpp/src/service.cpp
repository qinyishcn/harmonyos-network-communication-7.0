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

#include <algorithm>
#include <cstring>
#include "urpc.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"

constexpr char TAG[] = "NSTACKX_URPC_SERVICE";
namespace Urpc {
    void Service::AddMethod(ServiceMethod &method)
    {
        m_methodList.emplace_back(method);
    }

    int32_t Service::RegisterService()
    {
        for (ServiceMethod method : m_methodList) {
            DComputeServiceInfo info = {
                .name = method.funcName.c_str(),
                .arg = method.arg,
                .func = method.func,
            };
            if (DComputeRegisterHandler(&info) != 0) {
                LOGE(TAG, "server register failed");
                return NSTACKX_EFAILED;
            }
        }
        LOGI(TAG, "server register success");
        return NSTACKX_EOK;
    }
}