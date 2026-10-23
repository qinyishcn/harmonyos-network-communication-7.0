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

#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <time.h>

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_timer.h"
#include "nstackx_util.h"

#include "securec.h"
#include "dcp_rpc_data_inner.h"
#include "dcp_rpc_verification.h"
#include "urpc_tcp_adapter.h"

#ifdef SSL_AND_CRYPTO_INCLUDED
#include "openssl/ssl.h"
#include "openssl/err.h"
#include "openssl/x509.h"
#endif

#define TAG "NSTACKX_RPC_TCP_ADAPTER"

#define URPC_TCP_RECV_BUFFER_LEN (100 * 1024)
#define URPC_TCP_DEFAULT_PORT 8090
#define URPC_TCP_BACKLOG 128
#define URPC_TCP_POLL_TIMEOUT 1000
#define URPC_TCP_CONNECT_TIMEOUT 5000
#define URPC_TCP_KEEPALIVE_TIMEOUT 6000

#define ONE_SECOND (1000 * 1000)
#define ONE_MILLISECOND 1000
#define MS_TO_US 1000
#define TEN_MILLISECOND 10000

#define CLIENT_CONTEXT_NUM_MAX 10
#define URPC_MAX_PRIORITY 3

typedef enum {
    INIT = 0,
    CONNECTING,
    CONNECT_SUCCESS,
    CONNECT_FAILED,
    DISCONNECT,
    CLOSED
} ConnectStatus;

typedef struct {
    int32_t sessionId;
    int32_t sockFd;
    bool isServer;
    bool isConnected;
    ConnectStatus status;
    pthread_spinlock_t lock;
    TransCallback callback;
    void *userData;
    pthread_t urpcTcpPid;
    bool isTcpKeepRun;
    bool connectNotified;
    bool isClosing;
#ifdef SSL_AND_CRYPTO_INCLUDED
    SSL *ssl;
#endif
    bool useTls;
} TcpContext;

typedef struct {
    TcpContext *ctx;
    int32_t requestId;
    uint32_t index;
    uint64_t data;
    uint32_t len;
    uint32_t originDataLen;
    uint32_t sendFlags;
    uint32_t priority;
} TcpSendNode;

typedef struct {
    int32_t sessionId;
    TcpContext *clientCtxList[CLIENT_CONTEXT_NUM_MAX];
    int32_t ctxNum;
    pthread_spinlock_t lock;
    TcpContext *currentCtx;
    TransCallback callback;
} ClientCtxManager;

static int32_t g_tcpSessionId = 1;
static TcpContext *g_tcpServerCtx = NULL;
static ClientCtxManager g_clientCtxManager = {
    .ctxNum = -1,
    .currentCtx = NULL
};

static UrpcNotifyNetstatInfo g_netStatCallback = NULL;
static void *g_netStatArg = NULL;
static UrpcModemInfo g_modemInfo = {0};
static int32_t g_modemNotified = 0;
static bool g_wifiConnected = false;
static bool g_cellularConnected = false;
static pthread_t g_serverThread = INVALID_TID;
static bool g_isTcpKeepRun = false;
static bool g_tlsSwitch = false;
#ifdef SSL_AND_CRYPTO_INCLUDED
static SSL_CTX *g_sslClientCtx = NULL;
static SSL_CTX *g_sslServerCtx = NULL;
static char g_sslClientCaPath[NSTACK_FILEPATH_LEN_MAX] = {0};
static bool g_sslLibInited = false;
static pthread_mutex_t g_sslCtxLock = PTHREAD_MUTEX_INITIALIZER;
#endif

static int32_t GetSessionId(void)
{
    return g_tcpSessionId++;
}

static void InitTcpContext(TcpContext *ctx)
{
    if (ctx == NULL) {
        return;
    }
    ctx->urpcTcpPid = INVALID_TID;
    ctx->isClosing = false;
}

static bool IsTlsEnabled(UrpcAdapterInfo *info)
{
    if (info != NULL && info->tlsSwitch) {
        return true;
    }
    return g_tlsSwitch;
}

#ifdef SSL_AND_CRYPTO_INCLUDED
static void SslLogError(const char *msg)
{
    unsigned long err = ERR_get_error();
    if (err != 0) {
        char errBuf[256] = {0};
        (void)ERR_error_string_n(err, errBuf, sizeof(errBuf));
        LOGE(TAG, "%s, ssl error: %s", msg, errBuf);
        return;
    }
    LOGE(TAG, "%s", msg);
}

static void LogCertFileAccess(const char *label, const char *path)
{
    if (path == NULL || path[0] == '\0') {
        LOGE(TAG, "[TLS-DIAG] %s path is empty", label);
        return;
    }
    if (access(path, R_OK) != 0) {
        LOGE(TAG, "[TLS-DIAG] %s not readable: %s, errno=%d", label, path, errno);
        return;
    }
    LOGI(TAG, "[TLS-DIAG] %s readable: %s", label, path);
}

static const char *SslErrToString(int sslErr)
{
    switch (sslErr) {
        case SSL_ERROR_NONE:
            return "SSL_ERROR_NONE";
        case SSL_ERROR_SSL:
            return "SSL_ERROR_SSL";
        case SSL_ERROR_WANT_READ:
            return "SSL_ERROR_WANT_READ";
        case SSL_ERROR_WANT_WRITE:
            return "SSL_ERROR_WANT_WRITE";
        case SSL_ERROR_SYSCALL:
            return "SSL_ERROR_SYSCALL";
        case SSL_ERROR_ZERO_RETURN:
            return "SSL_ERROR_ZERO_RETURN";
        default:
            return "SSL_ERROR_UNKNOWN";
    }
}

static int32_t SslInitLibrary(void)
{
    if (g_sslLibInited) {
        return NSTACKX_EOK;
    }
    if (OPENSSL_init_ssl(OPENSSL_INIT_LOAD_SSL_STRINGS | OPENSSL_INIT_LOAD_CRYPTO_STRINGS, NULL) != 1) {
        SslLogError("OPENSSL_init_ssl failed");
        return NSTACKX_EFAILED;
    }
    g_sslLibInited = true;
    return NSTACKX_EOK;
}

static void SslFreeCtx(SSL_CTX **ctx)
{
    if (ctx != NULL && *ctx != NULL) {
        SSL_CTX_free(*ctx);
        *ctx = NULL;
    }
}

static int32_t SslLoadCertAndKey(SSL_CTX *ctx, const char *certPath, const char *keyPath)
{
    if (ctx == NULL || certPath == NULL || keyPath == NULL) {
        LOGE(TAG, "[TLS-DIAG] invalid cert or key path");
        return NSTACKX_EFAILED;
    }
    LogCertFileAccess("server-cert", certPath);
    LogCertFileAccess("server-key", keyPath);
    if (SSL_CTX_use_certificate_file(ctx, certPath, SSL_FILETYPE_PEM) != 1) {
        LOGE(TAG, "[TLS-DIAG] load certificate failed, path=%s", certPath);
        SslLogError("load certificate failed");
        return NSTACKX_EFAILED;
    }
    if (SSL_CTX_use_PrivateKey_file(ctx, keyPath, SSL_FILETYPE_PEM) != 1) {
        LOGE(TAG, "[TLS-DIAG] load private key failed, path=%s", keyPath);
        SslLogError("load private key failed");
        return NSTACKX_EFAILED;
    }
    if (SSL_CTX_check_private_key(ctx) != 1) {
        LOGE(TAG, "[TLS-DIAG] certificate and private key mismatch, cert=%s key=%s", certPath, keyPath);
        SslLogError("certificate and private key mismatch");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "[TLS-DIAG] server cert/key loaded, cert=%s key=%s", certPath, keyPath);
    return NSTACKX_EOK;
}

static int32_t SslCreateServerCtx(const char *certPath, const char *keyPath)
{
    LOGI(TAG, "[TLS-DIAG] create server ssl ctx, cert=%s key=%s",
        certPath != NULL ? certPath : "null", keyPath != NULL ? keyPath : "null");
    if (SslInitLibrary() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    (void)pthread_mutex_lock(&g_sslCtxLock);
    SslFreeCtx(&g_sslServerCtx);
    g_sslServerCtx = SSL_CTX_new(TLS_server_method());
    if (g_sslServerCtx == NULL) {
        SslLogError("SSL_CTX_new server failed");
        (void)pthread_mutex_unlock(&g_sslCtxLock);
        return NSTACKX_EFAILED;
    }
    (void)SSL_CTX_set_min_proto_version(g_sslServerCtx, TLS1_2_VERSION);
    int32_t ret = SslLoadCertAndKey(g_sslServerCtx, certPath, keyPath);
    (void)pthread_mutex_unlock(&g_sslCtxLock);
    if (ret == NSTACKX_EOK) {
        LOGI(TAG, "[TLS-DIAG] server ssl ctx created");
    } else {
        LOGE(TAG, "[TLS-DIAG] server ssl ctx create failed");
    }
    return ret;
}

static int32_t SslCreateClientCtx(const char *caPath)
{
    const char *ca = (caPath != NULL) ? caPath : "";
    LOGI(TAG, "[TLS-DIAG] create client ssl ctx, ca=%s", ca[0] != '\0' ? ca : "null");
    if (SslInitLibrary() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    (void)pthread_mutex_lock(&g_sslCtxLock);
    if (g_sslClientCtx != NULL && strcmp(g_sslClientCaPath, ca) == 0) {
        (void)pthread_mutex_unlock(&g_sslCtxLock);
        LOGI(TAG, "[TLS-DIAG] reuse existing client ssl ctx");
        return NSTACKX_EOK;
    }
    SslFreeCtx(&g_sslClientCtx);
    g_sslClientCtx = SSL_CTX_new(TLS_client_method());
    if (g_sslClientCtx == NULL) {
        SslLogError("SSL_CTX_new client failed");
        g_sslClientCaPath[0] = '\0';
        (void)pthread_mutex_unlock(&g_sslCtxLock);
        return NSTACKX_EFAILED;
    }
    (void)SSL_CTX_set_min_proto_version(g_sslClientCtx, TLS1_2_VERSION);
    if (ca[0] != '\0') {
        LogCertFileAccess("client-ca", ca);
        if (SSL_CTX_load_verify_locations(g_sslClientCtx, ca, NULL) != 1) {
            LOGE(TAG, "[TLS-DIAG] load ca certificate failed, path=%s", ca);
            SslLogError("load ca certificate failed");
            SslFreeCtx(&g_sslClientCtx);
            g_sslClientCaPath[0] = '\0';
            (void)pthread_mutex_unlock(&g_sslCtxLock);
            return NSTACKX_EFAILED;
        }
        SSL_CTX_set_verify(g_sslClientCtx, SSL_VERIFY_PEER, NULL);
        LOGI(TAG, "[TLS-DIAG] client ca loaded, verify peer enabled");
    } else {
        SSL_CTX_set_verify(g_sslClientCtx, SSL_VERIFY_NONE, NULL);
        LOGI(TAG, "[TLS-DIAG] client ca not set, verify peer disabled");
    }
    if (strcpy_s(g_sslClientCaPath, sizeof(g_sslClientCaPath), ca) != EOK) {
        LOGE(TAG, "[TLS-DIAG] save client ca path failed");
        SslFreeCtx(&g_sslClientCtx);
        g_sslClientCaPath[0] = '\0';
        (void)pthread_mutex_unlock(&g_sslCtxLock);
        return NSTACKX_EFAILED;
    }
    (void)pthread_mutex_unlock(&g_sslCtxLock);
    LOGI(TAG, "[TLS-DIAG] client ssl ctx created");
    return NSTACKX_EOK;
}

static void SslFreeProofVerify(UrpcProofVerify *proofVerify, UrpcCertChain *chains, uint8_t **derBuffers,
    uint32_t chainSize)
{
    if (derBuffers != NULL) {
        for (uint32_t i = 0; i < chainSize; i++) {
            if (derBuffers[i] != NULL) {
                free(derBuffers[i]);
            }
        }
        free(derBuffers);
    }
    if (chains != NULL) {
        free(chains);
    }
    if (proofVerify != NULL) {
        free(proofVerify);
    }
}

static bool SslVerifyPeerCert(TcpContext *ctx, SSL *ssl)
{
    STACK_OF(X509) *peerChain = SSL_get_peer_cert_chain(ssl);
    if (peerChain == NULL) {
        LOGE(TAG, "peer certificate chain is empty");
        return false;
    }

    int chainSize = sk_X509_num(peerChain);
    if (chainSize <= 0) {
        LOGE(TAG, "invalid peer certificate chain size");
        return false;
    }

    if (ctx->callback.onProofVerify == NULL) {
        LOGI(TAG, "[TLS-DIAG] peer cert chain size=%d, no onProofVerify callback, skip app verify", chainSize);
        return true;
    }

    UrpcProofVerify *proofVerify = calloc(1, sizeof(UrpcProofVerify));
    UrpcCertChain *chains = calloc((size_t)chainSize, sizeof(UrpcCertChain));
    uint8_t **derBuffers = calloc((size_t)chainSize, sizeof(uint8_t *));
    if (proofVerify == NULL || chains == NULL || derBuffers == NULL) {
        SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
        return false;
    }

    proofVerify->certChains = chains;
    proofVerify->certChainSize = (size_t)chainSize;
    UrpcProofInfo *proofInfo = UrpcGetProofInfo();
    if (proofInfo != NULL && proofInfo->host != NULL && proofInfo->hostLen > 0) {
        proofVerify->host = proofInfo->host;
        proofVerify->hostLength = proofInfo->hostLen;
    }

    for (int i = 0; i < chainSize; i++) {
        X509 *cert = sk_X509_value(peerChain, i);
        if (cert == NULL) {
            SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
            return false;
        }
        int derLen = i2d_X509(cert, NULL);
        if (derLen <= 0) {
            SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
            return false;
        }
        derBuffers[i] = calloc(1, (size_t)derLen);
        if (derBuffers[i] == NULL) {
            SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
            return false;
        }
        uint8_t *derPtr = derBuffers[i];
        if (i2d_X509(cert, &derPtr) <= 0) {
            SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
            return false;
        }
        chains[i].certChain = (const char *)derBuffers[i];
        chains[i].certChainLength = (size_t)derLen;
    }

    bool verified = ctx->callback.onProofVerify(proofVerify);
    LOGI(TAG, "[TLS-DIAG] onProofVerify result=%d, chainSize=%d, host=%s",
        verified ? 1 : 0, chainSize,
        (proofVerify->host != NULL && proofVerify->hostLength > 0) ? proofVerify->host : "null");
    SslFreeProofVerify(proofVerify, chains, derBuffers, (uint32_t)chainSize);
    return verified;
}

static int32_t SslWaitForSocket(int32_t sockFd, short events, int32_t timeoutMs)
{
    struct pollfd pfd = {
        .fd = sockFd,
        .events = events,
        .revents = 0
    };
    int32_t ret = poll(&pfd, 1, timeoutMs > 0 ? timeoutMs : URPC_TCP_CONNECT_TIMEOUT);
    if (ret <= 0) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t SslDoHandshake(TcpContext *ctx, SSL *ssl, bool isServer, int32_t timeoutMs)
{
    int32_t remainingMs = timeoutMs > 0 ? timeoutMs : URPC_TCP_CONNECT_TIMEOUT;
    struct timespec startTime;
    (void)clock_gettime(CLOCK_MONOTONIC, &startTime);

    LOGI(TAG, "[TLS-DIAG] %s handshake start, sessionId=%d, fd=%d, timeoutMs=%d",
        isServer ? "server" : "client", ctx->sessionId, ctx->sockFd, remainingMs);

    while (true) {
        int ret = isServer ? SSL_accept(ssl) : SSL_connect(ssl);
        if (ret == 1) {
            LOGI(TAG, "[TLS-DIAG] %s handshake success, sessionId=%d",
                isServer ? "server" : "client", ctx->sessionId);
            if (!isServer && !SslVerifyPeerCert(ctx, ssl)) {
                LOGE(TAG, "[TLS-DIAG] client peer certificate verification failed, sessionId=%d", ctx->sessionId);
                return NSTACKX_EFAILED;
            }
            return NSTACKX_EOK;
        }

        int sslErr = SSL_get_error(ssl, ret);
        if (sslErr == SSL_ERROR_WANT_READ) {
            struct timespec nowTime;
            (void)clock_gettime(CLOCK_MONOTONIC, &nowTime);
            int32_t elapsedMs = (int32_t)((nowTime.tv_sec - startTime.tv_sec) * 1000 +
                (nowTime.tv_nsec - startTime.tv_nsec) / 1000000);
            if (elapsedMs >= remainingMs) {
                LOGE(TAG, "[TLS-DIAG] %s handshake timeout after %d ms, sessionId=%d",
                    isServer ? "server" : "client", elapsedMs, ctx->sessionId);
                return NSTACKX_EFAILED;
            }
            if (SslWaitForSocket(ctx->sockFd, POLLIN, remainingMs - elapsedMs) != NSTACKX_EOK) {
                LOGE(TAG, "[TLS-DIAG] %s handshake poll read failed, sessionId=%d",
                    isServer ? "server" : "client", ctx->sessionId);
                return NSTACKX_EFAILED;
            }
            continue;
        }
        if (sslErr == SSL_ERROR_WANT_WRITE) {
            struct timespec nowTime;
            (void)clock_gettime(CLOCK_MONOTONIC, &nowTime);
            int32_t elapsedMs = (int32_t)((nowTime.tv_sec - startTime.tv_sec) * 1000 +
                (nowTime.tv_nsec - startTime.tv_nsec) / 1000000);
            if (elapsedMs >= remainingMs) {
                LOGE(TAG, "[TLS-DIAG] %s handshake timeout after %d ms, sessionId=%d",
                    isServer ? "server" : "client", elapsedMs, ctx->sessionId);
                return NSTACKX_EFAILED;
            }
            if (SslWaitForSocket(ctx->sockFd, POLLOUT, remainingMs - elapsedMs) != NSTACKX_EOK) {
                LOGE(TAG, "[TLS-DIAG] %s handshake poll write failed, sessionId=%d",
                    isServer ? "server" : "client", ctx->sessionId);
                return NSTACKX_EFAILED;
            }
            continue;
        }
        LOGE(TAG, "[TLS-DIAG] %s handshake failed, sessionId=%d, sslRet=%d, sslErr=%s, errno=%d",
            isServer ? "server" : "client", ctx->sessionId, ret, SslErrToString(sslErr), errno);
        SslLogError("ssl handshake failed");
        return NSTACKX_EFAILED;
    }
}

static int32_t SslSetupConnection(TcpContext *ctx, SSL_CTX *sslCtx, bool isServer, const char *hostName,
    int32_t timeoutMs)
{
    if (ctx == NULL || sslCtx == NULL || ctx->sockFd < 0) {
        return NSTACKX_EFAILED;
    }

    SSL *ssl = SSL_new(sslCtx);
    if (ssl == NULL) {
        SslLogError("SSL_new failed");
        return NSTACKX_EFAILED;
    }

    (void)SSL_set_mode(ssl, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
    if (SSL_set_fd(ssl, ctx->sockFd) != 1) {
        SslLogError("SSL_set_fd failed");
        SSL_free(ssl);
        return NSTACKX_EFAILED;
    }

    if (!isServer && hostName != NULL && strlen(hostName) > 0) {
        (void)SSL_set_tlsext_host_name(ssl, hostName);
        LOGI(TAG, "[TLS-DIAG] client SNI set, host=%s, sessionId=%d", hostName, ctx->sessionId);
    }

    ctx->ssl = ssl;
    ctx->useTls = true;
    return SslDoHandshake(ctx, ssl, isServer, timeoutMs);
}

static void SslFreeConnection(TcpContext *ctx)
{
    if (ctx == NULL) {
        return;
    }
    SSL *ssl = NULL;
    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->ssl != NULL) {
        ssl = ctx->ssl;
        ctx->ssl = NULL;
        ctx->useTls = false;
    }
    (void)pthread_spin_unlock(&ctx->lock);
    if (ssl != NULL) {
        (void)SSL_shutdown(ssl);
        SSL_free(ssl);
    }
}

static void SslDestroyContexts(void)
{
    (void)pthread_mutex_lock(&g_sslCtxLock);
    SslFreeCtx(&g_sslClientCtx);
    SslFreeCtx(&g_sslServerCtx);
    g_sslClientCaPath[0] = '\0';
    (void)pthread_mutex_unlock(&g_sslCtxLock);
}
#endif

static TcpContext *GetCtxBySessionId(int32_t sessionId)
{
    if (g_clientCtxManager.ctxNum != 0) {
        if (g_clientCtxManager.currentCtx != NULL &&
            g_clientCtxManager.currentCtx->sessionId == sessionId &&
            g_clientCtxManager.currentCtx->status != CLOSED) {
            return g_clientCtxManager.currentCtx;
        }
        for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
            if (g_clientCtxManager.clientCtxList[i] != NULL &&
                g_clientCtxManager.clientCtxList[i]->sessionId == sessionId &&
                g_clientCtxManager.clientCtxList[i]->status != CLOSED) {
                return g_clientCtxManager.clientCtxList[i];
            }
        }
    }
    if (g_tcpServerCtx != NULL && g_tcpServerCtx->sessionId == sessionId) {
        return g_tcpServerCtx;
    }
    return NULL;
}

static void RemoveCtxBySessionId(int32_t sessionId)
{
    (void)pthread_spin_lock(&g_clientCtxManager.lock);
    if (g_clientCtxManager.currentCtx != NULL &&
        g_clientCtxManager.currentCtx->sessionId == sessionId) {
        g_clientCtxManager.currentCtx = NULL;
    }

    for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
        if (g_clientCtxManager.clientCtxList[i] != NULL &&
            g_clientCtxManager.clientCtxList[i]->sessionId == sessionId) {
            g_clientCtxManager.clientCtxList[i] = NULL;
            g_clientCtxManager.ctxNum--;
            break;
        }
    }
    (void)pthread_spin_unlock(&g_clientCtxManager.lock);
}

static void SetNonBlock(int32_t sockFd)
{
    int flags = fcntl(sockFd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(sockFd, F_SETFL, flags | O_NONBLOCK);
    }
}

static void SetKeepAlive(int32_t sockFd)
{
    int enable = 1;
    (void)setsockopt(sockFd, SOL_SOCKET, SO_KEEPALIVE, &enable, sizeof(enable));
    (void)setsockopt(sockFd, IPPROTO_TCP, TCP_KEEPIDLE, &(int){60}, sizeof(int));
    (void)setsockopt(sockFd, IPPROTO_TCP, TCP_KEEPINTVL, &(int){10}, sizeof(int));
    (void)setsockopt(sockFd, IPPROTO_TCP, TCP_KEEPCNT, &(int){3}, sizeof(int));
}

static int32_t CreateTcpSocket(void)
{
    int32_t sockFd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockFd < 0) {
        LOGE(TAG, "create socket failed, errno=%d", errno);
        return -1;
    }
    SetKeepAlive(sockFd);
    return sockFd;
}

static int32_t CreateServerSocket(const char *ip, uint16_t port)
{
    int32_t sockFd = CreateTcpSocket();
    if (sockFd < 0) {
        return -1;
    }

    int reuseaddr = 1;
    (void)setsockopt(sockFd, SOL_SOCKET, SO_REUSEADDR, &reuseaddr, sizeof(reuseaddr));

    struct sockaddr_in addr;
    (void)memset_s(&addr, sizeof(addr), 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (ip != NULL && strlen(ip) > 0) {
        if (inet_pton(AF_INET, ip, &addr.sin_addr) <= 0) {
            LOGE(TAG, "invalid IP address: %s", ip);
            (void)close(sockFd);
            return -1;
        }
    } else {
        addr.sin_addr.s_addr = INADDR_ANY;
    }

    if (bind(sockFd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        LOGE(TAG, "bind failed, errno=%d", errno);
        (void)close(sockFd);
        return -1;
    }

    if (listen(sockFd, URPC_TCP_BACKLOG) < 0) {
        LOGE(TAG, "listen failed, errno=%d", errno);
        (void)close(sockFd);
        return -1;
    }

    LOGI(TAG, "server socket created, fd=%d, ip=%s, port=%d", sockFd, ip ? ip : "any", port);
    return sockFd;
}

static int32_t ConnectToServer(const char *ip, uint16_t port, int32_t timeoutMs)
{
    int32_t sockFd = CreateTcpSocket();
    if (sockFd < 0) {
        return -1;
    }

    struct sockaddr_in serverAddr;
    (void)memset_s(&serverAddr, sizeof(serverAddr), 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);

    if (inet_pton(AF_INET, ip, &serverAddr.sin_addr) <= 0) {
        LOGE(TAG, "invalid server IP: %s", ip);
        (void)close(sockFd);
        return -1;
    }

    SetNonBlock(sockFd);

    int32_t ret = connect(sockFd, (struct sockaddr *)&serverAddr, sizeof(serverAddr));
    if (ret < 0 && errno != EINPROGRESS) {
        LOGE(TAG, "[TLS-DIAG] tcp connect failed immediately, target=%s:%u, errno=%d", ip, port, errno);
        (void)close(sockFd);
        return -1;
    }

    if (ret == 0) {
        LOGI(TAG, "connect succeeded immediately");
        return sockFd;
    }

    struct pollfd pfd = {
        .fd = sockFd,
        .events = POLLOUT,
        .revents = 0
    };

    ret = poll(&pfd, 1, timeoutMs > 0 ? timeoutMs : URPC_TCP_CONNECT_TIMEOUT);
    if (ret < 0) {
        LOGE(TAG, "poll error during connect");
        (void)close(sockFd);
        return -1;
    } else if (ret == 0) {
        LOGE(TAG, "connect timeout");
        (void)close(sockFd);
        return -1;
    }

    int32_t err = 0;
    socklen_t len = sizeof(err);
    if (getsockopt(sockFd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0) {
        LOGE(TAG, "[TLS-DIAG] tcp connect failed, target=%s:%u, SO_ERROR=%d", ip, port, err);
        (void)close(sockFd);
        return -1;
    }

    LOGI(TAG, "[TLS-DIAG] tcp connect success, target=%s:%u, fd=%d", ip, port, sockFd);
    return sockFd;
}

static void DeleteSendNode(TcpSendNode *node)
{
    if (node != NULL) {
        free((void *)(uintptr_t)node->data);
        free(node);
    }
}

static TcpSendNode *GetSendNode(UrpcAdapterSendInfo *info)
{
    TcpSendNode *node = calloc(1, sizeof(TcpSendNode));
    if (node == NULL) {
        LOGE(TAG, "calloc failed for send node");
        return NULL;
    }

    void *data = calloc(1, info->len);
    if (data == NULL) {
        free(node);
        LOGE(TAG, "calloc failed for send data");
        return NULL;
    }

    if (memcpy_s(data, info->len, info->data, info->len) != EOK) {
        free(data);
        free(node);
        LOGE(TAG, "memcpy_s failed");
        return NULL;
    }

    node->data = (uint64_t)(uintptr_t)data;
    node->len = info->len;
    node->originDataLen = info->originDataLen;
    node->requestId = info->requestId;
    node->index = info->index;
    node->sendFlags = info->sendFlags;
    node->priority = info->priority;
    return node;
}

static int32_t TcpSendData(TcpContext *ctx, TcpSendNode *node)
{
    if (ctx == NULL || ctx->sockFd < 0 || node == NULL) {
        return NSTACKX_EINVAL;
    }

    uint8_t *data = (uint8_t *)(uintptr_t)node->data;
    uint32_t len = node->len;
    int32_t totalSent = 0;

    while (totalSent < (int32_t)len) {
        int32_t sent;
#ifdef SSL_AND_CRYPTO_INCLUDED
        SSL *ssl = NULL;
        bool useTls = false;
        (void)pthread_spin_lock(&ctx->lock);
        useTls = ctx->useTls;
        ssl = ctx->ssl;
        (void)pthread_spin_unlock(&ctx->lock);
        if (useTls) {
            if (ssl == NULL) {
                return NSTACKX_EFAILED;
            }
            sent = SSL_write(ssl, data + totalSent, len - totalSent);
            if (sent <= 0) {
                int sslErr = SSL_get_error(ssl, sent);
                if (sslErr == SSL_ERROR_WANT_READ || sslErr == SSL_ERROR_WANT_WRITE) {
                    usleep(ONE_MILLISECOND);
                    continue;
                }
                SslLogError("SSL_write failed");
                return NSTACKX_EFAILED;
            }
        } else {
#endif
            sent = send(ctx->sockFd, data + totalSent, len - totalSent, 0);
            if (sent < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    usleep(ONE_MILLISECOND);
                    continue;
                }
                LOGE(TAG, "send failed, errno=%d", errno);
                return NSTACKX_EFAILED;
            }
#ifdef SSL_AND_CRYPTO_INCLUDED
        }
#endif
        totalSent += sent;
    }

    return totalSent;
}

void UrpcTcpRegisterNetstatCallback(UrpcNotifyNetstatInfo notifyCallback, void *arg)
{
    g_netStatCallback = notifyCallback;
    g_netStatArg = arg;
}

void UrpcTcpUnRegisterNetstatCallback(void)
{
    g_netStatCallback = NULL;
    g_netStatArg = NULL;
}

static void FinalizeCtxAfterRecvExit(TcpContext *ctx)
{
    if (ctx == NULL) {
        return;
    }

    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->status == CLOSED) {
        (void)pthread_spin_unlock(&ctx->lock);
        return;
    }
    ctx->status = CLOSED;
    ctx->isTcpKeepRun = false;
    ctx->isConnected = false;
    ctx->isClosing = true;
    int32_t sockFd = ctx->sockFd;
    ctx->sockFd = -1;
    (void)pthread_spin_unlock(&ctx->lock);

#ifdef SSL_AND_CRYPTO_INCLUDED
    SslFreeConnection(ctx);
#endif
    if (sockFd >= 0) {
        (void)shutdown(sockFd, SHUT_RDWR);
        (void)close(sockFd);
    }

    RemoveCtxBySessionId(ctx->sessionId);
    (void)pthread_spin_destroy(&ctx->lock);
    free(ctx);
}

static void HandleDisconnected(TcpContext *ctx)
{
    if (ctx == NULL) {
        return;
    }

    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->status == CLOSED || ctx->status == DISCONNECT) {
        (void)pthread_spin_unlock(&ctx->lock);
        return;
    }
    ctx->status = DISCONNECT;
    ctx->isConnected = false;
    (void)pthread_spin_unlock(&ctx->lock);

    LOGI(TAG, "session %d disconnected", ctx->sessionId);

    if (ctx->callback.onDisconnected != NULL) {
        ctx->callback.onDisconnected(ctx->sessionId, 0);
    }
}

static void *ClientRecvThread(void *arg)
{
    TcpContext *ctx = (TcpContext *)arg;
    uint8_t *recvBuf = calloc(1, URPC_TCP_RECV_BUFFER_LEN);
    if (recvBuf == NULL) {
        LOGE(TAG, "Failed to allocate recv buffer");
        return NULL;
    }

    SetThreadName("tcp_client_recv");
    LOGI(TAG, "client recv thread started, sessionId=%d", ctx->sessionId);

    // Outbound client: notify after connect; server accept path notifies before spawning this thread.
    if (ctx->callback.onConnected != NULL && !ctx->connectNotified) {
        LOGI(TAG, "ClientRecvThread: calling onConnected callback for sessionId %d", ctx->sessionId);
        ctx->callback.onConnected(ctx->sessionId, 0);
        ctx->connectNotified = true;
    }

    while (ctx->isTcpKeepRun) {
        if (ctx->sockFd < 0) {
            break;
        }

        struct pollfd pfd = {
            .fd = ctx->sockFd,
            .events = POLLIN,
            .revents = 0
        };
        int32_t pollRet = poll(&pfd, 1, 200);
        if (!ctx->isTcpKeepRun || ctx->sockFd < 0) {
            break;
        }
        if (pollRet < 0) {
            if (errno == EINTR) {
                continue;
            }
            LOGE(TAG, "poll error, errno=%d", errno);
            break;
        }
        if (pollRet == 0) {
            continue;
        }

        (void)pthread_spin_lock(&ctx->lock);
        bool isConnected = (ctx->status == CONNECT_SUCCESS);
        (void)pthread_spin_unlock(&ctx->lock);

        if (!isConnected) {
            break;
        }

        int32_t ret;
#ifdef SSL_AND_CRYPTO_INCLUDED
        SSL *ssl = NULL;
        bool useTls = false;
        (void)pthread_spin_lock(&ctx->lock);
        useTls = ctx->useTls;
        ssl = ctx->ssl;
        (void)pthread_spin_unlock(&ctx->lock);

        if (useTls) {
            if (ssl == NULL) {
                break;
            }
            ret = SSL_read(ssl, recvBuf, URPC_TCP_RECV_BUFFER_LEN);
            if (ret <= 0) {
                int sslErr = SSL_get_error(ssl, ret);
                if (sslErr == SSL_ERROR_WANT_READ || sslErr == SSL_ERROR_WANT_WRITE) {
                    continue;
                }
                if (sslErr == SSL_ERROR_ZERO_RETURN) {
                    LOGI(TAG, "peer closed tls connection");
                    HandleDisconnected(ctx);
                    break;
                }
                SslLogError("SSL_read failed");
                HandleDisconnected(ctx);
                break;
            }
        } else {
#endif
            ret = recv(ctx->sockFd, recvBuf, URPC_TCP_RECV_BUFFER_LEN, 0);
            if (ret > 0) {
                /* keep positive ret */
            } else if (ret == 0) {
                LOGI(TAG, "peer closed connection");
                HandleDisconnected(ctx);
                break;
            } else {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    continue;
                }
                LOGE(TAG, "recv error, errno=%d", errno);
                HandleDisconnected(ctx);
                break;
            }
#ifdef SSL_AND_CRYPTO_INCLUDED
        }
#endif
        if (ret > 0) {
            if (ctx->callback.onRecieved != NULL) {
                ctx->callback.onRecieved(ctx->sessionId, recvBuf, (uint32_t)ret);
            }
        }
    }

    free(recvBuf);
    LOGI(TAG, "client recv thread exit, sessionId=%d", ctx->sessionId);
    FinalizeCtxAfterRecvExit(ctx);
    return NULL;
}

static void *ServerAcceptThread(void *arg)
{
    TcpContext *serverCtx = (TcpContext *)arg;

    SetThreadName("tcp_server_accept");
    LOGI(TAG, "server accept thread started");

    while (g_isTcpKeepRun) {
        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);
        (void)memset_s(&clientAddr, sizeof(clientAddr), 0, sizeof(clientAddr));

        int32_t clientFd = accept(serverCtx->sockFd, (struct sockaddr *)&clientAddr, &addrLen);
        if (clientFd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                usleep(ONE_MILLISECOND);
                continue;
            }
            LOGE(TAG, "accept failed, errno=%d", errno);
            continue;
        }

        char clientIp[INET_ADDRSTRLEN] = {0};
        LOGI(TAG, "new connection from %s:%d, fd=%d",
            inet_ntop(AF_INET, &clientAddr.sin_addr, clientIp, sizeof(clientIp)),
            ntohs(clientAddr.sin_port), clientFd);

        TcpContext *clientCtx = calloc(1, sizeof(TcpContext));
        if (clientCtx == NULL) {
            LOGE(TAG, "Failed to allocate client context");
            (void)close(clientFd);
            continue;
        }
        InitTcpContext(clientCtx);

        clientCtx->sockFd = clientFd;
        SetNonBlock(clientFd);
        clientCtx->sessionId = GetSessionId();
        clientCtx->isServer = false;
        clientCtx->isConnected = true;
        clientCtx->status = CONNECT_SUCCESS;
        clientCtx->callback = serverCtx->callback;
        clientCtx->isTcpKeepRun = true;
        (void)pthread_spin_init(&clientCtx->lock, PTHREAD_PROCESS_PRIVATE);

#ifdef SSL_AND_CRYPTO_INCLUDED
        if (serverCtx->useTls) {
            if (g_sslServerCtx == NULL) {
                LOGE(TAG, "[TLS-DIAG] server ssl context is not initialized");
                (void)close(clientFd);
                free(clientCtx);
                continue;
            }
            LOGI(TAG, "[TLS-DIAG] server tls handshake start, client=%s:%d fd=%d",
                clientIp, ntohs(clientAddr.sin_port), clientFd);
            if (SslSetupConnection(clientCtx, g_sslServerCtx, true, NULL, URPC_TCP_CONNECT_TIMEOUT) != NSTACKX_EOK) {
                LOGE(TAG, "[TLS-DIAG] server tls handshake failed, client=%s:%d fd=%d",
                    clientIp, ntohs(clientAddr.sin_port), clientFd);
                SslFreeConnection(clientCtx);
                (void)close(clientFd);
                free(clientCtx);
                continue;
            }
            LOGI(TAG, "[TLS-DIAG] server tls handshake success, client=%s:%d sessionId=%d",
                clientIp, ntohs(clientAddr.sin_port), clientCtx->sessionId);
        } else {
            LOGI(TAG, "[TLS-DIAG] server accepted plain tcp client=%s:%d fd=%d",
                clientIp, ntohs(clientAddr.sin_port), clientFd);
        }
#endif

        if (g_clientCtxManager.ctxNum == -1) {
            g_clientCtxManager.ctxNum = 0;
            (void)pthread_spin_init(&g_clientCtxManager.lock, PTHREAD_PROCESS_PRIVATE);
        }

        (void)pthread_spin_lock(&g_clientCtxManager.lock);
        for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
            if (g_clientCtxManager.clientCtxList[i] == NULL) {
                g_clientCtxManager.clientCtxList[i] = clientCtx;
                g_clientCtxManager.ctxNum++;
                break;
            }
        }
        (void)pthread_spin_unlock(&g_clientCtxManager.lock);

        if (clientCtx->callback.onConnected != NULL) {
            clientCtx->callback.onConnected(clientCtx->sessionId, 0);
            clientCtx->connectNotified = true;
        }

        pthread_t recvPid;
        if (PthreadCreate(&recvPid, NULL, ClientRecvThread, clientCtx) != 0) {
            LOGE(TAG, "Failed to create recv thread for client");
            (void)close(clientFd);
            free(clientCtx);
        } else {
            clientCtx->urpcTcpPid = recvPid;
        }
    }

    LOGI(TAG, "server accept thread exit");
    return NULL;
}

int32_t UrpcTcpNotifyModemInfo(UrpcModemInfo *info)
{
    if (info == NULL) {
        LOGI(TAG, "invalid para");
        return -1;
    }

    g_modemInfo.upLinkRate = info->upLinkRate;
    g_modemInfo.downLinkRate = info->downLinkRate;
    g_modemInfo.bufSize = info->bufSize;
    g_modemInfo.bufStatus = info->bufStatus;
    g_modemInfo.ph = info->ph;
    g_modemInfo.pcMax = info->pcMax;
    g_modemInfo.rsrp = info->rsrp;

    g_modemNotified = 1;

    LOGI(TAG, "modem info updated: upLinkRate=%d, downLinkRate=%d",
        info->upLinkRate, info->downLinkRate);

    return 0;
}

int32_t UrpcTcpNotifySysNetInfo(SysNetInfo *info)
{
    if (info == NULL) {
        return -1;
    }

    if (info->wifiConnected >= 0) {
        LOGI(TAG, "wifi available");
        g_wifiConnected = true;
    } else {
        g_wifiConnected = false;
    }

    if (info->mobileConnected >= 0) {
        LOGI(TAG, "mobile available");
        g_cellularConnected = true;
    } else {
        g_cellularConnected = false;
    }

    return 0;
}

int32_t UrpcTcpConnect(UrpcAdapterInfo *info, TransCallback callback)
{
    if (info == NULL || info->ipInfo == NULL) {
        LOGE(TAG, "invalid input parameter");
        return NSTACKX_EFAILED;
    }

    if (g_clientCtxManager.currentCtx != NULL &&
        g_clientCtxManager.currentCtx->status == CONNECT_SUCCESS) {
        LOGI(TAG, "already connected, close old session %d first",
            g_clientCtxManager.currentCtx->sessionId);
        (void)UrpcTcpClose(g_clientCtxManager.currentCtx->sessionId);
    }

    if (g_clientCtxManager.ctxNum >= CLIENT_CONTEXT_NUM_MAX) {
        LOGE(TAG, "client context is full");
        return NSTACKX_EFAILED;
    }

    TcpContext *sessionCtx = calloc(1, sizeof(TcpContext));
    if (sessionCtx == NULL) {
        LOGE(TAG, "Failed to allocate context");
        return NSTACKX_EFAILED;
    }
    InitTcpContext(sessionCtx);

    (void)pthread_spin_init(&sessionCtx->lock, PTHREAD_PROCESS_PRIVATE);
    sessionCtx->isServer = false;
    sessionCtx->status = CONNECTING;
    sessionCtx->callback = callback;
    sessionCtx->sessionId = GetSessionId();
    sessionCtx->isTcpKeepRun = true;

    if (info->ipInfo->remoteIpNum == 0 || info->ipInfo->remoteAddr[0] == NULL) {
        LOGE(TAG, "no remote address available");
        free(sessionCtx);
        return NSTACKX_EFAILED;
    }

    const char *remoteIp = info->ipInfo->remoteAddr[0];
    uint16_t remotePort = info->ipInfo->remotePort[0];
    if (remotePort == 0) {
        remotePort = URPC_TCP_DEFAULT_PORT;
    }

    LOGI(TAG, "connecting to %s:%d, tls=%d", remoteIp, remotePort, IsTlsEnabled(info) ? 1 : 0);
    int32_t sockFd = ConnectToServer(remoteIp, remotePort, URPC_TCP_CONNECT_TIMEOUT);
    if (sockFd < 0) {
        LOGE(TAG, "[TLS-DIAG] client tcp connect failed, target=%s:%u", remoteIp, remotePort);
        sessionCtx->status = CONNECT_FAILED;
        free(sessionCtx);
        return NSTACKX_EFAILED;
    }

    sessionCtx->sockFd = sockFd;
    sessionCtx->isConnected = true;

#ifdef SSL_AND_CRYPTO_INCLUDED
    if (IsTlsEnabled(info)) {
        LOGI(TAG, "[TLS-DIAG] client tls enabled, ca=%s", info->certPath != NULL ? info->certPath : "null");
        if (SslCreateClientCtx(info->certPath) != NSTACKX_EOK) {
            LOGE(TAG, "[TLS-DIAG] client ssl ctx create failed");
            sessionCtx->status = CONNECT_FAILED;
            (void)close(sockFd);
            free(sessionCtx);
            return NSTACKX_EFAILED;
        }
        UrpcProofInfo *proofInfo = UrpcGetProofInfo();
        const char *hostName = (proofInfo != NULL) ? proofInfo->host : NULL;
        if (SslSetupConnection(sessionCtx, g_sslClientCtx, false, hostName, URPC_TCP_CONNECT_TIMEOUT) !=
            NSTACKX_EOK) {
            LOGE(TAG, "[TLS-DIAG] client tls handshake failed, target=%s:%u host=%s",
                remoteIp, remotePort, hostName != NULL ? hostName : "null");
            sessionCtx->status = CONNECT_FAILED;
            SslFreeConnection(sessionCtx);
            (void)close(sockFd);
            free(sessionCtx);
            return NSTACKX_EFAILED;
        }
        LOGI(TAG, "[TLS-DIAG] client tls connect success, target=%s:%u sessionId=%d",
            remoteIp, remotePort, sessionCtx->sessionId);
    } else {
        LOGI(TAG, "[TLS-DIAG] client tls disabled, use plain tcp, target=%s:%u", remoteIp, remotePort);
    }
#else
    if (IsTlsEnabled(info)) {
        LOGE(TAG, "tls is enabled but openssl is not available");
        sessionCtx->status = CONNECT_FAILED;
        (void)close(sockFd);
        free(sessionCtx);
        return NSTACKX_EFAILED;
    }
#endif

    if (g_clientCtxManager.ctxNum == -1) {
        (void)pthread_spin_init(&g_clientCtxManager.lock, PTHREAD_PROCESS_PRIVATE);
        g_clientCtxManager.ctxNum = 0;
    }
    (void)pthread_spin_lock(&g_clientCtxManager.lock);
    for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
        if (g_clientCtxManager.clientCtxList[i] == NULL) {
            g_clientCtxManager.clientCtxList[i] = sessionCtx;
            g_clientCtxManager.ctxNum++;
            break;
        }
    }
    g_clientCtxManager.currentCtx = sessionCtx;
    g_clientCtxManager.callback = callback;
    (void)pthread_spin_unlock(&g_clientCtxManager.lock);

    pthread_t recvPid;
    if (PthreadCreate(&recvPid, NULL, ClientRecvThread, sessionCtx) != NSTACKX_EOK) {
        LOGE(TAG, "Failed to create recv thread");
#ifdef SSL_AND_CRYPTO_INCLUDED
        SslFreeConnection(sessionCtx);
#endif
        (void)close(sockFd);
        RemoveCtxBySessionId(sessionCtx->sessionId);
        free(sessionCtx);
        return NSTACKX_EFAILED;
    }

    sessionCtx->urpcTcpPid = recvPid;
    sessionCtx->status = CONNECT_SUCCESS;

    return sessionCtx->sessionId;
}

int32_t UrpcTcpTpConnect(int32_t sessionId, const char *cellularIp)
{
    LOGI(TAG, "TpConnect not implemented for TCP, sessionId=%d, cellularIp=%s",
        sessionId, cellularIp ? cellularIp : "null");
    return NSTACKX_EOK;
}

bool UrpcTcpIsMultiConnection(void)
{
    return false;
}

int32_t UrpcTcpListen(UrpcAdapterInfo *info, TransCallback callback)
{
    if (info == NULL || info->ipInfo == NULL) {
        LOGE(TAG, "invalid input parameter");
        return NSTACKX_EFAILED;
    }

    if (g_tcpServerCtx != NULL) {
        LOGE(TAG, "server already listening");
        return NSTACKX_EFAILED;
    }

    g_tcpServerCtx = calloc(1, sizeof(TcpContext));
    if (g_tcpServerCtx == NULL) {
        LOGE(TAG, "Failed to allocate server context");
        return NSTACKX_EFAILED;
    }
    InitTcpContext(g_tcpServerCtx);

    const char *listenIp = NULL;
    uint16_t listenPort = URPC_TCP_DEFAULT_PORT;

    if (info->ipInfo->localIpNum > 0 && info->ipInfo->localAddr[0] != NULL) {
        listenIp = info->ipInfo->localAddr[0];
    }
    if (info->ipInfo->localPort[0] > 0) {
        listenPort = info->ipInfo->localPort[0];
    }

    int32_t sockFd = CreateServerSocket(listenIp, listenPort);
    if (sockFd < 0) {
        free(g_tcpServerCtx);
        g_tcpServerCtx = NULL;
        return NSTACKX_EFAILED;
    }

    g_tcpServerCtx->sockFd = sockFd;
    g_tcpServerCtx->sessionId = GetSessionId();
    g_tcpServerCtx->isServer = true;
    g_tcpServerCtx->isConnected = true;
    g_tcpServerCtx->status = CONNECT_SUCCESS;
    g_tcpServerCtx->callback = callback;
    (void)pthread_spin_init(&g_tcpServerCtx->lock, PTHREAD_PROCESS_PRIVATE);

#ifdef SSL_AND_CRYPTO_INCLUDED
    if (IsTlsEnabled(info)) {
        LOGI(TAG, "[TLS-DIAG] server tls enabled, cert=%s key=%s",
            info->certPath != NULL ? info->certPath : "null",
            info->keyPath != NULL ? info->keyPath : "null");
        if (info->certPath == NULL || info->keyPath == NULL) {
            LOGE(TAG, "[TLS-DIAG] tls enabled but cert or key path is missing");
            (void)close(sockFd);
            free(g_tcpServerCtx);
            g_tcpServerCtx = NULL;
            return NSTACKX_EFAILED;
        }
        if (SslCreateServerCtx(info->certPath, info->keyPath) != NSTACKX_EOK) {
            LOGE(TAG, "[TLS-DIAG] server ssl ctx create failed");
            (void)close(sockFd);
            free(g_tcpServerCtx);
            g_tcpServerCtx = NULL;
            return NSTACKX_EFAILED;
        }
        g_tcpServerCtx->useTls = true;
        LOGI(TAG, "[TLS-DIAG] server tls listen ready on %s:%u",
            listenIp ? listenIp : "any", listenPort);
    } else {
        LOGI(TAG, "[TLS-DIAG] server tls disabled, use plain tcp on %s:%u",
            listenIp ? listenIp : "any", listenPort);
    }
#else
    if (IsTlsEnabled(info)) {
        LOGE(TAG, "tls is enabled but openssl is not available");
        (void)close(sockFd);
        free(g_tcpServerCtx);
        g_tcpServerCtx = NULL;
        return NSTACKX_EFAILED;
    }
#endif

    g_isTcpKeepRun = true;
    if (PthreadCreate(&g_serverThread, NULL, ServerAcceptThread, g_tcpServerCtx) != NSTACKX_EOK) {
        LOGE(TAG, "Failed to create accept thread");
        (void)close(sockFd);
        free(g_tcpServerCtx);
        g_tcpServerCtx = NULL;
        return NSTACKX_EFAILED;
    }

    g_tcpServerCtx->isTcpKeepRun = true;
    g_tcpServerCtx->urpcTcpPid = g_serverThread;

    LOGI(TAG, "server listening on %s:%d, sessionId=%d",
        listenIp ? listenIp : "any", listenPort, g_tcpServerCtx->sessionId);
    return g_tcpServerCtx->sessionId;
}

int32_t UrpcTcpSend(UrpcAdapterSendInfo *info)
{
    if (info == NULL) {
        return NSTACKX_EINVAL;
    }

    LOGI(TAG, "UrpcTcpSend: sessionId=%d requestId=%d index=%u len=%u",
         info->sessionId, info->requestId, info->index, info->len);

    (void)pthread_spin_lock(&g_clientCtxManager.lock);
    TcpContext *ctx = GetCtxBySessionId(info->sessionId);
    if (ctx == NULL) {
        (void)pthread_spin_unlock(&g_clientCtxManager.lock);
        LOGE(TAG, "session %d not found", info->sessionId);
        return NSTACKX_EFAILED;
    }

    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->status != CONNECT_SUCCESS) {
        LOGE(TAG, "session %d status is %d, cannot send", info->sessionId, ctx->status);
        (void)pthread_spin_unlock(&ctx->lock);
        (void)pthread_spin_unlock(&g_clientCtxManager.lock);
        return NSTACKX_EFAILED;
    }
    (void)pthread_spin_unlock(&ctx->lock);
    (void)pthread_spin_unlock(&g_clientCtxManager.lock);

    TcpSendNode *node = GetSendNode(info);
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    int32_t ret = TcpSendData(ctx, node);
    if (ret < 0) {
        DeleteSendNode(node);
        return ret;
    }

    if (ctx->callback.onSendSuccess != NULL) {
        ctx->callback.onSendSuccess(info->sessionId, info->requestId, info->originDataLen, info->index);
    }

    DeleteSendNode(node);
    return NSTACKX_EOK;
}

static TcpContext *FindCtxBySessionIdUnlocked(int32_t sessionId)
{
    if (g_clientCtxManager.currentCtx != NULL &&
        g_clientCtxManager.currentCtx->sessionId == sessionId) {
        return g_clientCtxManager.currentCtx;
    }
    for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
        if (g_clientCtxManager.clientCtxList[i] != NULL &&
            g_clientCtxManager.clientCtxList[i]->sessionId == sessionId) {
            return g_clientCtxManager.clientCtxList[i];
        }
    }
    if (g_tcpServerCtx != NULL && g_tcpServerCtx->sessionId == sessionId) {
        return g_tcpServerCtx;
    }
    return NULL;
}

static void JoinRecvThread(pthread_t recvPid)
{
    if (recvPid == INVALID_TID) {
        return;
    }
    if (pthread_equal(pthread_self(), recvPid)) {
        return;
    }
    (void)pthread_join(recvPid, NULL);
}

int32_t UrpcTcpClose(int32_t sessionId)
{
    TcpContext *ctx = NULL;
    int32_t sockFd = -1;
    pthread_t recvPid = INVALID_TID;
    bool waitRecvExit = false;
    bool alreadyClosing = false;

    if (g_clientCtxManager.ctxNum != -1) {
        (void)pthread_spin_lock(&g_clientCtxManager.lock);
    }
    ctx = GetCtxBySessionId(sessionId);
    if (ctx == NULL) {
        ctx = FindCtxBySessionIdUnlocked(sessionId);
    }
    if (g_clientCtxManager.ctxNum != -1) {
        (void)pthread_spin_unlock(&g_clientCtxManager.lock);
    }

    if (ctx == NULL) {
        return NSTACKX_EOK;
    }

    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->isClosing) {
        alreadyClosing = true;
        recvPid = ctx->urpcTcpPid;
    } else {
        ctx->isClosing = true;
        ctx->isConnected = false;
        ctx->isTcpKeepRun = false;
        sockFd = ctx->sockFd;
        ctx->sockFd = -1;
        recvPid = ctx->urpcTcpPid;
        waitRecvExit = (!ctx->isServer && recvPid != INVALID_TID);
    }
    (void)pthread_spin_unlock(&ctx->lock);

    if (alreadyClosing) {
        JoinRecvThread(recvPid);
        return NSTACKX_EOK;
    }

    if (sockFd >= 0) {
        (void)shutdown(sockFd, SHUT_RDWR);
        (void)close(sockFd);
    }

    if (waitRecvExit) {
        JoinRecvThread(recvPid);
        return NSTACKX_EOK;
    }

    (void)pthread_spin_lock(&ctx->lock);
    if (ctx->status == CLOSED) {
        (void)pthread_spin_unlock(&ctx->lock);
        return NSTACKX_EOK;
    }
    ctx->status = CLOSED;
    ctx->urpcTcpPid = INVALID_TID;
    (void)pthread_spin_unlock(&ctx->lock);

#ifdef SSL_AND_CRYPTO_INCLUDED
    SslFreeConnection(ctx);
#endif

    if (!ctx->isServer) {
        RemoveCtxBySessionId(sessionId);
    } else {
        g_tcpServerCtx = NULL;
    }

    (void)pthread_spin_destroy(&ctx->lock);
    free(ctx);

    return NSTACKX_EOK;
}

void UrpcTcpDestroy(void)
{
    if (g_clientCtxManager.ctxNum == -1 && g_serverThread == INVALID_TID && g_tcpServerCtx == NULL) {
        return;
    }

    g_isTcpKeepRun = false;

    if (g_serverThread != INVALID_TID) {
        PthreadJoin(g_serverThread, NULL);
        g_serverThread = INVALID_TID;
    }

    for (int32_t i = 0; i < CLIENT_CONTEXT_NUM_MAX; i++) {
        if (g_clientCtxManager.clientCtxList[i] != NULL) {
            (void)UrpcTcpClose(g_clientCtxManager.clientCtxList[i]->sessionId);
        }
    }

    if (g_tcpServerCtx != NULL) {
        if (g_tcpServerCtx->sockFd >= 0) {
            (void)close(g_tcpServerCtx->sockFd);
        }
        free(g_tcpServerCtx);
        g_tcpServerCtx = NULL;
    }

    g_clientCtxManager.currentCtx = NULL;
    g_clientCtxManager.ctxNum = -1;
#ifdef SSL_AND_CRYPTO_INCLUDED
    SslDestroyContexts();
#endif
}

void UrpcTcpTlsSwitch(int32_t value)
{
    g_tlsSwitch = (value != 0);
    LOGI(TAG, "tcp tls switch %s", g_tlsSwitch ? "on" : "off");
}