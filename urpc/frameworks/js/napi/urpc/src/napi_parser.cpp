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

#include "napi_parser.h"
#include "napi_utils.h"

#include <cerrno>
#include <unistd.h>

namespace OHOS::NetStackExt::Urpc {
namespace {
int32_t g_caPathAccessErrno = 0;

void ResolveTlsSwitchFromCaPath(urpc_config &urpcConfig)
{
    g_caPathAccessErrno = 0;
    const std::string &caPath = urpcConfig.connection.certificatePath;
    if (caPath.empty()) {
        urpcConfig.tlsSwitch = false;
        return;
    }
    if (access(caPath.c_str(), R_OK) == 0) {
        urpcConfig.tlsSwitch = true;
        return;
    }
    g_caPathAccessErrno = errno;
    urpcConfig.tlsSwitch = false;
}
} // namespace

int32_t GetUrpcCaPathAccessErrno()
{
    return g_caPathAccessErrno;
}

uint32_t urpc_configNapiParser::Parse(napi_env env, napi_value arg)
{
    if (NapiUtils::GetValueType(env, arg) == napi_undefined) {
        return 0;
    }
    auto &urpcConfig = cppObject;
    urpcConfig.tlsSwitch = false;
    auto modeNapi = NapiUtils::GetNamedProperty(env, arg, "mode");
    if ((NapiUtils::GetValueType(env, modeNapi) == napi_string)) {
        auto mode = NapiUtils::GetStringFromValueUtf8(env, modeNapi);
        if (mode == "client") {
            urpcConfig.mode = URPC_MODE_CLIENT;
        }
    }

    auto connectConfig = NapiUtils::GetNamedProperty(env, arg, "connect");
    auto ipAndPort = NapiUtils::GetNamedProperty(env, connectConfig, "node");
    urpcConfig.connection.ip = NapiUtils::GetStringPropertyUtf8(env, ipAndPort, "ip");
    urpcConfig.connection.port = static_cast<uint16_t>(NapiUtils::GetInt32Property(env, ipAndPort, "port"));
    auto protocolNapi = NapiUtils::GetNamedProperty(env, connectConfig, "protocol");
    if (NapiUtils::GetValueType(env, protocolNapi) == napi_string) {
        auto protocol = NapiUtils::GetStringFromValueUtf8(env, protocolNapi);
        if (protocol == "eat") {
            urpcConfig.connection.proto = URPC_PROTOCOL_EAT;
        }
    }
    auto flagNapi = NapiUtils::GetNamedProperty(env, connectConfig, "flags");
    if (NapiUtils::GetValueType(env, flagNapi) == napi_number) {
        auto flag = NapiUtils::GetInt32FromValue(env, flagNapi);
        urpcConfig.connection.certificateFlags = flag;
    }
    auto hostNapi = NapiUtils::GetNamedProperty(env, connectConfig, "host");
    if (NapiUtils::GetValueType(env, hostNapi) == napi_string) {
        urpcConfig.connection.hostName = NapiUtils::GetStringFromValueUtf8(env, hostNapi);
    }
    auto caPathNapi = NapiUtils::GetNamedProperty(env, connectConfig, "caPath");
    if (NapiUtils::GetValueType(env, caPathNapi) == napi_string) {
        urpcConfig.connection.certificatePath = NapiUtils::GetStringFromValueUtf8(env, caPathNapi);
    }

    ResolveTlsSwitchFromCaPath(urpcConfig);

    return 0;
}
} // namespace OHOS::NetStackExt::Urpc
