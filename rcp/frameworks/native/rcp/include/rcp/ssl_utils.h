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

#ifndef REMOTE_COMMUNICATION_SSL_UTILS_H
#define REMOTE_COMMUNICATION_SSL_UTILS_H

#include <string>
#include <vector>

#include "openssl/ssl.h"
#ifdef USE_OPENHITLS
#include "hitls_pki_types.h"
#include "hitls_pki_x509.h"
#include "bsl_list.h"
#include "bsl_sal.h"
#include "hitls_type.h"
#include "hitls_cert_type.h"
#include "hitls_config.h"
#endif

namespace OHOS::NetStackExt::Rcp {
std::vector<std::string> GetRemotePartyCertificates(X509_STORE_CTX *ctx);
bool CheckStore(X509_STORE *storeToCheck, const char *certificateSubject, const char *certificateSerialNumber);
std::string ConvertTlsVersionToString(long version);
#ifdef USE_OPENHITLS
std::vector<std::string> GetRemotePartyHITLSCertificates(HITLS_CERT_StoreCtx *ctx);
#endif
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_SSL_UTILS_H
