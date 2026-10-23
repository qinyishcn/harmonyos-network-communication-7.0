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

#ifndef EAT_CRYPTO_H
#define EAT_CRYPTO_H

#include <stdint.h>
#include <string.h>

#include <openssl/base.h>
#include <openssl/ssl.h>
#include <openssl/aead.h>
#include <openssl/hkdf.h>
#include <openssl/rand.h>
#include <openssl/chacha.h>
#include <openssl/aes.h>

#include "defines.h"
#include "frame.h"
#include "eat.h"
#include "binding.h"

#include "stream_receive_buffer.h"
#include "stream_send_buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_SESSINO_SIZE 8192  // used for 0-RTT session resume
#define EAT_AEAD_TAG_LEN 16
#define EAT_IV_LEN 12
#define EAT_AES_128_GCM_SHA256 0x1301
#define EAT_AES_256_GCM_SHA384 0x1302
#define EAT_CHACHA20_POLY1305_SHA256 0x1303

#define AES_128_GCM_SHA256_LEN 16
#define AES_256_GCM_SHA384_LEN 32
#define CHACHA20_POLY1305_SHA256_LEN 32

#define BORINGSSL_SUCCESS 1
#define BORINGSSL_ERROR 0
#define BORINGSSL_CALLBACK_FINISH 0

#define EAT_CERT_CHAIN_MAX 8

// RFC 9001, 5.4  Header Protection Application
#define EAT_HP_SAMPLE_LEN 16
#define EAT_HP_MASK_LEN 5
#define EAT_HP_NONCE_OFFSET 4
#define EAT_HP_SAMPLE_AFTER_PN 4

typedef struct EATstr {
    size_t len;
    u_char *data;
} EATstr;

typedef struct Secret {
    EATstr secret;   // application traffic secret
    EATstr key;      // packet protection key
    EATstr iv;       // packet protection iv
    EATstr hp;       // header protection key
    EVP_AEAD_CTX *ctx;
    uint32_t cipherID;
    const EVP_AEAD *aead;   // AEAD function
    const EVP_MD *digest;   // hash function for key derivation
} Secret;

typedef struct EATSecretEvp {
    const EVP_AEAD *c;     // pkt protect key
    const EVP_CIPHER *hp;  // head protect key
    const EVP_MD *d;
    Secret *sec;
} EATSecretEvp;

typedef struct EAT_Session {
    uint8_t *data;
    int len;
    bool update;
} EAT_Session;

typedef struct EAT_Crypto {
    SSL *ssl;
    SSL_CTX *sslCtx;

    EAT_StreamSendBuffer sendBuffer[EAT_ENCRYPTION_LEVEL_NUMS];
    EAT_StreamReceiveBuffer recvBuffer[EAT_ENCRYPTION_LEVEL_NUMS];

    Secret *readSecrets[EAT_ENCRYPTION_LEVEL_NUMS];
    Secret *writeSecrets[EAT_ENCRYPTION_LEVEL_NUMS];
    EAT_Session session;
} EAT_Crypto;

typedef enum EAT_HandshakeState {
    HANDSHAKE_START,  // Initial state.
    // HANDSHAKE packet number space gets successfully processed, and the initial key can be dropped.
    HANDSHAKE_PROCESSED,
    // the client has both 1-RTT send and receive keys.
    HANDSHAKE_COMPLETE,
    // the client receives HANDSHAKE_DONE frame or acknowledgment for 1-RTT packet
    // or server has 1-RTT send and receive keys.
    HANDSHAKE_CONFIRMED,
} EAT_HandshakeState;

typedef struct EAT_ParameterForEncrypt {
    EAT_EncryptionLevel level;
    uint64_t packetNumber;
    const uint8_t *plaintext;
    uint16_t plaintextLen;
    uint8_t *encryptedBuffer;
    uint16_t headerLength;
} EAT_ParameterForEncrypt;

typedef enum {
    EAT_KEY_TYPE_RX_READ,
    EAT_KEY_TYPE_TX_WRITE,
} EAT_KeyType;

#define EAT_MAX_KNP_LEN 32

typedef struct EAT_ParameterForGenHp {
    EAT_EncryptionLevel level;
    bool isWrite;
    const uint8_t *sample;
    uint8_t *mask;
    uint16_t maskBuffLen;
} EAT_ParameterForGenHp;

EAT_ErrorCode EAT_CryptoInitialize(EAT_Crypto *crypto, EAT_ListenerSslCtx *listenerSslCtx);
void EAT_CryptoFinalize(EAT_Crypto *crypto);

bool EAT_CryptoStartConnection(EAT_Crypto *crypto);

void EAT_CryptoGetPendingCryptoDataInfo(
    EAT_Crypto *crypto, EAT_EncryptionLevel *level, uint64_t *offset, uint64_t *length);
bool EAT_CryptoReadPendingCryptoData(
    EAT_Crypto *crypto, EAT_EncryptionLevel level, uint64_t offset, uint64_t length, uint8_t *buffer);
void EAT_CryptoOnCryptoDataConsumed(EAT_Crypto *crypto, EAT_EncryptionLevel level, uint64_t offset, uint64_t length);
void EAT_CryptoOnCryptoFrameAcked(EAT_Crypto *crypto, const EAT_CryptoFrame *frame);
bool EAT_CryptoOnCryptoFrameLost(EAT_Crypto *crypto, const EAT_CryptoFrame *frame);
bool EAT_CryptoHasPendingCryptoData(EAT_Crypto *crypto);
void EAT_CryptoOnCryptoFrame(EAT_Crypto *crypto, const EAT_CryptoFrame *frame, EAT_EncryptionLevel level);
EAT_ErrorCode EAT_CryptoGenInitialLevelSecret(EAT_Crypto *crypto);

// return the bytes after encryption
size_t EAT_CryptoEncryptPacket(EAT_Crypto *crypto, const EAT_ParameterForEncrypt *encryptParam);
// return the bytes after decryption
size_t EAT_CryptoDecryptPacket(EAT_Crypto *crypto, EAT_ParameterForEncrypt *encryptParam);

EAT_ErrorCode EAT_CryptoEncryptInitialPacket(
    const uint8_t *cid, EAT_ParameterForEncrypt *encryptParam, uint16_t *encryptedBufferLen, Secret *sec);

void EAT_CryptoGenerateRandomBytes(uint8_t *buffer, uint32_t length);

EAT_ErrorCode EAT_CryptoGenerateHpMask(EAT_Crypto *crypto, EAT_ParameterForGenHp *param);

int EAT_SelectAlpnCallback(
    SSL *ssl, const uint8_t **out, uint8_t *outLen, const uint8_t *in, unsigned inLen, void *arg);

Secret *EAT_CreateInitialSecretForConnCloseFrame(uint8_t *cid);

EAT_ErrorCode EAT_CryptoDeriveUpdatedKeys(EAT_Crypto *crypto, EAT_KeyType type);

// Validate session for 0-RTT resumption (RFC 9001 Section 4.1)
bool EAT_ValidateSessionForResumption(EAT_Connection *conn, SSL *ssl, SSL_SESSION *session);

// Verify Retry packet integrity tag (RFC 9001 Section 5.8)
bool EAT_CryptoVerifyRetryTag(EAT_Crypto *crypto, const uint8_t *odcid, uint8_t odcidLen,
                              const uint8_t *retryPkt, uint32_t retryPktLen);

#ifdef __cplusplus
}
#endif

#endif
