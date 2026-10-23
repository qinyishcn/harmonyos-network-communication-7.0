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

#ifndef REMOTE_COMMUNICATION_CURL_REQUEST_PARSER_H
#define REMOTE_COMMUNICATION_CURL_REQUEST_PARSER_H

#include <string>

#include "curl/curl.h"
#include "openssl/ssl.h"

#include "rcp/cellular_connection_callback.h"
#include "rcp/request.h"
#include "rcp/response.h"
#ifdef USE_OPENHITLS
#include "hitls_cert_type.h"
#endif
#ifdef RCP_USING_BORINGSSL
#include "openssl/ssl.h"
#include "openssl/tls1.h"
#endif

namespace OHOS::NetStackExt::Rcp {
static constexpr size_t MAX_IPV4_STR_LEN = 16;
static constexpr size_t MAX_IPV6_STR_LEN = 64;
class RequestParser;
class CurlRequestParser : public RequestParser {
public:
    friend class RequestParser;
    CurlRequestParser() = default;

    [[nodiscard]] std::any Parse(const std::shared_ptr<Response> &response) override;
    int32_t SendNonblockingRequest(const std::shared_ptr<Response> &response,
                                   const RequestCallback &requestCallback) override;
    ~CurlRequestParser() override = default;
    [[nodiscard]] static bool IsValidCurl(const std::any &data);
    [[nodiscard]] static CURL *GetValidCurl(const std::any &data);
    [[nodiscard]] static bool IsValidError(const std::any &data, Error error);

private:
    [[nodiscard]] static CURLcode SSLCallbackProcess(CURL *curl, void *ctx, void *user);
    [[nodiscard]] static CURLcode SSLCaDirProcess(CURL *curl, void *ctx, void *user);
    [[nodiscard]] static CURLcode TLCPCallbackProcess(CURL *curl, void *ctx, void *user);
    [[nodiscard]] static int ProxyValidationCallback(X509_STORE_CTX *ctx, void *arg);
    [[nodiscard]] static int ServerValidationCallback(X509_STORE_CTX *ctx, void *arg);
    [[nodiscard]] static curl_socket_t OpenSocket(void *user, curlsocktype purpose, curl_sockaddr *address);
    [[nodiscard]] static curl_socket_t OpenMPTCPSocket(void *user, curlsocktype purpose, curl_sockaddr *address);

    [[nodiscard]] static uint32_t SetCommonOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetSockOptFunction(CURL *curl);
    [[nodiscard]] static uint32_t SetOptionRetError(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetCookies(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetMethodOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetContentOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetHeaderOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetConfigurationOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetTransferConfiguration(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetTracingConfiguration(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyConfiguration(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyTlsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetDnsConfiguration(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetSecurityConfiguration(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetTlsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetSystemProxyOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyTypeOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyTunnelOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyAuthOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyCaOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxySystemCaOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyCertOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetAuthOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetDnsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetDnsRuleOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetCaOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetCertOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetSystemCaOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetDnsOverHttpsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetCertPinnerOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyCertPinnerOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetSSLContext(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static std::string GetApplicationCaDir(const std::string &Url);
    [[nodiscard]] static std::string GetSystemCaDir();
    [[nodiscard]] static bool IsBuiltWithOpenSSL();

    [[nodiscard]] static uint32_t SetTlsRangeOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetPriorityTlsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetProxyTlsRangeOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetPriorityProxyTlsOptions(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetHTTP3Support(CURL *curl, const std::shared_ptr<Request> &request);
    [[nodiscard]] static uint32_t SetSecurityLayerType(CURL *curl, const std::shared_ptr<Response> &response);
    [[nodiscard]] static uint32_t SetTLCPSecurity(CURL *curl, const SecurityConfiguration &securityConfiguration);
    [[nodiscard]] static CURLcode HiTlsCaDirProcess(CURL *curl, void *ctx, void *user);
    [[nodiscard]] static uint32_t CheckTLCPIsValid(CURL *curl, const std::shared_ptr<Response> &response);
#ifdef USE_OPENHITLS
    [[nodiscard]] static int32_t ProxyValidationHITLSCallback(HITLS_CERT_StoreCtx *ctx, void *arg);
    [[nodiscard]] static int32_t ServerValidationHitlsCallback(HITLS_CERT_StoreCtx *ctx, void *arg);
    [[nodiscard]] static uint32_t SetHitlsContext(CURL *curl, const std::shared_ptr<Response> &response);
#endif

#ifndef NODE_RCP

#ifdef CURL_USE_ARES
    static ares_socket_t AresOpenSocket(int af, int type, int protocol, void *userp);
    static int AresCloseSocket(ares_socket_t sock, void *userp);
    static int AresConnect(ares_socket_t sock, const struct sockaddr *addr, ares_socklen_t addrLen, void *userp);
    static ares_ssize_t AresRecvFrom(ares_socket_t sock, void *data, size_t dataLen, int flags, struct sockaddr *addr,
                                     ares_socklen_t *addrLen, void *userp);
    static ares_ssize_t AresSendV(ares_socket_t sock, const struct iovec *vec, int len, void *userp);
    static ares_socket_functions aresSocketFunctions_;
#endif
    static CellularNetconnCallback::CallbackWithCellular MakeCallback(
        const std::shared_ptr<Response> &response, const RequestParser::RequestCallback &requestCallback);
    static void GetAddrByCellular(const sptr<NetManagerStandard::NetHandle> &handle,
                                  const std::shared_ptr<Request> &request,
                                  std::vector<StaticDnsRuleItem> &staticDnsRuleItems);
    static void SetIpVersion(const std::shared_ptr<Response> &response, int32_t netId);
    static CellularNetconnCallback::CallbackWithCellular MakeBetterCellularCallback(
        const std::shared_ptr<Response> &response, const RequestParser::RequestCallback &requestCallback);
    int32_t RequestWithCellular(const std::shared_ptr<Response> &response, const RequestCallback &requestCallback);
    static void RegisterCertificateDecompression(SSL_CTX *sslCtx, const Request *request,
                                                 Response *resp);
#ifdef RCP_USING_BORINGSSL
  static int ZlibDecompress(SSL *ssl, CRYPTO_BUFFER **out, size_t uncompressedLen, const uint8_t *in,
                            size_t compressedLen);
  static int BrotliDecompress(SSL *ssl, CRYPTO_BUFFER **out, size_t uncompressedLen, const uint8_t *in,
                              size_t compressedLen);
#endif
#endif
    static void HandleCellularTimeout(const std::shared_ptr<Response> &response);
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_CURL_REQUEST_PARSER_H */
