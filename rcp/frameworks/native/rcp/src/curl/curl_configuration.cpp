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

#include <sstream>

#include "rcp/curl/curl_configuration.h"

namespace OHOS::NetStackExt::Rcp {
std::string GetCurlStylePublicKey(const std::vector<CertificatePinning> &certificatePinning)
{
    std::stringstream builder;
    for (const auto &p : certificatePinning) {
        builder << "sha256//" << p.publicKeyHash << ';';
    }
    auto s = builder.str();
    if (!s.empty()) {
        s.pop_back();
    }
    return s;
}

SocketPurpose ConvertCurlSocketPurpose(curlsocktype purpose)
{
    switch (purpose) {
        case CURLSOCKTYPE_IPCXN:
            return SocketPurpose::FOR_IP_CONNECTION;
        case CURLSOCKTYPE_ACCEPT:
            return SocketPurpose::FOR_ACCEPT;
        case CURLSOCKTYPE_LAST:
            return SocketPurpose::LAST;
        default:
            break;
    }
    return SocketPurpose::LAST;
}
} // namespace OHOS::NetStackExt::Rcp
