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

#include <unistd.h>
#include <sys/types.h>

#include "quic_certificate.h"
#include "quic_log.h"
#include "network_security_config.h"

static constexpr uint32_t MAX_CERT_CHAIN_COUNT = 8;

void FreeConvertedCertificateChain(const unsigned char **certs, size_t *certLens)
{
    free(certs);
    free(certLens);
}

bool ConvertCertificateChain(const CertificateChain *certChain, uint32_t certChainCnt, const unsigned char ***certs,
                             size_t **certLens)
{
    *certs = nullptr;
    *certLens = nullptr;

    if (certChainCnt == 0) {
        return true;
    }
    if (certChainCnt > MAX_CERT_CHAIN_COUNT) {
        QUIC_LOGE("ConvertCertificateChain: certificate chain count exceeds limit");
        return false;
    }

    *certs = static_cast<const unsigned char **>(malloc(sizeof(unsigned char *) * certChainCnt));
    *certLens = static_cast<size_t *>(malloc(sizeof(size_t) * certChainCnt));

    if (*certs == nullptr || *certLens == nullptr) {
        QUIC_LOGE("ConvertCertificateChain: Failed to allocate memory");
        if (*certs) {
            free(*certs);
        }
        if (*certLens) {
            free(*certLens);
        }
        *certs = nullptr;
        *certLens = nullptr;
        return false;
    }

    for (uint32_t i = 0; i < certChainCnt; i++) {
        (*certs)[i] = certChain[i].certificate;
        (*certLens)[i] = certChain[i].certificateLen;
    }

    return true;
}

void LoadDefaultCertificate(X509_STORE *store)
{
    QUIC_LOGD("Using system default CA certificates (no custom certificate set)");
    if (X509_STORE_load_locations(store, nullptr, QUIC_SYSTEM_CA_CERT_PATH) != 1) {
        QUIC_LOGE("Loaded system default CA certificates failed");
    }
    if (OHOS::NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUser0Ca()) {
        if (access(QUIC_USER_CERT_ROOT_PATH, F_OK) == 0) {
            X509_STORE_load_locations(store, nullptr, QUIC_USER_CERT_ROOT_PATH);
        }
    }
    if (OHOS::NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUserCa()) {
        const std::string userCertPath = QUIC_BASE_PATH + std::to_string(getuid() / QUIC_UID_TRANSFORM_DIVISOR);
        if (access(userCertPath.c_str(), F_OK) == 0) {
            X509_STORE_load_locations(store, nullptr, userCertPath.c_str());
        }
    }
}

X509_STORE *CreateX509Store(QuicConnectionContext *conn)
{
    X509_STORE *store = X509_STORE_new();
    if (store == nullptr) {
        QUIC_LOGE("Failed to create X509_STORE");
        return nullptr;
    }

    bool hasCustomCert = false;
    if (!conn->certAuthorityContent.empty()) {
        int certLength = static_cast<int>(conn->certAuthorityContent.length());
        BIO *bio = BIO_new_mem_buf(conn->certAuthorityContent.c_str(), certLength);
        if (bio != nullptr) {
            X509 *x509 = PEM_read_bio_X509(bio, nullptr, nullptr, nullptr);
            if (x509 != nullptr) {
                X509_STORE_add_cert(store, x509);
                X509_free(x509);
                hasCustomCert = true;
                QUIC_LOGI("Loaded custom CA certificate from content");
            }
            BIO_free(bio);
        }
    }
    if (!hasCustomCert) {
        LoadDefaultCertificate(store);
    }

    return store;
}

X509 *ParseEndEntityCert(const unsigned char *data, size_t dataLen)
{
    X509 *endEntityCert = d2i_X509(nullptr, &data, static_cast<long>(dataLen));
    if (endEntityCert == nullptr) {
        QUIC_LOGE("Failed to parse end-entity certificate");
    }
    return endEntityCert;
}

STACK_OF(X509) *ParseIntermediateCerts(const unsigned char *const *certs, const size_t *certLens, size_t certsCount)
{
    STACK_OF(X509) *extraCerts = sk_X509_new_null();
    if (extraCerts == nullptr) {
        return nullptr;
    }

    if (certsCount > 1) {
        for (size_t i = 1; i < certsCount; i++) {
            const unsigned char *certData = certs[i];
            X509 *cert = d2i_X509(nullptr, &certData, static_cast<long>(certLens[i]));
            if (cert != nullptr) {
                sk_X509_push(extraCerts, cert);
            }
        }
    }
    return extraCerts;
}

int VerifyCertificateChain(X509_STORE *store, X509 *endEntityCert, STACK_OF(X509) *extraCerts)
{
    X509_STORE_CTX *storeCtx = X509_STORE_CTX_new();
    if (storeCtx == nullptr) {
        QUIC_LOGE("Failed to create X509_STORE_CTX");
        return 0;
    }
    if (X509_STORE_CTX_init(storeCtx, store, endEntityCert, nullptr) != 1) {
        QUIC_LOGE("Failed to initialize X509_STORE_CTX");
        X509_STORE_CTX_free(storeCtx);
        return 0;
    }
    if (extraCerts != nullptr) {
        X509_STORE_CTX_set_chain(storeCtx, extraCerts);
    }
    int verifyResult = X509_verify_cert(storeCtx);
    if (verifyResult != 1) {
        int err = X509_STORE_CTX_get_error(storeCtx);
        QUIC_LOGE("Certificate verification failed: %s", X509_verify_cert_error_string(err));
    }
    X509_STORE_CTX_free(storeCtx);
    return verifyResult;
}

CertVerifyResult PerformCertificateVerification(QuicConnectionContext *conn, const unsigned char *const *certs,
                                                const size_t *certLens, size_t certsCount)
{
    if (conn == nullptr || certs == nullptr || certLens == nullptr) {
        QUIC_LOGE("Invalid parameters for certificate verification");
        return CERT_VERIFY_FAILED;
    }

    QUIC_LOGI("Start certificate verification, cert count: %zu", certsCount);
    if (certsCount == 0) {
        QUIC_LOGE("Certificate chain is empty");
        return CERT_VERIFY_FAILED;
    }
    X509_STORE *store = CreateX509Store(conn);
    if (store == nullptr) {
        return CERT_VERIFY_FAILED;
    }
    X509 *endEntityCert = ParseEndEntityCert(certs[0], certLens[0]);
    if (endEntityCert == nullptr) {
        X509_STORE_free(store);
        return CERT_VERIFY_FAILED;
    }
    STACK_OF(X509) *extraCerts = ParseIntermediateCerts(certs, certLens, certsCount);
    int verifyResult = VerifyCertificateChain(store, endEntityCert, extraCerts);
    if (extraCerts != nullptr) {
        sk_X509_pop_free(extraCerts, X509_free);
    }
    X509_free(endEntityCert);
    X509_STORE_free(store);
    return (verifyResult == 1) ? CERT_VERIFY_SUCCESS : CERT_VERIFY_FAILED;
}