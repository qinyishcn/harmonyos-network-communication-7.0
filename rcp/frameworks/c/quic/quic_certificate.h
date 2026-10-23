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

#ifndef REMOTE_COMMUNICATION_QUIC_CERTIFICATE_H
#define REMOTE_COMMUNICATION_QUIC_CERTIFICATE_H

#include "quic_eat_setopt.h"
#include "openssl/ssl.h"

inline const char *const QUIC_SYSTEM_CA_CERT_PATH = "/etc/security/certificates";
inline constexpr uint32_t QUIC_UID_TRANSFORM_DIVISOR = 200000;
inline constexpr const char *QUIC_BASE_PATH = "/data/certificates/user_cacerts/";
inline constexpr const char *QUIC_USER_CERT_ROOT_PATH = "/data/certificates/user_cacerts/0/";

bool ConvertCertificateChain(const CertificateChain *certChain, uint32_t certChainCnt, const unsigned char ***certs,
                             size_t **certLens);

typedef enum CertVerifyResult {
    CERT_VERIFY_SUCCESS = 0,
    CERT_VERIFY_FAILED,
    CERT_VERIFY_SKIP
} CertVerifyResult;

CertVerifyResult PerformCertificateVerification(QuicConnectionContext *conn, const unsigned char *const *certs,
                                                const size_t *certLens, size_t certsCount);

void FreeConvertedCertificateChain(const unsigned char **certs, size_t *certLens);
X509_STORE *CreateX509Store(QuicConnectionContext *conn);
X509 *ParseEndEntityCert(const unsigned char *data, size_t dataLen);
STACK_OF(X509) *ParseIntermediateCerts(const unsigned char *const *certs, const size_t *certLens, size_t certsCount);
int VerifyCertificateChain(X509_STORE *store, X509 *endEntityCert, STACK_OF(X509) * extraCerts);
void LoadDefaultCertificate(X509_STORE *store);
#endif // REMOTE_COMMUNICATION_QUIC_CERTIFICATE_H
