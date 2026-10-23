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

#include "crypto.h"

#include <stdlib.h>
#include <ctype.h>

#include "eat.h"
#include "connection.h"
#include "clock.h"
#include "transport_parameters.h"
#include "log.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CRYPTO

#define CONNECTION_IN_SSL_INDEX 1

#define NONCE_BITS 8

// Compatible with QUIC RFC9001 5.2
#define INITIAL_SALT_STR "\x38\x76\x2c\xf7\xf5\x59\x34\xb3\x4d\x17\x9a\xe6\xa4\xc8\x0c\xad\xcc\xbb\x7f\x0a"

// ALPN define
#define EAT_MAX_ALPNS 16
#define EAT_MAX_ALPN_TOKEN_SIZE 255
#define EAT_ALPN_BUFFER_RESERVED_SPACE_SIZE 1

#define EAT_READ_X509_RETRY_TIME 128

// AES-128-GCM AEAD key length (16 bytes).
#define EAT_AEAD_AES_128_KEY_LEN 16U

#define TLS_SERVER_LABEL "tls13 server in"
#define TLS_CLIENT_LABEL "tls13 client in"
#define TLS_SERVER_LABEL_LEN (sizeof(TLS_SERVER_LABEL) - 1)
#define TLS_CLIENT_LABEL_LEN (sizeof(TLS_CLIENT_LABEL) - 1)

static void EAT_FillSecretEvp(uint32_t cip, EATSecretEvp *secretEvp)
{
    size_t len = 0;
    switch (cip) {
        case EAT_AES_128_GCM_SHA256:
            len = AES_128_GCM_SHA256_LEN;
            secretEvp->c = EVP_aead_aes_128_gcm();
            secretEvp->d = EVP_sha256();
            secretEvp->hp = EVP_aes_128_ctr();
            break;
        case EAT_AES_256_GCM_SHA384:
            len = AES_256_GCM_SHA384_LEN;
            secretEvp->c = EVP_aead_aes_256_gcm();
            secretEvp->d = EVP_sha384();
            secretEvp->hp = EVP_aes_256_ctr();
            break;
        case EAT_CHACHA20_POLY1305_SHA256:
            len = CHACHA20_POLY1305_SHA256_LEN;
            secretEvp->c = EVP_aead_chacha20_poly1305();
            secretEvp->d = EVP_sha256();
            secretEvp->hp = (const EVP_CIPHER *)EVP_aead_chacha20_poly1305();
            break;
        default:
            break;
    }
    if (secretEvp->sec) {
        secretEvp->sec->key.len = len;
        secretEvp->sec->hp.len = len;
        secretEvp->sec->iv.len = EAT_IV_LEN;
    }
}

static void EAT_FreeAndClearMem(u_char **m, size_t len)
{
    if (len > 0U) {
        (void)memset_s(*m, len, 0x0, len);
    }
    free(*m);
    *m = NULL;
}

static void EAT_CryptoFreeSecret(Secret *s)
{
    if (s->ctx != NULL) {
        EVP_AEAD_CTX_free(s->ctx);
    }
    if (s->secret.data != NULL) {
        EAT_FreeAndClearMem(&s->secret.data, s->secret.len);
    }
    if (s->key.data != NULL) {
        EAT_FreeAndClearMem(&s->key.data, s->key.len);
    }
    if (s->hp.data != NULL) {
        EAT_FreeAndClearMem(&s->hp.data, s->hp.len);
    }
    if (s->iv.data != NULL) {
        EAT_FreeAndClearMem(&s->iv.data, s->iv.len);
    }
    free(s);
}

static size_t EAT_SetSecretInfo(uint8_t *info, size_t infoLen, size_t dataLen, EATstr *label)
{
#define SECRET_INFO_DATALEN_OFFSET 1
#define SECRET_INFO_LABELLEN_OFFSET 2
#define SECRET_INFO_LABELDATA_OFFSET 3
#define SECRET_INFO_ENDOF 1
    size_t len = SECRET_INFO_DATALEN_OFFSET + SECRET_INFO_LABELLEN_OFFSET + label->len + SECRET_INFO_ENDOF;
    *info = 0;
    *(info + SECRET_INFO_DATALEN_OFFSET) = (uint8_t)dataLen;
    *(info + SECRET_INFO_LABELLEN_OFFSET) = (uint8_t)label->len;
    (void)memcpy_s(info + SECRET_INFO_LABELDATA_OFFSET, infoLen - SECRET_INFO_LABELDATA_OFFSET, label->data,
        label->len);
    *(info + len - SECRET_INFO_ENDOF) = 0x0;
    return len;
}

static EAT_ErrorCode EAT_SetSecretByCipherID(EATSecretEvp *secretEvp, const uint8_t *secret, size_t secretLen,
    uint32_t cip, enum ssl_encryption_level_t level)
{
#define HEADER_LABEL_LEN 20
    uint8_t info[HEADER_LABEL_LEN];
    size_t infoLen;
    EATstr keyLable, ivLabel, hpLabel;
    // fill secretEvp
    EAT_FillSecretEvp(cip, secretEvp);

    // For application level (1-RTT), store the original secret
    if (level == ssl_encryption_application) {
        secretEvp->sec->secret.data = (u_char *)calloc(1, secretLen);
        if (secretEvp->sec->secret.data == NULL) {
            EAT_CryptoFreeSecret(secretEvp->sec);
            return EAT_ERROR_CODE_OUT_OF_MEM;
        }
        if (memcpy_s(secretEvp->sec->secret.data, secretLen, secret, secretLen) != EOK) {
            EAT_CryptoFreeSecret(secretEvp->sec);
            return EAT_ERROR_CODE_FAILED;
        }
        secretEvp->sec->secret.len = secretLen;
    }

    // set key
    secretEvp->sec->key.data = (u_char *)calloc(1, (size_t)secretEvp->sec->key.len);
    if (secretEvp->sec->key.data == NULL) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    keyLable.data = (u_char *)"tls13 quic key";
    keyLable.len = strlen((const char *)keyLable.data);
    infoLen = EAT_SetSecretInfo(info, HEADER_LABEL_LEN, secretEvp->sec->key.len, &keyLable);
    if (HKDF_expand(secretEvp->sec->key.data, secretEvp->sec->key.len, secretEvp->d, secret, secretLen, info,
        infoLen) == BORINGSSL_ERROR) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_FAILED;
    }
    // set iv
    secretEvp->sec->iv.data = (u_char *)calloc(1, secretEvp->sec->iv.len);
    if (secretEvp->sec->iv.data == NULL) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    ivLabel.data = (u_char *)"tls13 quic iv";
    ivLabel.len = strlen((const char *)ivLabel.data);
    infoLen = EAT_SetSecretInfo(info, HEADER_LABEL_LEN, secretEvp->sec->iv.len, &ivLabel);
    if (HKDF_expand(secretEvp->sec->iv.data, secretEvp->sec->iv.len, secretEvp->d, secret, secretLen, info,
        infoLen) == BORINGSSL_ERROR) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_FAILED;
    }
    // set hp
    secretEvp->sec->hp.data = (u_char *)calloc(1, (size_t)secretEvp->sec->hp.len);
    if (secretEvp->sec->hp.data == NULL) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    hpLabel.data = (u_char *)"tls13 quic hp";
    hpLabel.len = strlen((const char *)hpLabel.data);
    infoLen = EAT_SetSecretInfo(info, HEADER_LABEL_LEN, secretEvp->sec->hp.len, &hpLabel);
    if (HKDF_expand(secretEvp->sec->hp.data, secretEvp->sec->hp.len, secretEvp->d, secret, secretLen, info,
        infoLen) == BORINGSSL_ERROR) {
        EAT_CryptoFreeSecret(secretEvp->sec);
        return EAT_ERROR_CODE_FAILED;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static int EAT_CryptoSetSecret(SSL *ssl, bool isWrite, EAT_EncryptionLevel level, Secret *s, uint32_t cip)
{
    EAT_Connection *c = SSL_get_ex_data(ssl, CONNECTION_IN_SSL_INDEX);
    if (c == NULL) {
        EAT_CryptoFreeSecret(s);
        EAT_LOG_ERR("EAT_CryptoSetSecret SSL_get_ex_data failed");
        return BORINGSSL_SUCCESS;
    }

    // pre-generate EVP_AEAD_CTX to speed up encryto/decryto
    EATSecretEvp secretEvp = {0x0};
    EAT_FillSecretEvp(cip, &secretEvp);

    // Save AEAD and digest for key update
    s->aead = secretEvp.c;
    s->digest = secretEvp.d;

    s->ctx = EVP_AEAD_CTX_new(secretEvp.c, s->key.data, s->key.len, EVP_AEAD_DEFAULT_TAG_LENGTH);
    if (s->ctx == NULL) {
        EAT_CryptoFreeSecret(s);
        EAT_LOG_ERR("EVP_AEAD_CTX_new error");
        return BORINGSSL_ERROR;
    }

    s->cipherID = cip;
    if (isWrite) {
        EAT_LOG_DTL("encryption key available, level %d", (int)level);
        // if secret has exist, need to free it
        if (c->crypto.writeSecrets[level] != NULL) {
            EAT_CryptoFreeSecret(c->crypto.writeSecrets[level]);
        }
        c->crypto.writeSecrets[level] = s;
        EAT_ConnSetDefaultEncryptionLevel(c, level);
    } else {
        EAT_LOG_DTL("decryption key available, level %d", (int)level);
        if (c->crypto.readSecrets[level] != NULL) {
            EAT_CryptoFreeSecret(c->crypto.readSecrets[level]);
        }
        c->crypto.readSecrets[level] = s;
        c->packetReceiver.lastDecryptedPacketLevel = level;
    }
    return BORINGSSL_SUCCESS;
}

static Secret *EAT_SetSecretCore(enum ssl_encryption_level_t level, const SSL_CIPHER *cipher, const uint8_t *secret,
    size_t secretLen, uint32_t *cipherID)
{
    EATSecretEvp secretEvp = {0x0};
    secretEvp.sec = (Secret *)calloc(1, sizeof(Secret));
    if (secretEvp.sec == NULL) {
        return NULL;
    }
    if (level == ssl_encryption_initial) {
        *cipherID = EAT_AES_128_GCM_SHA256;
    } else {
        *cipherID = SSL_CIPHER_get_protocol_id(cipher);
    }

    if (EAT_SetSecretByCipherID(&secretEvp, secret, secretLen, *cipherID, level) != EAT_ERROR_CODE_SUCCESS) {
        // free secretEvp.sec in EAT_SetSecretByCipherID
        return NULL;
    }
    return secretEvp.sec;
}

static int EAT_SetReadSecretCallback(
    SSL *ssl, enum ssl_encryption_level_t level, const SSL_CIPHER *cipher, const uint8_t *secret, size_t secretLen)
{
    uint32_t cipherID;
    Secret *sec = EAT_SetSecretCore(level, cipher, secret, secretLen, &cipherID);
    if (sec == NULL) {
        return BORINGSSL_ERROR;
    }
    return EAT_CryptoSetSecret(ssl, false, (EAT_EncryptionLevel)level, sec, cipherID);
}

static int EAT_SetWriteSecretCallback(
    SSL *ssl, enum ssl_encryption_level_t level, const SSL_CIPHER *cipher, const uint8_t *secret, size_t secretLen)
{
    uint32_t cipherID;
    Secret *sec = EAT_SetSecretCore(level, cipher, secret, secretLen, &cipherID);
    if (sec == NULL) {
        return BORINGSSL_ERROR;
    }
    return EAT_CryptoSetSecret(ssl, true, (EAT_EncryptionLevel)level, sec, cipherID);
}

static int EAT_WriteMessageCallback(SSL *ssl, enum ssl_encryption_level_t level, const uint8_t *data, size_t len)
{
    EAT_LOG_DTL("ssl provide data, level %d len %d", (int)level, (int)len);
    EAT_Connection *c = SSL_get_ex_data(ssl, CONNECTION_IN_SSL_INDEX);
    if (c == NULL) {
        EAT_LOG_ERR("EAT_WriteMessageCallback SSL_get_ex_data failed");
        return BORINGSSL_SUCCESS;
    }
    uint8_t *buff = (uint8_t *)malloc(len);
    if (buff == NULL) {
        EAT_LOG_ERR("EAT_WriteMessageCallback calloc buff failed");
        return BORINGSSL_ERROR;
    }
    if (memcpy_s(buff, len, data, len) != EOK) {
        EAT_LOG_ERR("EAT_WriteMessageCallback copy data failed");
        free(buff);
        return BORINGSSL_ERROR;
    }

    // buff is moved to sendBuffer on success
    if (!EAT_StreamSendBufferSaveStreamData(&c->crypto.sendBuffer[level], buff, len)) {
        EAT_LOG_ERR("EAT_WriteMessageCallback save crypto data of level %d failed", (int)level);
        free(buff);
        return BORINGSSL_ERROR;
    }

    EAT_ConnSendCryptoStreamData(c);
    return BORINGSSL_SUCCESS;
}

static int EAT_FlushFlightCallback(SSL *ssl)
{
    // not used
    return BORINGSSL_SUCCESS;
}

static int EAT_SendAlertCallback(SSL *ssl, enum ssl_encryption_level_t level, uint8_t alert)
{
    // not used
    return BORINGSSL_SUCCESS;
}

static const SSL_QUIC_METHOD sslQuicMethod = {EAT_SetReadSecretCallback, EAT_SetWriteSecretCallback,
    EAT_WriteMessageCallback, EAT_FlushFlightCallback, EAT_SendAlertCallback};

int EAT_SelectAlpnCallback(SSL *ssl, const uint8_t **out, uint8_t *outLen, const uint8_t *in, unsigned inLen, void *arg)
{
    EAT_LOG_DTL("EAT_SelectAlpnCallback in:%.*s, in_len:%u", (int)inLen, in, inLen);
    *out = NULL;
    *outLen = 0;
    EAT_IoVec alpns[EAT_MAX_ALPNS];
    uint32_t alpnCnt = 0;
    CBS allAlpns;
    CBS_init(&allAlpns, in, inLen);
    while (CBS_len(&allAlpns) > 0 && (alpnCnt < EAT_MAX_ALPNS)) {
        CBS alpn;
        if (CBS_get_u8_length_prefixed(&allAlpns, &alpn) != BORINGSSL_SUCCESS) {
            EAT_LOG_ERR("Failed to parse ALPN length");
            return SSL_TLSEXT_ERR_NOACK;
        }
        size_t alpnLength = CBS_len(&alpn);
        if (alpnLength == 0) {
            EAT_LOG_ERR("Received invalid zero-length ALPN");
            return SSL_TLSEXT_ERR_NOACK;
        }
        alpns[alpnCnt].data = (void *)CBS_data(&alpn);
        alpns[alpnCnt].length = alpnLength;
        ++alpnCnt;
    }

    if (alpnCnt == 0) {
        return SSL_TLSEXT_ERR_OK;
    }

    EAT_Connection *conn = SSL_get_ex_data(ssl, CONNECTION_IN_SSL_INDEX);
    uint32_t which = 0;
    if (!EAT_ConnOnSelectAlpn(conn, alpns, alpnCnt, &which)) {
        return SSL_TLSEXT_ERR_NOACK;
    }
    if (which >= alpnCnt) {
        return SSL_TLSEXT_ERR_NOACK;
    }
    *out = alpns[which].data;
    *outLen = (uint8_t)alpns[which].length;
    return SSL_TLSEXT_ERR_OK;
}

static bool EAT_CertGen(SSL_CTX *sslCtx, const char *certString)
{
    BIO *bio = BIO_new_mem_buf(certString, (int)strlen(certString));
    if (bio == NULL) {
        return false;
    }
    X509 *x509 = PEM_read_bio_X509_AUX(bio, NULL, NULL, NULL);
    if (x509 == NULL) {
        (void)BIO_free(bio);
        return false;
    }
    STACK_OF(X509) *chain = sk_X509_new_null();
    if (chain == NULL) {
        (void)BIO_free(bio);
        X509_free(x509);
        return false;
    }

    for (int retry = EAT_READ_X509_RETRY_TIME; retry > 0; --retry) {
        X509 *temp = PEM_read_bio_X509(bio, NULL, NULL, NULL);
        if (temp == NULL) {
            u_long n = ERR_peek_last_error();
            if (ERR_GET_LIB(n) == ERR_LIB_PEM && ERR_GET_REASON(n) == PEM_R_NO_START_LINE) {
                ERR_clear_error();
                break;
            }
            EAT_LOG_ERR("PEM_read_bio_X509() failed");
            goto free_fail;
        }
        if (sk_X509_push(chain, temp) == 0) {
            EAT_LOG_ERR("sk_X509_push() failed");
            goto free_fail;
        }
    }
    if (SSL_CTX_use_certificate(sslCtx, x509) != BORINGSSL_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoCtxSetCa SSL_CTX_use_certificate failed");
        goto free_fail;
    }
    if (SSL_CTX_set0_chain(sslCtx, chain) == 0) {
        EAT_LOG_ERR("SSL_CTX_set0_chain() failed");
        goto free_fail;
    }
    (void)BIO_free(bio);
    X509_free(x509);
    return true;

free_fail:
    (void)BIO_free(bio);
    X509_free(x509);
    sk_X509_pop_free(chain, X509_free);
    return false;
}

static EVP_PKEY *EAT_PrivateKeyGen(const char *privateKeyString)
{
    BIO *bio = BIO_new_mem_buf(privateKeyString, (int)strlen(privateKeyString));
    if (bio == NULL) {
        return NULL;
    }
    EVP_PKEY *key = PEM_read_bio_PrivateKey(bio, NULL, NULL, NULL);
    if (key == NULL) {
        (void)BIO_free(bio);
        EAT_LOG_ERR("EAT_PrivateKeyGen failed");
        return NULL;
    }
    (void)BIO_free(bio);
    return key;
}

static int EAT_SaveSessionCallback(SSL *ssl, SSL_SESSION *session)
{
    int len = i2d_SSL_SESSION(session, NULL);
    if (len > EAT_SESSINO_SIZE) {
        EAT_LOG_WARN("Not enough buffer available for i2d_SSL_SESSION: %d", len);
        return BORINGSSL_CALLBACK_FINISH;
    }
    EAT_Connection *c = SSL_get_ex_data(ssl, CONNECTION_IN_SSL_INDEX);
    if (c == NULL) {
        EAT_LOG_ERR("EAT_SaveSession SSL_get_ex_data failed");
        return BORINGSSL_CALLBACK_FINISH;
    }
    if (c->crypto.session.data == NULL) {
        // session data will pass to user, and free by api.c
        c->crypto.session.data = (uint8_t *)malloc(EAT_SESSINO_SIZE);
        if (c->crypto.session.data == NULL) {
            EAT_LOG_ERR("EAT_SaveSession malloc failed");
            return BORINGSSL_CALLBACK_FINISH;
        }
    }
    uint8_t *pp = c->crypto.session.data;
    c->crypto.session.len = i2d_SSL_SESSION(session, &pp);
    c->crypto.session.update = true;
    EAT_LOG_DTL("EAT_SaveSession success, len:%d", c->crypto.session.len);
    return BORINGSSL_CALLBACK_FINISH;
}

static int EAT_CryptoCertVerifyCallback(X509_STORE_CTX *storeCtx, void *arg)
{
    SSL *ssl = (SSL *)X509_STORE_CTX_get_ex_data(storeCtx, SSL_get_ex_data_X509_STORE_CTX_idx());
    if (ssl == NULL) {
        EAT_LOG_ERR("EAT_CryptoCertVerifyCallback X509_STORE_CTX_get_ex_data failed");
        return BORINGSSL_ERROR;
    }
    EAT_Connection *c = SSL_get_ex_data(ssl, CONNECTION_IN_SSL_INDEX);
    if (c == NULL) {
        EAT_LOG_ERR("EAT_CryptoCertVerifyCallback SSL_get_ex_data failed");
        return BORINGSSL_ERROR;
    }
    if (c->base.eat->eventHandler.onCertificateVerify) {
        const STACK_OF(CRYPTO_BUFFER) *certs = SSL_get0_peer_certificates(ssl);
        if (certs == NULL) {
            return BORINGSSL_ERROR;
        }
        CertificateChain certChain[EAT_CERT_CHAIN_MAX];
        uint32_t certChainCnt = 0;
        for (size_t i = 0; i < sk_CRYPTO_BUFFER_num(certs) && certChainCnt < EAT_CERT_CHAIN_MAX; i++) {
            CRYPTO_BUFFER *cert = sk_CRYPTO_BUFFER_value(certs, i);
            certChain[certChainCnt].certificate = CRYPTO_BUFFER_data(cert);
            certChain[certChainCnt].certificateLen = CRYPTO_BUFFER_len(cert);
            certChainCnt++;
        }

        uint64_t starTime = EAT_CurrentTimeUs64();
        uint8_t res = c->base.eat->eventHandler.onCertificateVerify(c->base.eat, c->base.eat->eventHandler.user,
                          certChain, certChainCnt) == EAT_ERROR_CODE_SUCCESS
                          ? BORINGSSL_SUCCESS
                          : BORINGSSL_ERROR;
        uint64_t endTime = EAT_CurrentTimeUs64();
        EAT_LOG_INFO("Authentication Duration:%ld us", endTime - starTime);
        if (res == BORINGSSL_ERROR) {
            EAT_MaybeNotifyError(c->base.eat, EAT_ERROR_CODE_FAILED, "failed to verifying certificates");
        }
        return res;
    }
    return BORINGSSL_SUCCESS;
}

static int EAT_CryptoCtxSetCa(SSL_CTX *sslCtx, EAT_ConnConfig *config)
{
    if (config->privateKeyString != NULL && config->certString != NULL) {
        EAT_LOG_DTL("cert set by cert string, key len:%lu, cert len:%lu",
            strlen(config->privateKeyString), strlen(config->certString));
        EVP_PKEY *key = EAT_PrivateKeyGen(config->privateKeyString);
        if (SSL_CTX_use_PrivateKey(sslCtx, key) != BORINGSSL_SUCCESS) {
            EVP_PKEY_free(key);
            EAT_LOG_ERR("EAT_CryptoCtxSetCa SSL_CTX_use_PrivateKey failed");
            return -1;
        }
        EVP_PKEY_free(key);
        if (!EAT_CertGen(sslCtx, config->certString)) {
            EAT_LOG_ERR("EAT_CryptoCtxSetCa EAT_CertGen failed");
            return -1;
        }
    } else {
        EAT_LOG_ERR("EAT_CryptoCtxSetCa cert file and cert string unset");
        return -1;
    }
    // check if private key and cert set above is consistent
    if (SSL_CTX_check_private_key(sslCtx) != BORINGSSL_SUCCESS) {
        EAT_LOG_ERR("sslCtx cert and key are not consistent");
        return -1;
    }
    return 0;
}

static SSL_CTX *EAT_CryptoCtxCreate(bool enableZeroRtt, EAT_ConnConfig *config, EAT_ListenerSslCtx *listenerSslCtx)
{
    // initial a SSL_CTX session
    bool isClient = false;
    SSL_CTX *sslCtx = NULL;
    if (listenerSslCtx == NULL) {
        isClient = true;  // only client should new CTX
    } else {
        sslCtx = listenerSslCtx->sslCtx;
    }
    if (isClient) {
        sslCtx = SSL_CTX_new(TLS_method());
        if (sslCtx == NULL) {
            return NULL;
        }
    }
    if (!isClient && listenerSslCtx->initialized) {  // server share with sslCtx, so ctx only set once
        return sslCtx;
    }
    (void)SSL_CTX_set_min_proto_version(sslCtx, TLS1_3_VERSION);
    (void)SSL_CTX_set_max_proto_version(sslCtx, TLS1_3_VERSION);

    // set ssl ctx callback
    (void)SSL_CTX_set_quic_method(sslCtx, &sslQuicMethod);

    // set alpn select callback
    SSL_CTX_set_alpn_select_cb(sslCtx, EAT_SelectAlpnCallback, NULL);
    (void)SSL_CTX_set_session_cache_mode(sslCtx, SSL_SESS_CACHE_BOTH);  // sslCtx not null, would not failed
    SSL_CTX_sess_set_new_cb(sslCtx, EAT_SaveSessionCallback);

    if (enableZeroRtt) {
        SSL_CTX_set_early_data_enabled(sslCtx, enableZeroRtt);
        EAT_LOG_DTL("enableZeroRtt is true");
    }

    if (isClient) {  // client check server cert default
        SSL_CTX_set_verify(sslCtx, SSL_VERIFY_PEER, NULL);
        SSL_CTX_set_cert_verify_callback(sslCtx, EAT_CryptoCertVerifyCallback, NULL);
    } else if (config->certVerifyClient) {
        SSL_CTX_set_verify(sslCtx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, NULL);
        SSL_CTX_set_cert_verify_callback(sslCtx, EAT_CryptoCertVerifyCallback, NULL);
    }
    if (isClient && !config->certVerifyClient) {  // client no need to set cert default
        return sslCtx;
    }
    if (EAT_CryptoCtxSetCa(sslCtx, config) != 0) {
        if (isClient) {
            SSL_CTX_free(sslCtx);
        }
        return NULL;
    }
    if (!isClient) {
        listenerSslCtx->initialized = true;
    }
    return sslCtx;
}

static void EAT_CryptoReleaseSsl(EAT_Crypto *crypto)
{
    bool freeCtx = true;
    EAT_Connection *c = EAT_CONTAINER_OF(crypto, EAT_Connection, crypto);
    if (EAT_ConnIsServer(c)) {
        // eatServer sslCtx is malloc by listener, can not free here
        freeCtx = false;
    }
    EAT_LOG_DTL("Release ssl");
    if (crypto->ssl != NULL) {
        SSL_free(crypto->ssl);
        crypto->ssl = NULL;
    }

    if (freeCtx) {
        SSL_CTX_free(crypto->sslCtx);
        crypto->sslCtx = NULL;
    }
    if (crypto->session.data != NULL) {
        // if not free by api.c then free here
        free(crypto->session.data);
        crypto->session.data = NULL;
    }
}

static EAT_ErrorCode EAT_CryptoSetInitialSecret(
    const EVP_MD *digest, uint8_t *secret, size_t secretLen, EAT_Connection *c)
{
    uint8_t initialSecretRead[SHA256_DIGEST_LENGTH] = {0x0};
    uint8_t initialSecretWrite[SHA256_DIGEST_LENGTH] = {0x0};
    uint8_t infoRead[HEADER_LABEL_LEN], infoWrite[HEADER_LABEL_LEN];
    size_t infoReadLen, infoWriteLen;
    EATstr initialReadLable, initialWriteLable;
    int ret = EAT_ERROR_CODE_SUCCESS;
    // RFC8446
    if (EAT_ConnIsClient(c)) {
        initialReadLable.data = (u_char *)TLS_SERVER_LABEL;
        initialReadLable.len = TLS_SERVER_LABEL_LEN;
        initialWriteLable.data = (u_char *)TLS_CLIENT_LABEL;
        initialWriteLable.len = TLS_CLIENT_LABEL_LEN;
    } else {
        initialReadLable.data = (u_char *)TLS_CLIENT_LABEL;
        initialReadLable.len = TLS_CLIENT_LABEL_LEN;
        initialWriteLable.data = (u_char *)TLS_SERVER_LABEL;
        initialWriteLable.len = TLS_SERVER_LABEL_LEN;
    }
    infoReadLen = EAT_SetSecretInfo(infoRead, HEADER_LABEL_LEN, secretLen, &initialReadLable);
    infoWriteLen = EAT_SetSecretInfo(infoWrite, HEADER_LABEL_LEN, secretLen, &initialWriteLable);
    if (HKDF_expand(initialSecretRead, secretLen, digest, secret, secretLen, infoRead, infoReadLen) ==
        BORINGSSL_ERROR) {
        ret = EAT_ERROR_CODE_FAILED;
        goto failed;
    }
    if (HKDF_expand(initialSecretWrite, secretLen, digest, secret, secretLen, infoWrite, infoWriteLen) ==
        BORINGSSL_ERROR) {
        ret = EAT_ERROR_CODE_FAILED;
        goto failed;
    }
    if (EAT_SetReadSecretCallback(c->crypto.ssl, (enum ssl_encryption_level_t)EAT_ENCRYPTION_LEVEL_INITIAL, NULL,
            initialSecretRead, secretLen) != BORINGSSL_SUCCESS) {
        ret = EAT_ERROR_CODE_FAILED;
        goto failed;
    }
    if (EAT_SetWriteSecretCallback(c->crypto.ssl, (enum ssl_encryption_level_t)EAT_ENCRYPTION_LEVEL_INITIAL, NULL,
            initialSecretWrite, secretLen) != BORINGSSL_SUCCESS) {
        ret = EAT_ERROR_CODE_FAILED;
        goto failed;
    }

failed:
    (void)memset_s(initialSecretRead, sizeof(initialSecretRead), 0, sizeof(initialSecretRead));
    (void)memset_s(initialSecretWrite, sizeof(initialSecretWrite), 0, sizeof(initialSecretWrite));
    return ret;
}

EAT_ErrorCode EAT_CryptoGenInitialLevelSecret(EAT_Crypto *crypto)
{
    EAT_Connection *c = SSL_get_ex_data(crypto->ssl, CONNECTION_IN_SSL_INDEX);
    if (c == NULL) {
        EAT_LOG_ERR("Connection not found.");
        return EAT_ERROR_CODE_FAILED;
    }
    static const uint8_t SALT[21] = INITIAL_SALT_STR;
    uint8_t secret[SHA256_DIGEST_LENGTH] = {0x0};
    size_t secretLen;
    const EVP_MD *digest = EVP_sha256();
    uint8_t *cid = NULL;
    size_t cidLen = 0;
    if (EAT_ConnIsClient(c)) {
        if (c->originDestCid != NULL) {
            cid = c->originDestCid->data;
            cidLen = c->originDestCid->length;
        } else if (c->dstCid != NULL) {
            cid = c->dstCid->data;
            cidLen = c->dstCid->length;
        }
    } else {
        if (c->srcCid != NULL) {
            // server use srcCid
            cid = c->srcCid->data;
            cidLen = c->srcCid->length;
        }
    }
    if (cid == NULL) {
        EAT_LOG_ERR("EAT_CryptoGenInitialLevelSecret srcCid or dstCid is empty");
        return EAT_ERROR_CODE_FAILED;
    }
    if (HKDF_extract(secret, &secretLen, digest, cid, cidLen, SALT, sizeof(SALT) - 1) == 0) {
        EAT_LOG_ERR("EAT_CryptoGenInitialLevelSecret failed");
        return EAT_ERROR_CODE_FAILED;
    }
    if (EAT_CryptoSetInitialSecret(digest, secret, secretLen, c) != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoSetInitialSecret failed");
        (void)memset_s(secret, sizeof(secret), 0, sizeof(secret));
        return EAT_ERROR_CODE_FAILED;
    }
    (void)memset_s(secret, sizeof(secret), 0, sizeof(secret));
    return EAT_ERROR_CODE_SUCCESS;
}

static void EAT_GetAlpnBuffer(uint8_t *alpnBuffer, size_t *alpnLen, const char *alpnStr, size_t alpnBufMaxLen)
{
    if (alpnBuffer == NULL || alpnLen == NULL || alpnStr == NULL) {
        EAT_LOG_ERR("Invalid ALPN value");
        return;
    }
    const char *p = alpnStr;
    size_t written = 0U;
    while (*p) {
        while (*p && isspace((unsigned char)*p)) {  // skip head space
            p++;
        }
        if (*p == '\0') {  // end break
            break;
        }

        const char *start = p;
        while (*p && *p != ',') {
            p++;
        }
        const char *end = p - 1;
        while (end >= start && isspace((unsigned char)*end)) {
            end--;
        }
        uint8_t tokenLen = end - start + 1;
        if (tokenLen == 0) {  // skip empty token
            if (*p == ',') {
                p++;
            }
            continue;
        }
        if (tokenLen > EAT_MAX_ALPN_TOKEN_SIZE || written + tokenLen > alpnBufMaxLen - 1) {
            EAT_LOG_ERR("ALPN out of size");
            return;
        }

        // write alpn buffer
        alpnBuffer[written++] = tokenLen;
        for (size_t i = 0; i < tokenLen; i++) {
            alpnBuffer[written++] = (uint8_t)start[i];  // The length needs to be marked before each token.
        }
        // jump "," and goto next token
        if (*p == ',') {
            p++;
        }
    }
    *alpnLen = written;
}

static bool EAT_QuicClientSetSni(EAT_Connection *c, SSL *ssl)
{
    // only client who uses QUIC protocol must config SNI.
    if (!(c->base.role == EAT_CLIENT && c->protocol == EAT_PROTOCOL_QUIC)) {
        return true;
    }

    if (c->base.config.sni == NULL) {
        return false;
    } else {
        if (strcmp(c->base.config.sni, "127.0.0.1") == 0) {
            SSL_set_tlsext_host_name(ssl, "localhost");
        } else {
            SSL_set_tlsext_host_name(ssl, c->base.config.sni);
        }
    }
    return true;
}

/**
 * @brief Validate session for 0-RTT resumption per RFC 9001 Section 4.1
 *
 * RFC 9001 Section 4.1 requires:
 * 1. TLS version must be TLS 1.3
 * 2. Session must support early_data (contains early_data extension)
 * 3. ALPN must be compatible with current config (if available)
 * 4. Cipher suite must not be NULL
 * 5. max_early_data_size must be 0xffffffff (validated by SSL_SESSION_early_data_capable())
 *
 * @param conn EAT connection
 * @param ssl SSL connection (used for SSL_get0_alpn_selected)
 * @param session SSL session to validate
 * @return true if session is valid for 0-RTT, false otherwise
 */
bool EAT_ValidateSessionForResumption(EAT_Connection* conn, SSL* ssl, SSL_SESSION* session)
{
    // only QUIC protocol need verified
    if (conn->protocol != EAT_PROTOCOL_QUIC) {
        return true;
    }
    // 1. Validate TLS version (must be TLS 1.3 per RFC 9001)
    if (SSL_SESSION_get_protocol_version(session) != TLS1_3_VERSION) {
        EAT_LOG_WARN("Session is not TLS 1.3, cannot use for 0-RTT");
        return false;
    }

    // 2. Validate early_data capability (RFC 9001 Section 4.1)
    // BoringSSL's SSL_SESSION_early_data_capable() validates max_early_data_size == 0xffffffff
    if (!SSL_SESSION_early_data_capable(session)) {
        EAT_LOG_WARN("Session does not support early data, cannot use for 0-RTT");
        return false;
    }

    // 3. Validate ALPN compatibility using SSL_get0_alpn_selected
    // Note: At this point, handshake is not complete, so this may return empty.
    // If session has ALPN but config does not, reject to avoid potential mismatch.
    const uint8_t* sessionAlpn = NULL;
    unsigned sessionAlpnLen = 0;
    SSL_get0_alpn_selected(ssl, &sessionAlpn, &sessionAlpnLen);
    if (sessionAlpn != NULL && sessionAlpnLen > 0) {
        // Session has ALPN configured - must match config or reject
        if (conn->base.config.alpn == NULL) {
            EAT_LOG_WARN("Session has ALPN but config does not, cannot use for 0-RTT");
            return false;
        }
        size_t configAlpnLen = strlen(conn->base.config.alpn);
        if (sessionAlpnLen != configAlpnLen || memcmp(sessionAlpn, conn->base.config.alpn, sessionAlpnLen) != 0) {
            EAT_LOG_WARN("Session ALPN does not match config, cannot use for 0-RTT");
            return false;
        }
    }

    // 4. Validate cipher suite is not NULL
    const SSL_CIPHER* sessionCipher = SSL_SESSION_get0_cipher(session);
    if (sessionCipher == NULL) {
        EAT_LOG_WARN("Session cipher is NULL, cannot use for 0-RTT");
        return false;
    }

    EAT_LOG_DTL("Session validation for 0-RTT resumption passed");
    return true;
}

// create SSL
static SSL *EAT_CryptoCreate(EAT_Connection *c)
{
    // ssl from ssl_ctx
    SSL *ssl = SSL_new(c->crypto.sslCtx);
    if (ssl == NULL) {
        return NULL;
    }
    if (!EAT_QuicClientSetSni(c, ssl)) {
        SSL_free(ssl);
        return NULL;
    }

    //  set c to SSL_set_ex_new_index SSL
    (void)SSL_set_ex_data(ssl, CONNECTION_IN_SSL_INDEX, ((void *)c));  // success return 1
    size_t alpnBufMaxLen = c->base.config.alpn ? strlen(c->base.config.alpn) : 0 ;
    alpnBufMaxLen = alpnBufMaxLen + EAT_ALPN_BUFFER_RESERVED_SPACE_SIZE;
    if (alpnBufMaxLen > EAT_MAX_ALPNS * EAT_MAX_ALPN_TOKEN_SIZE) {
        SSL_free(ssl);
        return NULL;
    }
    uint8_t *alpnBuffer = malloc(alpnBufMaxLen);
    if (alpnBuffer == NULL) {
        SSL_free(ssl);
        return NULL;
    }
    size_t alpnLen = 0;
    EAT_GetAlpnBuffer(alpnBuffer, &alpnLen, c->base.config.alpn, alpnBufMaxLen);
    if (SSL_set_alpn_protos(ssl, alpnBuffer, alpnLen) != 0) {
        free(alpnBuffer);
        SSL_free(ssl);
        return NULL;
    }
    if (SSL_add_application_settings(ssl, alpnBuffer, alpnLen, NULL, 0) != 1) {
        free(alpnBuffer);
        SSL_free(ssl);
        return NULL;
    }
    if (EAT_ConnIsClient(c)) {
        SSL_set_connect_state(ssl);
        if (c->base.config.sessionLen != 0) {
            const uint8_t *pp = c->base.config.session;
            SSL_SESSION *session = d2i_SSL_SESSION(NULL, &pp, c->base.config.sessionLen);
            if (session == NULL) {
                EAT_LOG_WARN("Failed to parse session, will not use TLS session resumption");
            } else {
                // Validate session per RFC 9001 Section 4.1 before using for 0-RTT
                if (EAT_ValidateSessionForResumption(c, ssl, session)) {
                    (void)SSL_set_session(ssl, session);
                    EAT_LOG_DTL("EAT_CryptoCreate client SSL_set_session for 0-RTT");
                } else {
                    EAT_LOG_WARN("Session validation failed, will not use 0-RTT resumption");
                }
                SSL_SESSION_free(session);
            }
        }
    } else {
        uint8_t kServerParams[] = {5, 6};
        SSL_set_accept_state(ssl);
        if (SSL_set_quic_early_data_context(ssl, kServerParams, sizeof(kServerParams)) == BORINGSSL_ERROR) {
            free(alpnBuffer);
            SSL_free(ssl);
            return NULL;
        }
    }
    free(alpnBuffer);
    return ssl;
}

static void EAT_CryptoInitKeyPhase(EAT_KeyPhase *keyPhase)
{
    keyPhase->curOutKeyPhase = 0;
    keyPhase->nextInKeyPhase = 0;
    keyPhase->keyPhaseRecvPn = 0;
}

EAT_ErrorCode EAT_CryptoInitialize(EAT_Crypto *crypto, EAT_ListenerSslCtx *listenerSslCtx)
{
    EAT_Connection *c = EAT_CONTAINER_OF(crypto, EAT_Connection, crypto);
    bool enableZeroRtt = (c->protocol == EAT_PROTOCOL_QUIC) ? c->earlyDataAttempted : true;
    c->crypto.sslCtx = EAT_CryptoCtxCreate(enableZeroRtt, &c->base.config, listenerSslCtx);
    if (c->crypto.sslCtx == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }
    crypto->ssl = EAT_CryptoCreate(c);
    if (crypto->ssl == NULL) {
        if (listenerSslCtx == NULL) {
            SSL_CTX_free(c->crypto.sslCtx);
        }
        c->crypto.sslCtx = NULL;
        return EAT_ERROR_CODE_FAILED;
    }

    int i = EAT_ENCRYPTION_LEVEL_INITIAL;
    for (; i < EAT_ENCRYPTION_LEVEL_NUMS; ++i) {
        if (!EAT_StreamSendBufferInitialize(&crypto->sendBuffer[i], UINT64_MAX, &c->streamSendDataNodes)) {
            goto buf_init_failed;
        }
        if (!EAT_StreamReceiveBufferInit(&crypto->recvBuffer[i], UINT64_MAX, &c->streamRecvDataBlocks)) {
            EAT_StreamSendBufferFinalize(&crypto->sendBuffer[i]);
            goto buf_init_failed;
        }
        crypto->readSecrets[i] = NULL;
        crypto->writeSecrets[i] = NULL;
    }

    EAT_CryptoInitKeyPhase(&c->keyPhase);
    return EAT_ERROR_CODE_SUCCESS;
buf_init_failed:
    for (int j = EAT_ENCRYPTION_LEVEL_INITIAL; j < i; ++j) {
        EAT_StreamSendBufferFinalize(&crypto->sendBuffer[j]);
        EAT_StreamReceiveBufferFinalize(&crypto->recvBuffer[j]);
    }

    EAT_CryptoReleaseSsl(crypto);
    return EAT_ERROR_CODE_FAILED;
}

void EAT_CryptoFinalize(EAT_Crypto *crypto)
{
    for (int level = EAT_ENCRYPTION_LEVEL_INITIAL; level < EAT_ENCRYPTION_LEVEL_NUMS; level++) {
        if (crypto->readSecrets[level]) {
            EAT_CryptoFreeSecret(crypto->readSecrets[level]);
            crypto->readSecrets[level] = NULL;
        }
        if (crypto->writeSecrets[level]) {
            EAT_CryptoFreeSecret(crypto->writeSecrets[level]);
            crypto->writeSecrets[level] = NULL;
        }
        EAT_StreamSendBufferFinalize(&crypto->sendBuffer[level]);
        EAT_StreamReceiveBufferFinalize(&crypto->recvBuffer[level]);
    }
    EAT_CryptoReleaseSsl(crypto);
}

static bool EAT_ProcessTransportParameters(EAT_Crypto *crypto, EAT_Connection *conn)
{
    const uint8_t *tpBytes;
    size_t tpBytesLen;
    SSL_get_peer_quic_transport_params(crypto->ssl, &tpBytes, &tpBytesLen);
    if (tpBytesLen == 0) {
        return true;
    }

    EAT_TransportParameters tp;
    if (!EAT_TransportParametersDecode(&tp, tpBytes, (uint16_t)tpBytesLen)) {
        return false;
    }
    if (!EAT_ConnOnReceiveTransportParameters(conn, &tp)) {
        return false;
    }

    // Trigger onSaveTpStr callback to notify app to save TP as string for 0-RTT resumption
    // This is called when server's TP is received and processed
    if (conn->base.role == EAT_CLIENT && conn->base.eat->eventHandler.onSaveTpStr != NULL) {
        size_t tpStrLen = EAT_TransportParametersGetSerializeSize(&conn->base.transportParametersRemote);
        if (tpStrLen > 0) {
            char* tpStr = (char*)malloc((size_t)tpStrLen + 1); /* +1 for null terminator */
            if (tpStr != NULL) {
                if (EAT_TransportParametersSerializeToString(&conn->base.transportParametersRemote,
                    tpStr, (size_t)tpStrLen + 1)) {
                    conn->base.eat->eventHandler.onSaveTpStr(conn->base.eat, conn->base.eat->eventHandler.user, tpStr);
                }
                free(tpStr);
            } else {
                EAT_LOG_WARN("malloc failed for TP string");
            }
        }
    }

    return true;
}

bool EAT_CryptoStartConnection(EAT_Crypto *crypto)
{
    EAT_LOG_INFO("eat crypto connection start.");
    EAT_Connection *conn = EAT_CONTAINER_OF(crypto, EAT_Connection, crypto);
    const uint16_t tpBufLen = 1000;
    uint8_t tpBuf[tpBufLen];
    uint16_t tbLen = 0;
    EAT_TransportParameters tp;
    if (!EAT_ConnFillTransportParameters(conn, &tp)) {
        EAT_LOG_ERR("fail to fill transporter parameter");
        return false;
    }
    if (!EAT_TransportParametersEncode(&tp, tpBuf, tpBufLen, &tbLen)) {
        EAT_LOG_ERR("fail to encode transporter parameter");
        return false;
    }
    if (SSL_set_quic_transport_params(crypto->ssl, tpBuf, tbLen) == BORINGSSL_ERROR) {
        EAT_LOG_ERR("fail to set transporter parameter");
        return false;
    }

    int ret = SSL_do_handshake(crypto->ssl);
    if (ret == 1) {
        if (!EAT_ProcessTransportParameters(crypto, conn)) {
            EAT_LOG_ERR("fail to process transporter parameter");
            return false;
        }
        EAT_ConnOnHandshakeComplete(conn);
        if (EAT_ConnIsClient(conn)) {
            EAT_LOG_DTL("client confirmed and Handshake lasttime");
        } else {
            EAT_LOG_DTL("server confirmed at start Connection");
        }
    }

    return true;
}

void EAT_CryptoGetPendingCryptoDataInfo(
    EAT_Crypto *crypto, EAT_EncryptionLevel *level, uint64_t *offset, uint64_t *length)
{
    int l = EAT_ENCRYPTION_LEVEL_INITIAL;
    for (; l < EAT_ENCRYPTION_LEVEL_NUMS; ++l) {
        if (EAT_StreamSendBufferHasPendingData(&crypto->sendBuffer[l])) {
            uint64_t endOffset;
            EAT_StreamSendBufferGetNextSendDataInfo(&crypto->sendBuffer[l], offset, &endOffset);
            *length = endOffset - (*offset);
            break;
        }
    }

    *level = (EAT_EncryptionLevel)l;
}

bool EAT_CryptoReadPendingCryptoData(
    EAT_Crypto *crypto, EAT_EncryptionLevel level, uint64_t offset, uint64_t length, uint8_t *buffer)
{
    return EAT_StreamSendBufferCopyStreamData(&crypto->sendBuffer[level], buffer, offset, length);
}

void EAT_CryptoOnCryptoDataConsumed(EAT_Crypto *crypto, EAT_EncryptionLevel level, uint64_t offset, uint64_t length)
{
    EAT_LOG_INFO("crypto data consumed, level %d, offset %lu, length %lu", (int)level, offset, length);
    EAT_StreamSendBufferOnStreamDataConsumed(&crypto->sendBuffer[level], offset, length);
}

void EAT_CryptoOnCryptoFrameAcked(EAT_Crypto *crypto, const EAT_CryptoFrame *frame)
{
    EAT_LOG_INFO(
        "crypto data acked, level %d, offset %lu, length %lu", (int)frame->level, frame->offset, frame->length);
    EAT_StreamSendBufferOnStreamFrameAcked(&crypto->sendBuffer[frame->level], frame->offset, frame->length);
}

bool EAT_CryptoOnCryptoFrameLost(EAT_Crypto *crypto, const EAT_CryptoFrame *frame)
{
    bool ret = EAT_StreamSendBufferOnStreamFrameLost(&crypto->sendBuffer[frame->level], frame->offset, frame->length);
    if (ret) {
        EAT_LOG_INFO(
            "crypto data lost, level %d, offset %lu, length %lu", (int)frame->level, frame->offset, frame->length);
    }
    if (EAT_StreamSendBufferHasPendingData(&crypto->sendBuffer[frame->level])) {
        EAT_ConnSendCryptoStreamData(EAT_CONTAINER_OF(crypto, EAT_Connection, crypto));
    }
    return ret;
}

bool EAT_CryptoHasPendingCryptoData(EAT_Crypto *crypto)
{
    for (int l = EAT_ENCRYPTION_LEVEL_INITIAL; l < EAT_ENCRYPTION_LEVEL_NUMS; ++l) {
        if (EAT_StreamSendBufferHasPendingData(&crypto->sendBuffer[l])) {
            return true;
        }
    }
    return false;
}

static void EAT_CryptoProcessReceivedCryptoData(
    EAT_Crypto *crypto, EAT_StreamReceiveBuffer *recvBuffer, EAT_EncryptionLevel level)
{
    EAT_IoVec iov;
    uint32_t iovLen = 1;
    bool fin;
    while (true) {
        uint64_t bytesRead = EAT_StreamReceiveBufferGetReadableRegions(recvBuffer, &iov, &iovLen, &fin, 0);
        if (bytesRead == 0) {
            break;
        }

        if (SSL_provide_quic_data(crypto->ssl, (enum ssl_encryption_level_t)level, iov.data, iov.length) == 0) {
            EAT_LOG_ERR("EAT_CryptoProvidPendingData err");
            return;
        }

        EAT_StreamReceiveBufferMarkRead(recvBuffer, iov.length);
    }
}

void EAT_CryptoOnCryptoFrame(EAT_Crypto *crypto, const EAT_CryptoFrame *frame, EAT_EncryptionLevel level)
{
    EAT_LOG_INFO("recv crypto data, level %d offset %lu length %lu", (int)level, frame->offset, frame->length);
    EAT_StreamReceiveBuffer *recvBuffer = &crypto->recvBuffer[level];
    EAT_StreamErrorCode err = EAT_StreamReceiveBufferOnStreamFrame(
        recvBuffer, frame->offset, (uint16_t)frame->length, frame->cryptoData, false);
    if (err != EAT_STREAM_NO_ERROR) {
        EAT_LOG_WARN("crypto %d write data to buffer err %d, offset:%lu length:%lu", (int)level, (int)err,
            frame->offset, frame->length);
        return;
    }

    if (!EAT_StreamReceiveBufferIsDataAvailable(recvBuffer)) {
        return;
    }

    EAT_CryptoProcessReceivedCryptoData(crypto, recvBuffer, level);

    if (level == EAT_ENCRYPTION_LEVEL_1_RTT) {
        if (SSL_process_quic_post_handshake(crypto->ssl) != BORINGSSL_SUCCESS) {
            EAT_LOG_ERR("SSL_process_quic_post_handshake failed");
            return;
        }
        EAT_LOG_DTL("new_session_ticket pkt process done");
        return;
    }
    while (true) {
        int ret = SSL_do_handshake(crypto->ssl);
        int sslErr = SSL_get_error(crypto->ssl, ret);
        EAT_Connection* c = EAT_CONTAINER_OF(crypto, EAT_Connection, crypto);

        if (ret == 1) {
            EAT_LOG_INFO("ssl handshake completed");
            if (!EAT_ProcessTransportParameters(crypto, c)) {
                EAT_LOG_ERR("fail to process transporter parameter");
                const char *detail = (c->earlyDataFlowControlExceeded || c->earlyDataStreamLimitExceeded ||
                                         c->earlyDataStreamsLimitExceeded)
                                         ? "early data transport parameter limits exceeded"
                                         : "transport parameter error";
                EAT_ConnTearDown(c, true, true, EAT_TRANSPORT_ERROR_TRANSPORT_PARAMETER_ERROR, detail);
                return;
            }
            EAT_ConnOnHandshakeComplete(c);
            break;
        }
        if (!EAT_ConnIsClient(c) || c->protocol != EAT_PROTOCOL_QUIC) {
            break;
        }

        if (sslErr == SSL_ERROR_EARLY_DATA_REJECTED) {
            EAT_LOG_WARN("0-RTT rejected by server, will retry handshake via 1-RTT");
            SSL_reset_early_data_reject(crypto->ssl);
            c->earlyDataRejected = true;

            EAT_ConnMarkAllStreamDataForRetransmit(c);
            continue;
        } else if (sslErr != SSL_ERROR_WANT_READ && sslErr != SSL_ERROR_WANT_WRITE) {
            EAT_LOG_ERR("SSL handshake failed, sslErr=%d, ret=%d", sslErr, ret);
            EAT_ConnCloseConnection(c, EAT_TRANSPORT_ERROR_INTERNAL_ERROR, "SSL handshake failed");
            break;
        }
        break;
    }
}

static bool EAT_CryptoGetNonce(Secret *secret, uint8_t *nonce, size_t nonceSize, uint64_t packetNumber)
{
    if (memcpy_s(nonce, nonceSize, secret->iv.data, secret->iv.len) != EOK) {
        EAT_LOG_ERR("EAT_CryptoGetNonce failed");
        return false;
    }

    size_t prefixLen = nonceSize - sizeof(packetNumber);
    for (size_t i = 0; i < sizeof(packetNumber); ++i) {
        nonce[prefixLen + i] ^= (packetNumber >> (((sizeof(packetNumber) - i) - 1) * NONCE_BITS)) & 0xff;
    }
    return true;
}

static size_t EAT_CryptoEncrypt(Secret *secret, const EAT_ParameterForEncrypt *encryptParam)
{
    if (secret == NULL || secret->ctx == NULL) {
        EAT_LOG_ERR("EAT_CryptoEncrypt secret or secret->ctx is NULL");
        return 0;
    }

    uint8_t nonce[EAT_IV_LEN];
    if (!EAT_CryptoGetNonce(secret, nonce, EAT_IV_LEN, encryptParam->packetNumber)) {
        return 0;
    }

    size_t localOutputLen = 0;
    // outData and inData use same memory address
    if (EVP_AEAD_CTX_seal(secret->ctx, encryptParam->encryptedBuffer, &localOutputLen,
        encryptParam->plaintextLen + EAT_AEAD_TAG_LEN, nonce, secret->iv.len, encryptParam->plaintext,
        encryptParam->plaintextLen, encryptParam->plaintext - encryptParam->headerLength,
        encryptParam->headerLength) != BORINGSSL_SUCCESS) {
        EAT_LOG_ERR("EVP_AEAD_CTX_seal error");
    }
    return localOutputLen;
}

static size_t EAT_CryptoDecrypt(Secret *secret, const EAT_ParameterForEncrypt *encryptParam)
{
    if (secret == NULL || secret->ctx == NULL) {
        EAT_LOG_ERR("EAT_CryptoDecrypt secret or secret->ctx is NULL");
        return 0;
    }
    if (encryptParam->plaintextLen <= EAT_AEAD_TAG_LEN) {
        EAT_LOG_ERR("EAT_CryptoDecrypt inputLen to small");
        return 0;
    }

    uint8_t nonce[EAT_IV_LEN];
    if (!EAT_CryptoGetNonce(secret, nonce, EAT_IV_LEN, encryptParam->packetNumber)) {
        return 0;
    }
    size_t localOutputLen = 0;
    if (EVP_AEAD_CTX_open(secret->ctx, encryptParam->encryptedBuffer, &localOutputLen,
        (uint16_t)(encryptParam->plaintextLen - (uint16_t)EAT_AEAD_TAG_LEN), nonce, secret->iv.len,
        encryptParam->plaintext, encryptParam->plaintextLen, encryptParam->plaintext - encryptParam->headerLength,
        encryptParam->headerLength) != BORINGSSL_SUCCESS) {
        EAT_LOG_ERR("EVP_AEAD_CTX_open error");
    }
    return localOutputLen;
}

EAT_ErrorCode EAT_CryptoEncryptInitialPacket(
    const uint8_t *cid, EAT_ParameterForEncrypt *encryptParam, uint16_t *encryptedBufferLen, Secret *sec)
{
    if (cid == NULL || sec == NULL || encryptParam->plaintext == NULL || encryptParam->encryptedBuffer == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    int ret = EAT_ERROR_CODE_SUCCESS;
    *encryptedBufferLen = (uint16_t)EAT_CryptoEncrypt(sec, encryptParam);
    if (*encryptedBufferLen == 0) {
        ret = EAT_ERROR_CODE_FAILED;
    }
    return ret;
}

size_t EAT_CryptoEncryptPacket(EAT_Crypto *crypto, const EAT_ParameterForEncrypt *encryptParam)
{
    if (encryptParam->level < EAT_ENCRYPTION_LEVEL_NUMS) {
        return EAT_CryptoEncrypt(crypto->writeSecrets[encryptParam->level], encryptParam);
    }
    EAT_LOG_ERR("encrypt packet %lu, level %d failed", encryptParam->packetNumber, (int)encryptParam->level);
    return 0;
}

size_t EAT_CryptoDecryptPacket(EAT_Crypto *crypto, EAT_ParameterForEncrypt *encryptParam)
{
    if (encryptParam->level < EAT_ENCRYPTION_LEVEL_NUMS) {
        return EAT_CryptoDecrypt(crypto->readSecrets[encryptParam->level], encryptParam);
    }

    EAT_LOG_ERR("decrypt packet %lu, level %d failed", encryptParam->packetNumber, (int)encryptParam->level);
    return 0;
}

void EAT_CryptoGenerateRandomBytes(uint8_t *buffer, uint32_t length)
{
    (void)RAND_bytes(buffer, length);
}

EAT_ErrorCode EAT_CryptoGenerateHpMask(EAT_Crypto *crypto, EAT_ParameterForGenHp *param)
{
    Secret *secret = NULL;
    if (param->isWrite) {
        secret = crypto->writeSecrets[param->level];
    } else {
        secret = crypto->readSecrets[param->level];
    }
    if (secret == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    const uint8_t zero[EAT_HP_MASK_LEN] = {0};
    const EVP_CIPHER *chiper = NULL;
    if (secret->cipherID == EAT_CHACHA20_POLY1305_SHA256) {
        // RFC 9001 5.4.4 ChaCha20 counter = sample[0..3] nonce = sample[4..15]
        uint32_t counter;
        (void)memcpy_s(&counter, sizeof(uint32_t), param->sample, sizeof(uint32_t));
        CRYPTO_chacha_20(param->mask, zero, EAT_HP_MASK_LEN, secret->hp.data,
            (const uint8_t *)(param->sample + EAT_HP_NONCE_OFFSET), counter);
        return EAT_ERROR_CODE_SUCCESS;
    } else if (secret->cipherID == EAT_AES_128_GCM_SHA256) {
        chiper = EVP_aes_128_ctr();
    } else {
        chiper = EVP_aes_256_ctr();
    }
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }
    if (EVP_EncryptInit_ex(ctx, chiper, NULL, secret->hp.data, param->sample) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return EAT_ERROR_CODE_FAILED;
    }
    int outLen;
    if (EVP_EncryptUpdate(ctx, param->mask, &outLen, zero, EAT_HP_MASK_LEN) != BORINGSSL_SUCCESS) {
        EVP_CIPHER_CTX_free(ctx);
        return EAT_ERROR_CODE_FAILED;
    }
    if (EVP_EncryptFinal_ex(ctx, param->mask + EAT_HP_MASK_LEN, &outLen) != BORINGSSL_SUCCESS) {
        EVP_CIPHER_CTX_free(ctx);
        return EAT_ERROR_CODE_FAILED;
    }
    EVP_CIPHER_CTX_free(ctx);
    return EAT_ERROR_CODE_SUCCESS;
}

Secret *EAT_CreateInitialSecretForConnCloseFrame(uint8_t *cid)
{
    EAT_EncryptionLevel level = EAT_ENCRYPTION_LEVEL_INITIAL;
    static const uint8_t SALT[21] = INITIAL_SALT_STR;
    uint8_t secret[SHA256_DIGEST_LENGTH] = {0x0};
    Secret *sec = NULL;
    size_t secretLen;
    const EVP_MD *digest = EVP_sha256();
    if (HKDF_extract(secret, &secretLen, digest, cid, EAT_CID_LEN, SALT, sizeof(SALT) - 1) == 0) {
        goto failed;
    }

    uint8_t initialSecretWrite[SHA256_DIGEST_LENGTH] = {0x0};
    uint8_t infoWrite[HEADER_LABEL_LEN];
    size_t infoWriteLen;
    EATstr initialWriteLable;
    // RFC8446
    initialWriteLable.data = (u_char *)TLS_SERVER_LABEL;
    initialWriteLable.len = TLS_SERVER_LABEL_LEN;
    infoWriteLen = EAT_SetSecretInfo(infoWrite, HEADER_LABEL_LEN, secretLen, &initialWriteLable);
    if (HKDF_expand(initialSecretWrite, secretLen, digest, secret, secretLen, infoWrite, infoWriteLen) ==
        BORINGSSL_ERROR) {
        goto failed;
    }

    uint32_t cipherID;
    sec = EAT_SetSecretCore((enum ssl_encryption_level_t)level, NULL, initialSecretWrite, secretLen, &cipherID);
    if (sec == NULL) {
        EAT_LOG_ERR("EAT_SetSecretCore error");
        goto failed;
    }
    sec->cipherID = cipherID;
    // pre-generate EVP_AEAD_CTX to speed up encryto/decryto
    EATSecretEvp secretEvp = {0x0};
    EAT_FillSecretEvp(cipherID, &secretEvp);
    sec->aead = secretEvp.c;
    sec->digest = secretEvp.d;
    sec->ctx = EVP_AEAD_CTX_new(secretEvp.c, sec->key.data, sec->key.len, EVP_AEAD_DEFAULT_TAG_LENGTH);
    if (sec->ctx == NULL) {
        EAT_LOG_ERR("EVP_AEAD_CTX_new error");
        goto failed;
    }
    (void)memset_s(secret, sizeof(secret), 0, sizeof(secret));
    (void)memset_s(initialSecretWrite, sizeof(initialSecretWrite), 0, sizeof(initialSecretWrite));
    return sec;
failed:
    if (sec) {
        EAT_CryptoFreeSecret(sec);
    }
    (void)memset_s(secret, sizeof(secret), 0, sizeof(secret));
    (void)memset_s(initialSecretWrite, sizeof(initialSecretWrite), 0, sizeof(initialSecretWrite));
    return NULL;
}

static EAT_ErrorCode EAT_CryptoDeriveNewSecret(Secret *currentSecret, Secret *updatedSecret, EATstr *srcSecret)
{
    // Derive new application traffic secret using HKDF expand label
    // Label: "tls13 quic ku" (key update)
    uint8_t label[] = "tls13 quic ku";
    uint8_t info[64];
    size_t infoLen = 0;

    EATstr updateLabel;
    updateLabel.data = label;
    updateLabel.len = sizeof(label) - 1;

    infoLen = EAT_SetSecretInfo(info, sizeof(info), srcSecret->len, &updateLabel);

    // Store the new application traffic secret
    updatedSecret->secret.data = (u_char *)calloc(1, srcSecret->len);
    if (updatedSecret->secret.data == NULL) {
        EAT_LOG_ERR("EAT_CryptoDeriveNewSecret alloc secret failed");
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }
    if (HKDF_expand(updatedSecret->secret.data, srcSecret->len, currentSecret->digest,
        srcSecret->data, srcSecret->len, info, infoLen) == BORINGSSL_ERROR) {
        EAT_LOG_ERR("EAT_CryptoDeriveNewSecret HKDF_expand failed");
        EAT_FreeAndClearMem(&updatedSecret->secret.data, srcSecret->len);
        return EAT_ERROR_CODE_FAILED;
    }
    updatedSecret->secret.len = srcSecret->len;
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CryptoDeriveKey(Secret *currentSecret, Secret *updatedSecret)
{
    uint8_t info[64];
    uint8_t keyLabel[] = "tls13 quic key";
    EATstr keyLabelStr = {sizeof(keyLabel) - 1, keyLabel};

    size_t keyLen = EVP_AEAD_key_length(currentSecret->aead);
    updatedSecret->key.data = (u_char *)calloc(1, keyLen);
    if (updatedSecret->key.data == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    size_t infoLen = EAT_SetSecretInfo(info, sizeof(info), keyLen, &keyLabelStr);
    if (HKDF_expand(updatedSecret->key.data, keyLen, currentSecret->digest,
        updatedSecret->secret.data, updatedSecret->secret.len, info, infoLen) == BORINGSSL_ERROR) {
        EAT_FreeAndClearMem(&updatedSecret->key.data, keyLen);
        return EAT_ERROR_CODE_FAILED;
    }
    updatedSecret->key.len = keyLen;
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CryptoDeriveIv(Secret *currentSecret, Secret *updatedSecret)
{
    uint8_t info[64];
    uint8_t ivLabel[] = "tls13 quic iv";
    EATstr ivLabelStr = {sizeof(ivLabel) - 1, ivLabel};

    size_t nonceLen = EVP_AEAD_nonce_length(currentSecret->aead);
    size_t ivLen = (nonceLen > 8) ? nonceLen : 8;
    updatedSecret->iv.data = (u_char *)calloc(1, ivLen);
    if (updatedSecret->iv.data == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    size_t infoLen = EAT_SetSecretInfo(info, sizeof(info), ivLen, &ivLabelStr);
    if (HKDF_expand(updatedSecret->iv.data, ivLen, currentSecret->digest,
        updatedSecret->secret.data, updatedSecret->secret.len, info, infoLen) == BORINGSSL_ERROR) {
        EAT_FreeAndClearMem(&updatedSecret->iv.data, ivLen);
        return EAT_ERROR_CODE_FAILED;
    }
    updatedSecret->iv.len = ivLen;
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CryptoCreateAeadCtx(Secret *currentSecret, Secret *updatedSecret)
{
    // Transfer header protection key from current secret
    updatedSecret->hp.data = currentSecret->hp.data;
    updatedSecret->hp.len = currentSecret->hp.len;
    currentSecret->hp.data = NULL;
    currentSecret->hp.len = 0;

    // Copy cipher ID, AEAD and digest
    updatedSecret->cipherID = currentSecret->cipherID;
    updatedSecret->aead = currentSecret->aead;
    updatedSecret->digest = currentSecret->digest;

    // Create AEAD context
    const EVP_AEAD *aead = currentSecret->aead;
    if (aead != NULL) {
        updatedSecret->ctx =
            EVP_AEAD_CTX_new(aead, updatedSecret->key.data, EVP_AEAD_key_length(aead), EVP_AEAD_DEFAULT_TAG_LENGTH);
        if (updatedSecret->ctx == NULL) {
            return EAT_ERROR_CODE_FAILED;
        }
    }
    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CryptoDerivePacketProtectionKeys(Secret *currentSecret, Secret *updatedSecret)
{
    EAT_ErrorCode ret = EAT_CryptoDeriveKey(currentSecret, updatedSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoDerivePacketProtectionKeys derive key failed");
        return ret;
    }

    ret = EAT_CryptoDeriveIv(currentSecret, updatedSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoDerivePacketProtectionKeys derive iv failed");
        return ret;
    }

    ret = EAT_CryptoCreateAeadCtx(currentSecret, updatedSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoDerivePacketProtectionKeys create aead ctx failed");
        return ret;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static EAT_ErrorCode EAT_CryptoGetCurrentSecretForUpdate(
    EAT_Crypto *crypto, EAT_KeyType type, Secret **currentSecret, EATstr **srcSecret)
{
    if (crypto == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_EncryptionLevel level = EAT_ENCRYPTION_LEVEL_1_RTT;
    *currentSecret = (type == EAT_KEY_TYPE_RX_READ) ?
        crypto->readSecrets[level] : crypto->writeSecrets[level];

    if (*currentSecret == NULL || (*currentSecret)->key.data == NULL) {
        return EAT_ERROR_CODE_FAILED;
    }

    // Use secret->key as fallback if secret->data is NULL
    *srcSecret = &(*currentSecret)->secret;
    if ((*srcSecret)->data == NULL) {
        *srcSecret = &(*currentSecret)->key;
    }

    return EAT_ERROR_CODE_SUCCESS;
}

static void EAT_CryptoReplaceSecret(EAT_Crypto *crypto, EAT_KeyType type, Secret *updatedSecret)
{
    EAT_EncryptionLevel level = EAT_ENCRYPTION_LEVEL_1_RTT;
    if (type == EAT_KEY_TYPE_RX_READ) {
        if (crypto->readSecrets[level] != NULL) {
            EAT_CryptoFreeSecret(crypto->readSecrets[level]);
        }
        crypto->readSecrets[level] = updatedSecret;
    } else {
        if (crypto->writeSecrets[level] != NULL) {
            EAT_CryptoFreeSecret(crypto->writeSecrets[level]);
        }
        crypto->writeSecrets[level] = updatedSecret;
    }
}

EAT_ErrorCode EAT_CryptoDeriveUpdatedKeys(EAT_Crypto *crypto, EAT_KeyType type)
{
    if (crypto == NULL) {
        EAT_LOG_ERR("EAT_CryptoDeriveUpdatedKeys crypto is NULL");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    if (type != EAT_KEY_TYPE_RX_READ && type != EAT_KEY_TYPE_TX_WRITE) {
        EAT_LOG_ERR("EAT_CryptoDeriveUpdatedKeys illegal key type:%d", (int)type);
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    // Step 1: Get current secret
    Secret *currentSecret = NULL;
    EATstr *srcSecret = NULL;
    EAT_ErrorCode ret = EAT_CryptoGetCurrentSecretForUpdate(crypto, type, &currentSecret, &srcSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_ERR("EAT_CryptoDeriveUpdatedKeys get current secret failed");
        return ret;
    }

    // Allocate new secret
    Secret *updatedSecret = (Secret *)calloc(1, sizeof(Secret));
    if (updatedSecret == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    // Step 2: Derive new application traffic secret
    ret = EAT_CryptoDeriveNewSecret(currentSecret, updatedSecret, srcSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_CryptoFreeSecret(updatedSecret);
        return ret;
    }

    // Step 3: Derive packet protection keys
    ret = EAT_CryptoDerivePacketProtectionKeys(currentSecret, updatedSecret);
    if (ret != EAT_ERROR_CODE_SUCCESS) {
        EAT_CryptoFreeSecret(updatedSecret);
        return ret;
    }

    // Step 4: Replace old secret with new one
    EAT_CryptoReplaceSecret(crypto, type, updatedSecret);

    EAT_LOG_DTL("EAT_CryptoDeriveUpdatedKeys success, type:%d", (int)type);
    return EAT_ERROR_CODE_SUCCESS;
}

// Retry Nonce as defined in RFC 9001
static const uint8_t RETRY_NONCE_V1[] = {
    0x46, 0x15, 0x99, 0xD3, 0x5D, 0x63, 0x2B, 0xF2, 0x23, 0x98, 0x25, 0xBB
};

// Retry Integrity Key as defined in RFC 9001
static const uint8_t RETRY_KEY_V1[] = {
    0xBE, 0x0C, 0x69, 0x0B, 0x9F, 0x66, 0x57, 0x5A, 0x1D, 0x76, 0x6B, 0x54, 0xE3, 0x68, 0xC8, 0x4E
};

/**
 * Verify Retry packet integrity tag per RFC 9001 Section 5.8
 *
 * Retry Pseudo-Packet = ODCID Length || ODCID || Retry Packet (without Tag)
 */
bool EAT_CryptoVerifyRetryTag(EAT_Crypto *crypto, const uint8_t *odcid, uint8_t odcidLen,
                              const uint8_t *retryPkt, uint32_t retryPktLen)
{
    if (odcid == NULL || retryPkt == NULL) {
        return false;
    }

    // Check minimum packet length (must have at least tag bytes)
    if (retryPktLen <= EAT_RETRY_TAG_LEN) {
        return false;
    }

    // Packet data length without integrity tag (16 bytes)
    size_t pktDataLen = (size_t)(retryPktLen - EAT_RETRY_TAG_LEN);

    // Build pseudo-retry packet: [ODCID len][ODCID][Retry packet without tag]
    // Reference: RFC 9001 Figure 8
    size_t pseudoRetryLen = 1 + odcidLen + pktDataLen;
    if (pseudoRetryLen > EAT_RETRY_PSEUDO_PKT_MAX_SIZE) {
        return false;
    }

    uint8_t pseudoRetry[EAT_RETRY_PSEUDO_PKT_MAX_SIZE];
    pseudoRetry[0] = odcidLen;
    (void)memcpy_s(pseudoRetry + 1, odcidLen, odcid, odcidLen);
    (void)memcpy_s(pseudoRetry + 1 + odcidLen, pktDataLen, retryPkt, pktDataLen);

    // Create AEAD context for this verification
    const EVP_AEAD *aead = EVP_aead_aes_128_gcm();
    EVP_AEAD_CTX aeadCtx;
    if (!EVP_AEAD_CTX_init(&aeadCtx, aead, RETRY_KEY_V1, EAT_AEAD_AES_128_KEY_LEN, EVP_AEAD_DEFAULT_TAG_LENGTH, NULL)) {
        return false;
    }

    // Calculate integrity tag using AEAD-AES-128-GCM
    uint8_t calculatedTag[EAT_RETRY_TAG_LEN];
    size_t outLen = 0;
    int rv = EVP_AEAD_CTX_seal(&aeadCtx, calculatedTag, &outLen, sizeof(calculatedTag),
        RETRY_NONCE_V1, sizeof(RETRY_NONCE_V1), NULL, 0, pseudoRetry, pseudoRetryLen);

    // Cleanup AEAD context
    EVP_AEAD_CTX_cleanup(&aeadCtx);

    if (rv != BORINGSSL_SUCCESS) {
        return false;
    }

    // Compare with received tag
    const uint8_t *receivedTag = retryPkt + pktDataLen;
    return (memcmp(receivedTag, calculatedTag, EAT_RETRY_TAG_LEN) == 0);
}
