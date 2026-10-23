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

#include <cstring>

#include "rcp/ssl_utils.h"

namespace OHOS::NetStackExt::Rcp {
static std::string X509_to_PEM(X509 *cert)
{
    BIO *bio = BIO_new(BIO_s_mem());
    if (!bio) {
        return {};
    }
    if (!PEM_write_bio_X509(bio, cert)) {
        BIO_free(bio);
        return {};
    }

    char *data = nullptr;
    auto pemStringLength = BIO_get_mem_data(bio, &data);
    if (!data) {
        BIO_free(bio);
        return {};
    }
    std::string certificateInPEM(data, pemStringLength);
    BIO_free(bio);
    return certificateInPEM;
}

std::vector<std::string> GetRemotePartyCertificates(X509_STORE_CTX *ctx)
{
    if (!ctx) {
        return {};
    }
    auto ssl = reinterpret_cast<SSL *>(X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx()));
    if (!ssl) {
        return {};
    }
    auto certificatesStack = SSL_get_peer_cert_chain(ssl);
    if (!certificatesStack) {
        return {};
    }
    auto numCertificates = sk_X509_num(certificatesStack);
    std::vector<std::string> remoteCertificates;
    for (decltype(numCertificates) i = 0; i < numCertificates; ++i) {
        auto cert = sk_X509_value(certificatesStack, i);
        auto certificateInPEM = X509_to_PEM(cert);
        if (!certificateInPEM.empty()) {
            remoteCertificates.emplace_back(certificateInPEM);
        }
    }
    return remoteCertificates;
}

static constexpr const size_t SUBJECT_NAME_LENGTH = 256;

bool CheckStore(X509_STORE *storeToCheck, const char *certificateSubject, const char *certificateSerialNumber)
{
    if (storeToCheck == nullptr) {
        return false;
    }

    auto objects = X509_STORE_get0_objects(storeToCheck);
    auto numObjects = sk_X509_OBJECT_num(objects);
    if (numObjects != 1) { // We should only have one certificate
        return false;
    }

    auto cert = X509_OBJECT_get0_X509(sk_X509_OBJECT_value(objects, 0));
    if (cert == nullptr) {
        return false;
    }

    char subjectNameBuf[SUBJECT_NAME_LENGTH] = {};
    auto s = X509_NAME_oneline(X509_get_subject_name(cert), subjectNameBuf, sizeof(subjectNameBuf));
    if (!s || strcmp(s, certificateSubject) != 0) {
        return false;
    }

    bool isItOur = false;
    auto bignum = ASN1_INTEGER_to_BN(X509_get0_serialNumber(cert), nullptr);
    if (bignum) {
        BIGNUM *myBigNum = nullptr;
        BN_hex2bn(&myBigNum, certificateSerialNumber);
        if (!myBigNum) {
            BN_free(bignum);
            return false;
        }
        isItOur = BN_cmp(myBigNum, bignum) == 0;
        BN_free(myBigNum);
        BN_free(bignum);
    }

    return isItOur;
}

#ifdef USE_OPENHITLS
std::vector<std::string> GetRemotePartyHITLSCertificates(HITLS_CERT_StoreCtx *ctx)
{
    if (!ctx) {
        return {};
    }
    HITLS_X509_List *certList = nullptr;
    int32_t ret =
        HITLS_X509_StoreCtxCtrl(reinterpret_cast<HITLS_X509_StoreCtx *>(ctx), HITLS_X509_STORECTX_GET_PEER_CERT_CHAIN,
        &certList, sizeof(HITLS_X509_List *));
    if (ret != 0 || !certList) {
        return {};
    }
    std::vector<std::string> remoteCertificates;
    auto tempCert = reinterpret_cast<HITLS_X509_Cert *>(BSL_LIST_GET_FIRST(certList));
    while (tempCert != nullptr) {
        BSL_Buffer buffer{};
        auto res = HITLS_X509_CertGenBuff(BSL_FORMAT_PEM, tempCert, &buffer);
        if (res != 0 || buffer.data == nullptr || buffer.dataLen == 0) {
            continue;
        }
        remoteCertificates.emplace_back(std::string(reinterpret_cast<const char *>(buffer.data), buffer.dataLen));
        BSL_SAL_FREE(buffer.data);
        tempCert = reinterpret_cast<HITLS_X509_Cert *>(BSL_LIST_GET_NEXT(certList));
    }
    return remoteCertificates;
}
#endif
std::string ConvertTlsVersionToString(long version)
{
    switch (version) {
        case SSL3_VERSION:
            return "SSL3";
        case TLS1_VERSION:
            return "TLS1";
        case TLS1_1_VERSION:
            return "TLS1.1";
        case TLS1_2_VERSION:
            return "TLS1.2";
        case TLS1_3_VERSION:
            return "TLS1.3";
        case DTLS1_VERSION:
            return "DTLS1";
        case DTLS1_2_VERSION:
            return "DTLS1.2";
        default:
            break;
    }
    return {};
}
} // namespace OHOS::NetStackExt::Rcp