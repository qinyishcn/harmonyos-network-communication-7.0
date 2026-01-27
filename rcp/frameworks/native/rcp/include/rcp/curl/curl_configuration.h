/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_CONFIGURATION_H
#define REMOTE_COMMUNICATION_CURL_CONFIGURATION_H

#include <string>
#include <vector>

#include "curl/curl.h"
#include "rcp/configuration.h"

namespace OHOS::NetStackExt::Rcp {
std::string GetCurlStylePublicKey(const std::vector<CertificatePinning> &certificatePinning);
SocketPurpose ConvertCurlSocketPurpose(curlsocktype purpose);
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_CURL_CONFIGURATION_H
