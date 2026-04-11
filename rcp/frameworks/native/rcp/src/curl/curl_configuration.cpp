/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
