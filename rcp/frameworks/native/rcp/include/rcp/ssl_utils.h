/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_SSL_UTILS_H
#define REMOTE_COMMUNICATION_SSL_UTILS_H

#include <string>
#include <vector>

#include "openssl/ssl.h"

namespace OHOS::NetStackExt::Rcp {
std::vector<std::string> GetRemotePartyCertificates(X509_STORE_CTX *ctx);
bool CheckStore(X509_STORE *storeToCheck, const char *certificateSubject, const char *certificateSerialNumber);
std::string ConvertTlsVersionToString(long version);
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_SSL_UTILS_H
