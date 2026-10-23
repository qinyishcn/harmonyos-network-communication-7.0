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

#include "dcp_rpc_verification.h"

#include "urpc_tcp_adapter.h"

#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_error.h"

#include "openssl/ssl.h"
#include "openssl/x509.h"
#include "openssl/x509v3.h"

#define TAG "NSTACKX_RPC_VERIFICATION"

static UrpcProofInfo g_urpcProofInfo;
static uint32_t g_proofInit = 0;

static int32_t UrpcSaveProofInfo(UrpcProofInfo *info)
{
    if (info == NULL || info->keyPath == NULL || info->certPath == NULL || info->host == NULL) {
        LOGE(TAG, "proof info is NULL");
        return NSTACKX_EOK;
    }

    if (info->hostLen > NSTACK_DOMAIN_LEN_MAX || info->certPathLen > NSTACK_FILEPATH_LEN_MAX ||
        info->keyPathLen > NSTACK_FILEPATH_LEN_MAX) {
        LOGE(TAG, "proof info is invalid %u %u %u", info->hostLen, info->certPathLen, info->keyPathLen);
        return NSTACKX_EFAILED;
    }

    g_urpcProofInfo.flags = info->flags;

    if (info->hostLen != 0) {
        if (memcpy_s(g_urpcProofInfo.host, NSTACK_DOMAIN_LEN_MAX, info->host, info->hostLen) != NSTACKX_EOK) {
            LOGE(TAG, "memcpy_s host failed");
            return NSTACKX_EFAILED;
        }
        g_urpcProofInfo.hostLen = info->hostLen;
    }

    if (info->certPathLen != 0) {
        if (memcpy_s(g_urpcProofInfo.certPath, NSTACK_FILEPATH_LEN_MAX, info->certPath, info->certPathLen) !=
            NSTACKX_EOK) {
            LOGE(TAG, "memcpy_s cert path failed");
            return NSTACKX_EFAILED;
        }
        g_urpcProofInfo.certPathLen = info->certPathLen;
    }

    if (info->keyPathLen != 0) {
        if (memcpy_s(g_urpcProofInfo.keyPath, NSTACK_FILEPATH_LEN_MAX, info->keyPath, info->keyPathLen) !=
            NSTACKX_EOK) {
            LOGE(TAG, "memcpy_s key path failed");
            return NSTACKX_EFAILED;
        }
        g_urpcProofInfo.keyPathLen = info->keyPathLen;
    }

    LOGI(TAG, "notify proof info success flag %u host len %u cert path len %u key path len %u", g_urpcProofInfo.flags,
        g_urpcProofInfo.hostLen, g_urpcProofInfo.certPathLen, g_urpcProofInfo.keyPathLen);

    return NSTACKX_EOK;
}

int32_t UrpcInitProofInfo(UrpcProofInfo *proofInfo)
{
    if (g_proofInit == 1) {
        LOGI(TAG, "proof has init");
        return NSTACKX_EOK;
    }

    if (memset_s(&g_urpcProofInfo, sizeof(g_urpcProofInfo), 0, sizeof(g_urpcProofInfo)) != 0) {
        return NSTACKX_EFAILED;
    }

    g_urpcProofInfo.host = calloc(1, NSTACK_DOMAIN_LEN_MAX);
    if (g_urpcProofInfo.host == NULL) {
        LOGE(TAG, "calloc host failed");
        return NSTACKX_EFAILED;
    }

    g_urpcProofInfo.certPath = calloc(1, NSTACK_FILEPATH_LEN_MAX);
    if (g_urpcProofInfo.certPath == NULL) {
        LOGE(TAG, "calloc cert path failed");
        free(g_urpcProofInfo.host);
        g_urpcProofInfo.host = NULL;
        return NSTACKX_EFAILED;
    }

    g_urpcProofInfo.keyPath = calloc(1, NSTACK_FILEPATH_LEN_MAX);
    if (g_urpcProofInfo.keyPath == NULL) {
        LOGE(TAG, "calloc key path failed");
        free(g_urpcProofInfo.host);
        g_urpcProofInfo.host = NULL;
        free(g_urpcProofInfo.certPath);
        g_urpcProofInfo.certPath = NULL;
        return NSTACKX_EFAILED;
    }

    if (UrpcSaveProofInfo(proofInfo) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    g_proofInit = 1;

    return NSTACKX_EOK;
}

UrpcProofInfo *UrpcGetProofInfo(void)
{
    if (g_proofInit == 0) {
        return NULL;
    }
    return &g_urpcProofInfo;
}

void UrpcDeinitProofInfo(void)
{
    if (g_urpcProofInfo.host != NULL) {
        free(g_urpcProofInfo.host);
        g_urpcProofInfo.host = NULL;
    }

    if (g_urpcProofInfo.certPath != NULL) {
        free(g_urpcProofInfo.certPath);
        g_urpcProofInfo.certPath = NULL;
    }

    if (g_urpcProofInfo.keyPath != NULL) {
        free(g_urpcProofInfo.keyPath);
        g_urpcProofInfo.keyPath = NULL;
    }

    g_proofInit = 0;
}

#ifdef BUILD_WITH_UNITRANS
static X509 *UrpcLoadCertfile(const char *certPath)
{
    char *fullPath = NULL;
    X509* cert = NULL;
    BIO* in = NULL;

    if (certPath == NULL) {
        LOGI(TAG, "cert path is NULL");
        return NULL;
    }

    fullPath = realpath(certPath, NULL);
    if (fullPath == NULL) {
        LOGE(TAG, "cert path failed");
        return NULL;
    }

    in = BIO_new_file(fullPath, "r");
    if (in == NULL) {
        LOGI(TAG, "open cert path failed");
        free(fullPath);
        fullPath = NULL;
        return NULL;
    }

    free(fullPath);
    fullPath = NULL;

    cert = PEM_read_bio_X509(in, NULL, NULL, NULL);
    if (cert == NULL) {
        LOGI(TAG, "read bio failed");
        (void)BIO_free(in);
        return NULL;
    }

    (void)BIO_free(in);

    return cert;
}

static void UrpcFreeCertStack(STACK_OF(X509)* certStack)
{
    uint32_t index;
    X509 *cert = NULL;
    uint32_t num = (uint32_t)sk_X509_num(certStack);
    LOGI(TAG, "free statck num %u", num);
    for (index = 0; index < num; index++) {
        cert = sk_X509_value(certStack, index);
        X509_free(cert);
    }

    sk_X509_free(certStack);
}
#endif

bool UrpcOnProofVerify(UrpcProofVerify *proofVerify)
{
#ifdef BUILD_WITH_UNITRANS
    const uint8_t* certData = NULL;
    bool host = false;
    char *domain = NULL;
    int ret;

    LOGI(TAG, "OnProofVerify flags 0x%x", g_urpcProofInfo.flags);

    if (g_urpcProofInfo.flags == 0) {
        return true;
    }

    if (proofVerify == NULL || proofVerify->certChains == NULL) {
        LOGE(TAG, "proof info is NULL");
        return false;
    }

    domain = calloc(1, NSTACK_DOMAIN_LEN_MAX);
    if (domain == NULL) {
        LOGE(TAG, "domain is NULL");
        return false;
    }

    LOGI(TAG, "OnProofVerify certChainSize %llu", proofVerify->certChainSize);

    STACK_OF(X509)* certStack = sk_X509_new_null();

    for (uint32_t i = 0; i < proofVerify->certChainSize; i++) {
        if (memset_s(domain, NSTACK_DOMAIN_LEN_MAX, 0, NSTACK_DOMAIN_LEN_MAX) != 0) {
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }
        certData = (uint8_t*)(proofVerify->certChains[i].certChain);
        X509* cert = d2i_X509(NULL, &certData, (int32_t)(proofVerify->certChains[i].certChainLength));
        if (cert == NULL) {
            LOGE(TAG, "cert is NULL");
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }
        (void)sk_X509_push(certStack, cert);

        X509_NAME *name = X509_get_subject_name(cert);
        ret = X509_NAME_get_text_by_NID(name, NID_commonName, domain, NSTACK_DOMAIN_LEN_MAX);
        if (strcmp(domain, g_urpcProofInfo.host) == 0) {
            host = true;
        } else {
            int san_index = X509_get_ext_by_NID(cert, NID_subject_alt_name, -1);
            X509_EXTENSION* san_ext = X509_get_ext(cert, san_index);
            STACK_OF(GENERAL_NAME)* san_names = X509V3_EXT_d2i(san_ext);
            for (int j = 0; j < (int)sk_GENERAL_NAME_num(san_names); ++j) {
                GENERAL_NAME* san_entry = sk_GENERAL_NAME_value(san_names, j);
                if (san_entry != NULL && san_entry->type == GEN_DNS &&
                    strcmp((const char*)ASN1_STRING_get0_data(san_entry->d.dNSName), g_urpcProofInfo.host) == 0) {
                    host = true;
                    break;
                }
            }
            sk_GENERAL_NAME_pop_free(san_names, GENERAL_NAME_free);
        }

        /* time valid */
        int day;
        int second;
        ASN1_TIME *start = X509_get_notBefore(cert);
        if (start == NULL) {
            LOGE(TAG, "get before time failed");
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }
        ret = ASN1_TIME_diff(&day, &second, NULL, start);
        if (day > 0 || second > 0) {
            LOGE(TAG, "before time compare failed ret %d start to now day %d second %d", ret, day, second);
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }

        ASN1_TIME *end = X509_get_notAfter(cert);
        if (end == NULL) {
            LOGE(TAG, "get end time failed");
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }

        ret = ASN1_TIME_diff(&day, &second, NULL, end);
        if (day < 0 || second < 0) {
            LOGE(TAG, "end time compare failed ret %d end to now day %d second %d", ret, day, second);
            UrpcFreeCertStack(certStack);
            free(domain);
            return false;
        }
    }

    free(domain);

    if (host == false) {
        LOGE(TAG, "host compare failed");
        UrpcFreeCertStack(certStack);
        return false;
    }

    X509_STORE* rootStore  = X509_STORE_new();
    if (rootStore == NULL) {
        LOGE(TAG, "root store is NULL");
        UrpcFreeCertStack(certStack);
        return false;
    }

    X509* certFile = UrpcLoadCertfile(g_urpcProofInfo.certPath);
    if (certFile == NULL) {
        LOGE(TAG, "cert file is NULL");
        X509_STORE_free(rootStore);
        UrpcFreeCertStack(certStack);
        return false;
    }

    (void)X509_STORE_set_flags(rootStore, g_urpcProofInfo.flags);
    X509_STORE_CTX *ctx = X509_STORE_CTX_new();
    if (ctx == NULL) {
        LOGE(TAG, "ctx is NULL");
        X509_free(certFile);
        X509_STORE_free(rootStore);
        UrpcFreeCertStack(certStack);
        return false;
    }
    (void)X509_STORE_CTX_init(ctx, rootStore, certFile, NULL);
    X509_STORE_CTX_trusted_stack(ctx, certStack);

    ret = X509_verify_cert(ctx);
    LOGI(TAG, "OnProofVerify X509_verify_cert ret %d error %d", ret, X509_STORE_CTX_get_error(ctx));

    X509_free(certFile);
    X509_STORE_free(rootStore);
    X509_STORE_CTX_free(ctx);
    UrpcFreeCertStack(certStack);
    if (ret != 1) {
        return false;
    }

    return true;
#else
    (void)proofVerify;
    return true;
#endif
}

