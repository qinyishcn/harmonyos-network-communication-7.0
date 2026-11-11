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
#include <limits>

#include "curl/curl.h"
#ifdef USE_NETMANAGER_PROXY
#include "net_conn_client.h"
#endif
#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"
#include "trace_events.h"

#include <arpa/inet.h>
#include <netdb.h>
#ifndef NODE_RCP
#include <sys/uio.h>
#include "rcp/cellular_connection_callback.h"
#include "netsys_client.h"
#endif

#ifdef USE_OPENHITLS
#include "hitls_cert.h"
#endif
#ifdef RCP_USING_BORINGSSL
#include <zlib.h>
#include <brotli/decode.h>
#endif
#include "rcp_dfx.h"
#include "rcp/default_network_listener.h"
#include "rcp/curl/curl_dns_rule.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp/curl/curl_request_parser.h"
#include "rcp/curl/curl_easy_helper.h"
#include "rcp/curl/curl_request_content.h"
#include "rcp/curl/curl_configuration.h"
#include "rcp/curl/curl_headers.h"
#include "rcp/response.h"
#include "rcp/ssl_utils.h"
#include "rcp/system_proxy.h"
#include "net_conn_client.h"
#include "network_security_config.h"

#define SET_OPTIONS_WRAPPER(handle, response, function) \
    do {                                                \
        auto code = (function)((handle), (response));   \
        if (code != static_cast<uint32_t>(CURLE_OK)) {  \
            return static_cast<uint32_t>(code);         \
        }                                               \
    } while (0)

namespace OHOS::NetStackExt::Rcp {
#ifndef NODE_RCP
static constexpr const uint32_t UID_TRANSFORM_DIVISOR = 200000;
static constexpr const char *BASE_PATH = "/data/certificates/user_cacerts/";
static constexpr const char *USER_CERT_ROOT_PATH = "/data/certificates/user_cacerts/0/";
static constexpr const int DECOMPRESS_SUCCESS = 1;
static constexpr const int DECOMPRESS_FAILED = 0;

#ifdef CURL_USE_ARES
std::string GetAddressBySocketAddr(const struct sockaddr *addr, ares_socklen_t addrLen)
{
    std::string invalid = "invalid addr:";
    if (addr == nullptr) {
        return invalid + "nullptr";
    }
    char ipstr[INET6_ADDRSTRLEN] = {0};
    if (addr->sa_family == AF_INET) {
        if (addrLen < sizeof(sockaddr_in)) {
            return invalid + "ipv4 length err:" + std::to_string(addrLen);
        }
        auto addr4 = reinterpret_cast<const sockaddr_in *>(addr);
        if (inet_ntop(AF_INET, &addr4->sin_addr, ipstr, sizeof(ipstr))) {
            return ipstr;
        }
        return invalid + "ipv4 convert err: " + std::to_string(errno);
    } else if (addr->sa_family == AF_INET6) {
        if (addrLen < sizeof(sockaddr_in6)) {
            return invalid + "ipv6 length err:" + std::to_string(addrLen);
        }
        auto addr6 = reinterpret_cast<const sockaddr_in6 *>(addr);
        if (inet_ntop(AF_INET6, &addr6->sin6_addr, ipstr, sizeof(ipstr))) {
            return ipstr;
        }
        return invalid + "ipv6 convert err: " + std::to_string(errno);
    }
    return invalid + "invalid family:" + std::to_string(addr->sa_family);
}

ares_socket_t CurlRequestParser::AresOpenSocket(int af, int type, int protocol, void *userp)
{
    auto sock = socket(af, type, protocol);
    if (sock < 0) {
        if (userp) {
            auto response = reinterpret_cast<Response *>(userp);
            response->rcpExtendResponseInfo_->dnsSockErr = errno;
        }
    }
    CommonUtils::FdsanSetOwnerTag(sock);
    return sock;
}

int CurlRequestParser::AresCloseSocket(ares_socket_t sock, void *userp)
{
    auto res = CommonUtils::FdsanCloseWithTag(sock);
    if (res < 0) {
        if (userp) {
            auto response = reinterpret_cast<Response *>(userp);
            response->rcpExtendResponseInfo_->dnsCloseErr = errno;
        }
    }
    return res;
}

int CurlRequestParser::AresConnect(ares_socket_t sock, const struct sockaddr *addr, ares_socklen_t addrLen, void *userp)
{
    auto response = reinterpret_cast<Response *>(userp);
    auto address = GetAddressBySocketAddr(addr, addrLen);
    if (!address.empty() && response) {
        response->rcpExtendResponseInfo_->tryConnectDnsServers.emplace_back(CommonUtils::ToAnonymousIp(address));
    }
    auto res = connect(sock, addr, addrLen);
    if (res < 0) {
        if (response) {
            response->rcpExtendResponseInfo_->dnsConnErr = errno;
            if (!address.empty()) {
                response->rcpExtendResponseInfo_->connectedDnsServers.emplace_back("0");
            }
        }
    } else if (!address.empty() && response) {
        response->rcpExtendResponseInfo_->connectedDnsServers.emplace_back("1");
    }
    return res;
}

ares_ssize_t CurlRequestParser::AresRecvFrom(ares_socket_t sock, void *data, size_t dataLen, int flags,
                                             struct sockaddr *addr, ares_socklen_t *addrLen, void *userp)
{
    auto response = reinterpret_cast<Response *>(userp);
    auto res = recvfrom(sock, data, dataLen, flags, addr, addrLen);
    if (res < 0) {
        if (response) {
            response->rcpExtendResponseInfo_->dnsRecvErr = errno;
        }
    } else if (response && addrLen) {
        auto address = GetAddressBySocketAddr(addr, *addrLen);
        if (!address.empty()) {
            response->rcpExtendResponseInfo_->receivedDnsServers.emplace_back(CommonUtils::ToAnonymousIp(address));
        }
    }
    return res;
}

ares_ssize_t CurlRequestParser::AresSendV(ares_socket_t sock, const struct iovec *vec, int len, void *userp)
{
    auto res = writev(sock, vec, len);
    if (res < 0) {
        if (userp) {
            auto response = reinterpret_cast<Response *>(userp);
            response->rcpExtendResponseInfo_->dnsSendErr = errno;
        }
    }
    return res;
}

ares_socket_functions CurlRequestParser::aresSocketFunctions_ = {
    .asocket = AresOpenSocket,
    .aclose = AresCloseSocket,
    .aconnect = AresConnect,
    .arecvfrom = AresRecvFrom,
    .asendv = AresSendV,
};
#endif

#endif

enum class HiTlsConfigType {
    HITLS_CONFIG_PROXY,
    HITLS_CONFIG_SERVER
};
static constexpr const HiTlsConfigType CERTIFICATE_HITLS_PROXY = HiTlsConfigType::HITLS_CONFIG_PROXY;
static constexpr const HiTlsConfigType CERTIFICATE_HITLS_SERVER = HiTlsConfigType::HITLS_CONFIG_SERVER;
struct SingleCertificateAuthority {
    CURLoption targetHost = CURLOPT_SSL_VERIFYHOST;
    CURLoption targetCA = CURLOPT_CAINFO_BLOB;
    const char *content = nullptr; // We don't check here if it's single certificate or several
    const char *certificateSubject = nullptr;
    const char *certificateSerialNumber = nullptr;

    void SetForHandle(CURL *easy) const
    {
        curl_blob blob = {};
        blob.data = const_cast<char *>(content);
        blob.len = strlen(content);
        blob.flags = CURL_BLOB_COPY;
        curl_easy_setopt(easy, targetCA, &blob);
        curl_easy_setopt(easy, targetHost, 0L);
    }

    bool IsItYours(X509_STORE *storeToCheck) const
    {
        return CheckStore(storeToCheck, certificateSubject, certificateSerialNumber);
    }
};

static constexpr const SingleCertificateAuthority PROXY_FAKE_CA = {
    CURLOPT_PROXY_SSL_VERIFYHOST, CURLOPT_PROXY_CAINFO_BLOB,
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDiDCCAnCgAwIBAgIUfIbu2Fl2yRfHMjp3jPnZwQsG4nwwDQYJKoZIhvcNAQEL\n"
    "BQAwgYwxCzAJBgNVBAYTAlJVMRkwFwYDVQQIDBBTYWludC1QZXRlcnNidXJnMRkw\n"
    "FwYDVQQHDBBTYWludC1QZXRlcnNidXJnMSAwHgYDVQQKDBdIdWF3ZWkgVGVjaG5v\n"
    "bG9naWVzIEx0ZDEMMAoGA1UECwwDUiZEMRcwFQYDVQQDDA5IdWF3ZWkgUm9vdCBD\n"
    "QTAgFw0yMzEyMjkwNzQwMDNaGA8yMTIzMTIwNTA3NDAwM1owFzEVMBMGA1UEAwwM\n"
    "ZmFrZUZvclByb3h5MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAscFh\n"
    "B11wXp5PyWqGE0a2a4lrYgcvNRuuK/mzw9y1TRy44e+77UqSpxglPbadk0GGQI6Q\n"
    "jmbk3CCUJ1Wi0uVGiRlLL2Z5moeHnLN+mbLjtt3xhSwZgfLanwM0wHdZBSRalXnI\n"
    "peOkR3MoiMqHs4ELW09kf1COOooIAS1arFH5q8EODgs8k5/fCoiawgx7rvM6V2G9\n"
    "4m6HHqsip0rS4RY3EE9a1w3q7uLXh773n/YwsfoRNd/3elch1MRbURzO8ser3vBV\n"
    "P8NB1YnoFSYyF6szIoasnswOZQRAE3c+kraMzEyYCNL4L1hEkDt2hQOXvJIWO6Nz\n"
    "mbmIBmlWpEovt8bFmQIDAQABo1QwUjAfBgNVHSMEGDAWgBRaTirB5B1uI7SOD5ei\n"
    "aMuEm4RyODAJBgNVHRMEAjAAMAsGA1UdDwQEAwIE8DAXBgNVHREEEDAOggxmYWtl\n"
    "Rm9yUHJveHkwDQYJKoZIhvcNAQELBQADggEBAEwmj+al+eJIP83/Ug5rbYFVmlRu\n"
    "nnILNl0Sd18/faSKNuNLNUWEK8VgRs/8loTMeAnltSy63bai4fTJIEALWPvVFgbJ\n"
    "mjVsy+c7MYM1E1nAndfITAzJohRKZBaO9UQjF30ex7xr/TYOHX0rDpArme2Cj7TC\n"
    "ZkhlFrAVAyNf6DMfMdFNsevWjdOFz0nAzoDcvb27ilkwa8y4zXXYmyUjIQlBpIyX\n"
    "MCGLY1lzvE7qey26HPDi1Mnkcq0lZaYam7HbkY8OmgewcoiSXypqZnGcvUJ3DrBn\n"
    "yGToxaOr12CCNDkvs0fkLdXj9x6Ks9DEFPZvXNV0d8iZo+cbAR3B4tsuUHg=\n"
    "-----END CERTIFICATE-----\n",
    "/CN=fakeForProxy", "7C86EED85976C917C7323A778CF9D9C10B06E27C"};

static constexpr const SingleCertificateAuthority SERVER_FAKE_CA = {
    CURLOPT_SSL_VERIFYHOST, CURLOPT_CAINFO_BLOB,
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDijCCAnKgAwIBAgIUfIbu2Fl2yRfHMjp3jPnZwQsG4n0wDQYJKoZIhvcNAQEL\n"
    "BQAwgYwxCzAJBgNVBAYTAlJVMRkwFwYDVQQIDBBTYWludC1QZXRlcnNidXJnMRkw\n"
    "FwYDVQQHDBBTYWludC1QZXRlcnNidXJnMSAwHgYDVQQKDBdIdWF3ZWkgVGVjaG5v\n"
    "bG9naWVzIEx0ZDEMMAoGA1UECwwDUiZEMRcwFQYDVQQDDA5IdWF3ZWkgUm9vdCBD\n"
    "QTAgFw0yMzEyMjkwODE1MjFaGA8yMTIzMTIwNTA4MTUyMVowGDEWMBQGA1UEAwwN\n"
    "ZmFrZUZvclNlcnZlcjCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALHB\n"
    "YQddcF6eT8lqhhNGtmuJa2IHLzUbriv5s8PctU0cuOHvu+1KkqcYJT22nZNBhkCO\n"
    "kI5m5NwglCdVotLlRokZSy9meZqHh5yzfpmy47bd8YUsGYHy2p8DNMB3WQUkWpV5\n"
    "yKXjpEdzKIjKh7OBC1tPZH9QjjqKCAEtWqxR+avBDg4LPJOf3wqImsIMe67zOldh\n"
    "veJuhx6rIqdK0uEWNxBPWtcN6u7i14e+95/2MLH6ETXf93pXIdTEW1EczvLHq97w\n"
    "VT/DQdWJ6BUmMherMyKGrJ7MDmUEQBN3PpK2jMxMmAjS+C9YRJA7doUDl7ySFjuj\n"
    "c5m5iAZpVqRKL7fGxZkCAwEAAaNVMFMwHwYDVR0jBBgwFoAUWk4qweQdbiO0jg+X\n"
    "omjLhJuEcjgwCQYDVR0TBAIwADALBgNVHQ8EBAMCBPAwGAYDVR0RBBEwD4INZmFr\n"
    "ZUZvclNlcnZlcjANBgkqhkiG9w0BAQsFAAOCAQEAFYCK+PMAp11A5bflxLqf9APl\n"
    "Sxdu/oUS0mNcxwuToF/ukx4+Yy1O5rPrtiKuKmOiHfK5X6vTqFlikJQgvdZXY0Hs\n"
    "DRONJjCj0vZ0NYqsK0EYmy+RiKRU+r+vzBfe1au61OJ/D+bUsNmWVjyfnRfVZiwm\n"
    "wJ9D27NN9qPQq9aTE5oH3CyjZOFfztDtJlpqjQpHfYGktQ6vY7jS/+DhU6eoaH+7\n"
    "jDPzURK0Hb35CXfOfSlEvD3UwMrKks04S3M+oh0nVaJD2UkuCfnXZF5OLrDlP7zN\n"
    "4LTcviUspK5P086iXYhMSK40B42lsCNE+6/km9iuQfLQz+A8sKphH+BD//3cDg==\n"
    "-----END CERTIFICATE-----\n",
    "/CN=fakeForServer", "7C86EED85976C917C7323A778CF9D9C10B06E27D"};

uint32_t CurlRequestParser::SetCommonOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    // Set URL
    // https://curl.se/libcurl/c/CURLOPT_URL.html
    // The application does not have to keep the string around after setting this option.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_URL, request->url_.c_str());

    // Set method
    // https://curl.se/libcurl/c/CURLOPT_CUSTOMREQUEST.html
    // The application does not have to keep the string around after setting this option.
    // But we keep the method_ at request object, it doesn't matter
    if (!request->method_.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CUSTOMREQUEST, request->method_.c_str());
    }

    // Set options for tracing
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_RESOLVER_START_DATA, response.get());
    // https://curl.se/libcurl/c/CURLOPT_RESOLVER_START_FUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // This callback function gets called by libcurl every time before a new resolve request is started.
    // resolver_state points to a backend-specific resolver state. Currently only the ares resolver
    // backend has a resolver state. It can be used to set up any desired option on the ares channel before it is used,
    // for example setting up socket callback options.
    // reserved is reserved.
    // userdata is the user pointer set with the CURLOPT_RESOLVER_START_DATA option.
    // The callback must return 0 on success. Returning a non-zero value causes the resolve to fail.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
        curl, CURLOPT_RESOLVER_START_FUNCTION, +[](void *, void *, void *userdata) -> int {
            if (!userdata) {
                return 0;
            }
            auto resp = reinterpret_cast<Response *>(userdata);
            resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::DNS_STARTED;
            const std::string stageDns =
                CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::DNS, resp->GetRequest()->GetUrl());
            resp->GetRequest()->GetTrace().Tracepoint(stageDns);
            return 0;
        });

    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SOCKOPTDATA, response.get());

    auto sockOptFunction = SetSockOptFunction(curl);
    if (sockOptFunction != CURLE_OK) {
        return sockOptFunction;
    }

    auto optionRetErr = SetOptionRetError(curl, response);
    if (optionRetErr != CURLE_OK) {
        return optionRetErr;
    }
    // Set cookies
    auto cookiesErr = SetCookies(curl, response);
    if (cookiesErr != CURLE_OK) {
        return cookiesErr;
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetSockOptFunction(CURL *curl)
{
    // https://curl.se/libcurl/c/CURLOPT_SOCKOPTFUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // When set, this callback function gets called by libcurl when the socket has been created,
    // but before the connect call to allow applications to change specific socket options.
    // The callback's purpose argument identifies the exact purpose for this particular socket:
    // CURLSOCKTYPE_IPCXN for actively created connections or since 7.28.0 CURLSOCKTYPE_ACCEPT
    // for FTP when the connection was setup with PORT/EPSV (in earlier versions these sockets
    // were not passed to this callback).
    // Future versions of libcurl may support more purposes.
    // libcurl passes the newly created socket descriptor to the callback in the curlfd parameter
    // so additional setsockopt() calls can be done at the user's discretion.
    // The clientp pointer contains whatever user-defined value set using the CURLOPT_SOCKOPTDATA function.
    // Return CURL_SOCKOPT_OK from the callback on success. Return CURL_SOCKOPT_ERROR from the
    // callback function to signal an unrecoverable error to the library and it closes the socket and
    // returns CURLE_COULDNT_CONNECT. Alternatively, the callback function can return CURL_SOCKOPT_ALREADY_CONNECTED,
    // to tell libcurl that the socket is already connected and then libcurl does no attempt to connect.
    // This allows an application to pass in an already connected socket with CURLOPT_OPENSOCKETFUNCTION
    // and then have this function make libcurl not attempt to connect (again).
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
        curl, CURLOPT_SOCKOPTFUNCTION, +[](void *clientp, curl_socket_t sock, curlsocktype type) -> int {
            CommonUtils::FdsanSetOwnerTag(sock);
            auto now = CommonUtils::GetCurrentSteadyTimeS();
            DefaultNetworkListener::SetDefaultNetworkInfoByFd(sock, now);
            if (!clientp) {
                return CURL_SOCKOPT_OK;
            }
            auto resp = reinterpret_cast<Response *>(clientp);
            resp->rcpExtendResponseInfo_->networkInfo.networkInfoOnStreamCreated =
                DefaultNetworkListener::GetDefaultNetworkInfoInListenedResult();
            resp->rcpExtendResponseInfo_->clockTimeSecondOnStreamCreate = now;
            const std::string stageTcp =
                CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::TCP, resp->GetRequest()->GetUrl());
            resp->GetRequest()->GetTrace().Tracepoint(stageTcp);
            resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::TCP_STARTED;
            resp->rcpExtendResponseInfo_->sock = static_cast<int>(sock);
            resp->rcpExtendResponseInfo_->sockType = static_cast<int>(type);
            resp->rcpExtendResponseInfo_->reused = false;

            if (resp->request_ && resp->request_->configuration_.transferConfiguration.tcpConfiguration) {
                resp->request_->configuration_.transferConfiguration.tcpConfiguration->SetOptionToSocket(sock);
            }

            return CURL_SOCKOPT_OK;
        });
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetOptionRetError(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (response == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PREREQDATA, response.get());
    // https://curl.se/libcurl/c/CURLOPT_PREREQFUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // This function gets called by libcurl after a connection has been established or a connection has been
    // reused (including any SSL handshaking), but before any request is actually made on the connection.
    // For example, for HTTP, this callback is called once a connection has been established to the server,
    // but before a GET/HEAD/POST/etc request has been sent.
    // This function may be called multiple times if redirections are enabled and are being followed
    // (see CURLOPT_FOLLOWLOCATION).
    // The callback function must return CURL_PREREQFUNC_OK on success, or CURL_PREREQFUNC_ABORT to
    // cause the transfer to fail with result CURLE_ABORTED_BY_CALLBACK.
    // This function is passed the following arguments:
    // conn_primary_ip
    // A null-terminated pointer to a C string containing the primary IP of the remote server established with
    // this connection. For FTP, this is the IP for the control connection. IPv6 addresses are represented without
    // surrounding brackets.
    // conn_local_ip
    // A null-terminated pointer to a C string containing the originating IP for this connection.
    // IPv6 addresses are represented without surrounding brackets.
    // conn_primary_port
    // The primary port number on the remote server established with this connection.
    // For FTP, this is the port for the control connection.
    // This can be a TCP or a UDP port number depending on the protocol.
    // conn_local_port
    // The originating port number for this connection. This can be a TCP or a UDP port number depending on the
    // protocol. clientp The pointer you set with CURLOPT_PREREQDATA.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
        curl, CURLOPT_PREREQFUNCTION,
        +[](void *clientp, char *primaryIp, char *localIp, int primaryPort, int localPort) -> int {
            if (!clientp) {
                RCP_LOGE("prereq_functon clientp pointer is null");
                return CURL_PREREQFUNC_OK;
            }
            auto resp = reinterpret_cast<Response *>(clientp);
            resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::SND_STARTED;
            const std::string stage =
                CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::SENDING, resp->GetRequest()->GetUrl());
            resp->GetRequest()->GetTrace().Tracepoint(stage);
            if (primaryIp) {
                resp->dstAddr_ = primaryIp;
                resp->rcpExtendResponseInfo_->dstAddr = CommonUtils::ToAnonymousIp(primaryIp);
            }
            resp->rcpExtendResponseInfo_->dstPort = primaryPort;
            if (localIp) {
                resp->srcAddr_ = localIp;
                resp->rcpExtendResponseInfo_->srcAddr = CommonUtils::ToAnonymousIp(localIp);
                resp->rcpExtendResponseInfo_->networkInfo.rawSrcAddr = localIp;
            }
            resp->rcpExtendResponseInfo_->srcPort = localPort;
            return CURL_PREREQFUNC_OK;
        });
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetCookies(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (response == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    auto request = response->request_;
    if (request == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (!request->cookies_.ToString().empty()) {
        // https://curl.se/libcurl/c/CURLOPT_COOKIE.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_COOKIE, request->cookies_.ToString().c_str());
        // https://curl.se/libcurl/c/CURLOPT_COOKIEFILE.html
        // By passing the empty string ("") to this option, you enable the cookie engine without reading any initial
        // cookies. If you tell libcurl the file name is "-" (just a single minus sign), libcurl instead reads from
        // stdin.
        // The application does not have to keep the string around after setting this option.
        // Setting CURLOPT_COOKIEFILE to a non-existing file will enable libcurl's "cookie engine" with a blank cookie
        // storage (in memory) to begin with. It will then receive incoming cookies and send matching outgoing cookies
        // accordingly using the cookies it has in memory.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_COOKIEFILE, "");
    }
    auto rangeStr = request->transferRange_.ToHeaderString();
    if (!rangeStr.empty()) {
        /*
         * Pass a NULL to this option to disable the use of ranges.
         * The application does not have to keep the string around after setting this option.
         * */
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_RANGE, rangeStr.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetMethodOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->method_ == HttpMethod::GET) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPGET, 1L);
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->method_ == HttpMethod::HEAD) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_NOBODY, 1L);
        return static_cast<uint32_t>(CURLE_OK);
    }

    // Do nothing with TRACE, OPTIONS, PATCH, POST, PUT, DELETE
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetContentOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->content_ == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->content_->GetType() == typeid(GetDataExtCallback)) {
        return CurlGetDataCallbackContent::SetForHandle(curl, response);
    }
    if (request->content_->GetType() == typeid(std::shared_ptr<std::string>)) {
        return CurlStringContent::SetForHandle(curl, response);
    }
    if (request->content_->GetType() == typeid(std::shared_ptr<Form>)) {
        return CurlFormContent::SetForHandle(curl, response);
    }
    if (request->content_->GetType() == typeid(std::shared_ptr<MultipartForm>)) {
        return CurlMultipartFormContent::SetForHandle(curl, response);
    }

    return Error::InvalidContentType;
}

uint32_t CurlRequestParser::SetHeaderOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    constexpr const auto defaultUserAgent = "libcurl-agent/1.0";
    auto request = response->request_;

    // Set default user-agent header. user-agent header set by user will override it
    if (request->configuration_.transferConfiguration.setDefaultHTTPHeaders) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_USERAGENT, defaultUserAgent);
    }

    if (!request->headers_) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    if (auto headers = CurlParseHeader(request->headers_)) {
        // https://curl.se/libcurl/c/CURLOPT_HTTPHEADER.html
        // When this option is passed to curl_easy_setopt, libcurl does not copy the entire list so you must
        // keep it around until you no longer use this handle for a transfer before you call curl_slist_free_all
        // on the list. So we keep the headers as share_ptr in request->headers_->data
        response->headerList_ = headers;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPHEADER, headers.get());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

curl_socket_t CurlRequestParser::OpenSocket(void *user, curlsocktype purpose, curl_sockaddr *address)
{
    auto response = reinterpret_cast<Response *>(user);
    if (!response) {
        return CURL_SOCKET_BAD;
    }
    auto request = response->request_;
    if (!request) {
        return CURL_SOCKET_BAD;
    }
    if (!request->configuration_.transferConfiguration.openSocket) {
        return CURL_SOCKET_BAD;
    }
    if (!address) {
        return CURL_SOCKET_BAD;
    }
    if (address->addrlen > sizeof(sockaddr_storage)) {
        return CURL_SOCKET_BAD;
    }
    auto socketPurpose = ConvertCurlSocketPurpose(purpose);
    auto family = address->family;
    auto type = address->socktype;
    auto protocol = address->protocol;
    sockaddr_storage storage{};
    if (memcpy_s(&storage, sizeof(storage), address, address->addrlen) != EOK) {
        return CURL_SOCKET_BAD;
    }
    return request->configuration_.transferConfiguration.openSocket(family, type, protocol, storage, socketPurpose);
}

curl_socket_t CurlRequestParser::OpenMPTCPSocket(void *user, curlsocktype purpose, struct curl_sockaddr *addr)
{
    if (!addr || addr->protocol == IPPROTO_UDP) {
        return CURL_SOCKET_BAD;
    }
    curl_socket_t sockfd = socket(addr->family, addr->socktype, IPPROTO_MPTCP);
    if (sockfd < 0) {
        sockfd = socket(addr->family, addr->socktype, IPPROTO_TCP);
        if (sockfd < 0) {
            RCP_LOGE("Failed to open socket: %{public}d, errno: %{public}d", sockfd, errno);
            return -1;
        }
    } else {
        RCP_LOGD("OpenMPTCPSocket is successfully.");
    }
    return sockfd;
}
uint32_t CurlRequestParser::SetTransferConfiguration(CURL *curl, const std::shared_ptr<Response> &response)
{
#ifndef NODE_RCP
    bool ipv6Enable = NetSysIsIpv6Enable(0);
    bool ipv4Enable = NetSysIsIpv4Enable(0);
    if (!ipv6Enable) {
        response->rcpExtendResponseInfo_->supportIPv6 = false;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
    } else if (!ipv4Enable) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V6);
    } else {
        RCP_LOGD("Both IPv4 and IPv6 are supported.");
    }
#endif
    auto request = response->request_;
    // transferConfiguration.transferRange is set in Header, so do not add here

    // https://curl.se/libcurl/c/CURLOPT_ACCEPT_ENCODING.html
    // The application does not have to keep the string around after setting this option.
    // This is not in application, we add it automatically
    // To aid applications not having to bother about what specific algorithms this particular libcurl build supports,
    // libcurl allows a zero-length string to be set ("") to ask for an Accept-Encoding: header to be used that contains
    // all built-in supported encodings.
    if (request->configuration_.transferConfiguration.setDefaultHTTPHeaders) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_ACCEPT_ENCODING, "");
    }

    if (request->configuration_.transferConfiguration.autoRedirect) {
        // https://curl.se/libcurl/c/CURLOPT_FOLLOWLOCATION.html
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_FOLLOWLOCATION, 1L);
        // https://curl.se/libcurl/c/CURLOPT_MAXREDIRS.html
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_MAXREDIRS,
                                                  request->configuration_.transferConfiguration.maxAutoRedirects);
    }

    const auto &timeout = request->configuration_.transferConfiguration.timeout;
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_TIMEOUT_MS, timeout.transferMs);
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CONNECTTIMEOUT_MS, timeout.connectMs);
    if (request->IsConnectOnly()) {
#ifdef USE_ARES
        CURLcode connectOnlyRet = curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY_FOR_HTTP_REUSE, 1L);
        if (connectOnlyRet != CURLE_OK) {
            RCP_LOGE("CURLOPT_CONNECT_ONLY_FOR_HTTP_REUSE failed: %{public}d, fallback CONNECT_ONLY",
                     connectOnlyRet);
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CONNECT_ONLY, 1L);
        }
#else
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CONNECT_ONLY, 1L);
#endif
    }
    if (!request->configuration_.transferConfiguration.specifiedInterface.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_INTERFACE, request->configuration_.transferConfiguration.specifiedInterface.c_str());
    }
    if (!request->configuration_.transferConfiguration.dnsSpecifiedInterface.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_DNS_INTERFACE, request->configuration_.transferConfiguration.dnsSpecifiedInterface.c_str());
    }
    if (request->configuration_.transferConfiguration.openSocket) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_OPENSOCKETFUNCTION, OpenSocket);
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_OPENSOCKETDATA, response.get());
    } else if (request->configuration_.transferConfiguration.pathPreference == PathPreference::MPTCP) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_OPENSOCKETFUNCTION, OpenMPTCPSocket);
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_OPENSOCKETDATA, response.get());
    }

    if (request->configuration_.transferConfiguration.connectionReusePolicy == ConnectionReusePolicy::BALANCED) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_BALANCED_CONNECTION, 1L);
    } else if (
        request->configuration_.transferConfiguration.connectionReusePolicy == ConnectionReusePolicy::FORBIDDEN) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_FRESH_CONNECT, 1L);
    }
    return SetHTTP3Support(curl, request);
}

uint32_t CurlRequestParser::SetHTTP3Support(CURL *curl, const std::shared_ptr<Request> &request)
{
#if !defined NODE_RCP && !defined EMULATOR
    const auto &config = request->configuration_.transferConfiguration;
    const auto selectedVersion = config.httpVersionToSelect;
    switch (selectedVersion) {
        case HttpVersionToSelect::HTTP1_0:
            RCP_LOGI("User request HTTP1_0");
            curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_0);
            break;
        case HttpVersionToSelect::HTTP1_1:
            RCP_LOGI("User request HTTP1_1");
            curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
            break;
        case HttpVersionToSelect::HTTP2:
            RCP_LOGI("User request HTTP2");
            curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2);
            break;
        case HttpVersionToSelect::HTTP3:
            RCP_LOGI("User request HTTP3");
            curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_3);
            break;
        default:
            break;
    }
#endif
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetTracingConfiguration(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    // https://curl.se/libcurl/c/CURLOPT_VERBOSE.html
    // Set the onoff parameter to 1 to make the library display a lot of verbose information about its operations on
    // this handle. Useful for libcurl and/or protocol debugging and understanding.
    // The verbose information is sent to stderr, or the stream set with CURLOPT_STDERR.
    // You hardly ever want this enabled in production use,
    // you almost always want this used when you debug/report problems.
    // To also get all the protocol data sent and received, consider using the CURLOPT_DEBUGFUNCTION.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_VERBOSE, 1L);

    return static_cast<uint32_t>(CURLE_OK);

    // lowLevelTracing is used in curl_request_proxy, do not set here
}

uint32_t CurlRequestParser::SetDnsConfiguration(CURL *curl, const std::shared_ptr<Response> &response)
{
    SET_OPTIONS_WRAPPER(curl, response, SetDnsOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetDnsOverHttpsOptions);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetTlsRangeOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    const auto &tlsRange = response->request_->configuration_.securityConfiguration.tlsRangeOptions;
    const auto minTlsVersionRange = ConvertTlsVersion(tlsRange->min);
    const auto maxTlsVersionRange = ConvertTlsVersion(tlsRange->max);
    unsigned long tlsVersion = CURL_SSLVERSION_DEFAULT;
    if (minTlsVersionRange.min.has_value()) {
        tlsVersion |= static_cast<unsigned long>(minTlsVersionRange.min.value());
    }
    if (maxTlsVersionRange.max.has_value()) {
        tlsVersion |= static_cast<unsigned long>(maxTlsVersionRange.max.value());
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLVERSION, static_cast<long>(tlsVersion));
    const auto &cipherSuite = tlsRange->cipherSuite;
    const auto cipherSuiteString = ConvertCipherSuiteToCipherString(cipherSuite);
    const auto &normalString = cipherSuiteString.ciperSuiteString;
    const auto &tlsV13String = cipherSuiteString.tlsV13CiperSuiteString;
    if (!normalString.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CIPHER_LIST, normalString.c_str());
    }
    if (!tlsV13String.empty() && IsBuiltWithOpenSSL()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_TLS13_CIPHERS, tlsV13String.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetTlsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    const auto &tlsOption = request->configuration_.securityConfiguration.tlsOption;
    const auto tlsVersionRange = ConvertTlsVersion(tlsOption.tlsVersion);
    unsigned long tlsVersion = CURL_SSLVERSION_DEFAULT;
    if (tlsVersionRange.min.has_value()) {
        tlsVersion |= static_cast<unsigned long>(tlsVersionRange.min.value());
    }
    if (tlsVersionRange.max.has_value()) {
        tlsVersion |= static_cast<unsigned long>(tlsVersionRange.max.value());
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLVERSION, static_cast<long>(tlsVersion));
    const auto &cipherSuite = tlsOption.cipherSuite;
    const auto cipherSuiteString = ConvertCipherSuiteToCipherString(cipherSuite);
    const auto &normalString = cipherSuiteString.ciperSuiteString;
    const auto &tlsV13String = cipherSuiteString.tlsV13CiperSuiteString;
    if (!normalString.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CIPHER_LIST, normalString.c_str());
    }
    if (!tlsV13String.empty() && IsBuiltWithOpenSSL()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_TLS13_CIPHERS, tlsV13String.c_str());
    }

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetPriorityTlsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    auto code = static_cast<uint32_t>(CURLE_OK);
    if (request->configuration_.securityConfiguration.tlsRangeOptions.has_value()) {
        code = SetTlsRangeOptions(curl, response);
    } else {
        code = SetTlsOptions(curl, response);
    }
    return code;
}

uint32_t CurlRequestParser::SetCertPinnerOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (response == nullptr) {
        RCP_LOGE("response is nullptr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
    auto request = response->request_;
    if (request == nullptr) {
        RCP_LOGE("request is nullptr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
    const auto &certificatePinning = request->configuration_.securityConfiguration.certificatePinning;
    auto publicKey = GetCurlStylePublicKey(certificatePinning);
    if (publicKey.empty()) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PINNEDPUBLICKEY, publicKey.c_str());
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetTLCPSecurity(CURL *curl, const SecurityConfiguration &securityConfiguration)
{
#ifdef USE_OPENHITLS
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLCPv1_1);
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLCERTTYPE,
        securityConfiguration.certificateEnc.GetCertTypeString().c_str());
    if (!securityConfiguration.certificateEnc.filePath.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLENCCERT,
            securityConfiguration.certificateEnc.filePath.c_str());
    }
    if (!securityConfiguration.certificateEnc.key.Empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLENCKEY,
            securityConfiguration.certificateEnc.key.data.c_str());
    }
    if (!securityConfiguration.certificateEnc.keyPassword.Empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_KEYPASSWD,
            securityConfiguration.certificateEnc.keyPassword.data.c_str());
    }
#endif
    return static_cast<uint32_t>(CURLE_OK);
}
uint32_t CurlRequestParser::SetSecurityLayerType(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (response == nullptr) {
        RCP_LOGE("response is nullptr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
    auto request = response->request_;
    if (request == nullptr) {
        RCP_LOGE("request is nullptr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
#ifndef USE_OPENHITLS
    return request->configuration_.securityConfiguration.securityLayerType ==
        SecurityLayerType::TLCP ? Error::EmulatorNotSupport : static_cast<uint32_t>(CURLE_OK);
#else
    const auto &securityConfiguration = request->configuration_.securityConfiguration;
    if (securityConfiguration.securityLayerType != SecurityLayerType::TLCP) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    response->rcpExtendResponseInfo_->securityLayerType = "tlcp";
    return SetTLCPSecurity(curl, securityConfiguration);
#endif
}
uint32_t CurlRequestParser::SetSecurityConfiguration(CURL *curl, const std::shared_ptr<Response> &response)
{
    SET_OPTIONS_WRAPPER(curl, response, SetAuthOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetCaOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetCertOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetPriorityTlsOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetCertPinnerOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetSecurityLayerType);
    return static_cast<uint32_t>(CURLE_OK);
}

#ifdef USE_OPENHITLS
bool IsTLCPRemoteValidationSystem(const SecurityConfiguration &securityConfiguration)
{
    return !securityConfiguration.skipCertificatesValidation &&
           securityConfiguration.certificateAuthority.content.empty() &&
           securityConfiguration.certificateAuthority.filePath.empty() &&
           securityConfiguration.certificateAuthority.folderPath.empty() &&
           !securityConfiguration.validationCallback;
}
bool HasTLCPCustomCA(const SecurityConfiguration &securityConfiguration)
{
    return !securityConfiguration.certificateAuthority.content.empty() ||
           !securityConfiguration.certificateAuthority.folderPath.empty();
}
bool HasTLCPInvalidCertificate(const SecurityConfiguration &securityConfiguration)
{
    bool hasSignCertContent = !securityConfiguration.certificate.content.empty() ||
                              securityConfiguration.certificate.type != CertType::PEM;
    bool hasEncCertContent = !securityConfiguration.certificateEnc.content.empty() ||
                             securityConfiguration.certificateEnc.type != CertType::PEM;
    return hasSignCertContent || hasEncCertContent || securityConfiguration.certificatePinning.size() > 0;
}
bool HasTLCPInvalidTLSOptions(const SecurityConfiguration &securityConfiguration)
{
    return securityConfiguration.tlsRangeOptions.has_value() ||
           securityConfiguration.tlsOption.tlsVersion != TlsVersion::DEFAULT;
}
#endif
uint32_t CurlRequestParser::CheckTLCPIsValid(CURL *curl, const std::shared_ptr<Response> &response)
{
#ifdef USE_OPENHITLS
    auto request = response->request_;
    if (!request) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->configuration_.proxyConfiguration.proxyType == ProxyType::CUSTOM) {
        const auto &webProxy = request->configuration_.proxyConfiguration.customProxy;
        if (webProxy.securityConfiguration.securityLayerType == SecurityLayerType::TLCP) {
            RCP_LOGE("Custom Proxy could not be TLCP");
            return static_cast<uint32_t>(Error::InvalidParameter);
        }
    }
    const auto &securityConfiguration = request->configuration_.securityConfiguration;
    if (securityConfiguration.securityLayerType != SecurityLayerType::TLCP) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (IsTLCPRemoteValidationSystem(securityConfiguration)) {
        RCP_LOGE("TLCP does not support system remote validation");
        return static_cast<uint32_t>(Error::InvalidParameter);
    }
    if (HasTLCPCustomCA(securityConfiguration)) {
        RCP_LOGE("TLCP does not support custom CA content or folder");
        return static_cast<uint32_t>(Error::InvalidParameter);
    }
    if (HasTLCPInvalidCertificate(securityConfiguration)) {
        RCP_LOGE("TLCP only supports PEM certificate content without data");
        return static_cast<uint32_t>(Error::InvalidParameter);
    }
    if (HasTLCPInvalidTLSOptions(securityConfiguration)) {
        RCP_LOGE("TLCP does not support custom TLS options");
        return static_cast<uint32_t>(Error::InvalidParameter);
    }
#else
    (void)curl;
#endif
    return static_cast<uint32_t>(CURLE_OK);
}
uint32_t CurlRequestParser::SetConfigurationOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    SET_OPTIONS_WRAPPER(curl, response, CheckTLCPIsValid);
    SET_OPTIONS_WRAPPER(curl, response, SetTransferConfiguration);
    SET_OPTIONS_WRAPPER(curl, response, SetTracingConfiguration);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyConfiguration);
    SET_OPTIONS_WRAPPER(curl, response, SetDnsConfiguration);
    SET_OPTIONS_WRAPPER(curl, response, SetSecurityConfiguration);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyTlsRangeOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    const auto &tlsRange =
        response->request_->configuration_.proxyConfiguration.customProxy.securityConfiguration.tlsRangeOptions;
    const auto minTlsVersionRange = ConvertTlsVersion(tlsRange->min);
    const auto maxTlsVersionRange = ConvertTlsVersion(tlsRange->max);
    unsigned long tlsVersion = CURL_SSLVERSION_DEFAULT;
    if (minTlsVersionRange.min.has_value()) {
        tlsVersion |= static_cast<unsigned long>(minTlsVersionRange.min.value());
    }
    if (maxTlsVersionRange.max.has_value()) {
        tlsVersion |= static_cast<unsigned long>(maxTlsVersionRange.max.value());
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSLVERSION, static_cast<long>(tlsVersion));
    const auto &cipherSuite = tlsRange->cipherSuite;
    const auto cipherSuiteString = ConvertCipherSuiteToCipherString(cipherSuite);
    const auto &normalString = cipherSuiteString.ciperSuiteString;
    const auto &tlsV13String = cipherSuiteString.tlsV13CiperSuiteString;
    if (!normalString.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSL_CIPHER_LIST, normalString.c_str());
    }
    if (!tlsV13String.empty() && IsBuiltWithOpenSSL()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_TLS13_CIPHERS, tlsV13String.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyTlsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    const auto &tlsOption = request->configuration_.proxyConfiguration.customProxy.securityConfiguration.tlsOption;
    const auto tlsVersionRange = ConvertTlsVersion(tlsOption.tlsVersion);
    unsigned long tlsVersion = CURL_SSLVERSION_DEFAULT;
    if (tlsVersionRange.min.has_value()) {
        tlsVersion |= static_cast<unsigned long>(tlsVersionRange.min.value());
    }
    if (tlsVersionRange.max.has_value()) {
        tlsVersion |= static_cast<unsigned long>(tlsVersionRange.max.value());
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSLVERSION, static_cast<long>(tlsVersion));
    const auto &cipherSuite = tlsOption.cipherSuite;
    const auto cipherSuiteString = ConvertCipherSuiteToCipherString(cipherSuite);
    const auto &normalString = cipherSuiteString.ciperSuiteString;
    const auto &tlsV13String = cipherSuiteString.tlsV13CiperSuiteString;
    if (!normalString.empty()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSL_CIPHER_LIST, normalString.c_str());
    }
    if (!tlsV13String.empty() && IsBuiltWithOpenSSL()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_TLS13_CIPHERS, tlsV13String.c_str());
    }

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetPriorityProxyTlsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    auto code = static_cast<uint32_t>(CURLE_OK);
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.tlsRangeOptions.has_value()) {
        code = SetProxyTlsRangeOptions(curl, response);
    } else {
        code = SetProxyTlsOptions(curl, response);
    }
    return code;
}

uint32_t CurlRequestParser::SetProxyCertPinnerOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    const auto &certificatePinning =
        request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificatePinning;
    auto publicKey = GetCurlStylePublicKey(certificatePinning);
    if (publicKey.empty()) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_PINNEDPUBLICKEY, publicKey.c_str());
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyConfiguration(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.proxyConfiguration.proxyType == ProxyType::NO_PROXY) {
        response->rcpExtendResponseInfo_->proxyType = "no-proxy";
        return static_cast<uint32_t>(CURLE_OK);
    }
    const auto &proxyUrl = request->configuration_.proxyConfiguration.customProxy.url;
    if (request->configuration_.proxyConfiguration.proxyType != ProxyType::CUSTOM || proxyUrl.empty()) {
        SET_OPTIONS_WRAPPER(curl, response, SetSystemProxyOptions);
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->configuration_.proxyConfiguration.customProxy.MatchExclusion(request->url_)) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    // https://curl.se/libcurl/c/CURLOPT_PROXY.html
    // The application does not have to keep the string around after setting this option.
    // Why we do not set CURLOPT_PROXYPORT?
    // Port will be set in UrlOrString if the type is url
    // port is uin16_t, and we do not know how to set the default value for port in WebProxy
    // We devide to let curl to decide it
    // https://curl.se/libcurl/c/CURLOPT_PROXYPORT.html
    // https://curl.se/libcurl/c/CURLOPT_HTTPPROXYTUNNEL.html
    // When you tell the library to use an HTTP proxy, libcurl transparently converts operations to HTTP even if you
    // specify an FTP URL etc. This may have an impact on what other features of the library you can use, such as
    // CURLOPT_QUOTE and similar FTP specifics that do not work unless you tunnel through the HTTP proxy. Such tunneling
    // is activated with CURLOPT_HTTPPROXYTUNNEL.
    response->rcpExtendResponseInfo_->proxyType = "custom";
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY, proxyUrl.c_str());
    SET_OPTIONS_WRAPPER(curl, response, SetProxyTunnelOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyTypeOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyAuthOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyCaOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyCertOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetPriorityProxyTlsOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetProxyCertPinnerOptions);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyTunnelOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    const auto &proxySettings = request->configuration_.proxyConfiguration.customProxy;

    // https://curl.se/libcurl/c/CURLOPT_HTTPPROXYTUNNEL.html
    if (proxySettings.createTunnel == ProxyTunnelMode::ALWAYS) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPPROXYTUNNEL, 1L);
        return static_cast<uint32_t>(CURLE_OK);
    }

    auto curlTunnelValue = (request->url_.find("https://") != std::string::npos) ? 1L : 0L;
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPPROXYTUNNEL, curlTunnelValue);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyTypeOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    // https://curl.se/libcurl/c/CURLOPT_PROXYTYPE.html
    if (request->configuration_.proxyConfiguration.customProxy.url.find("https://") != std::string::npos) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYTYPE, CURLPROXY_HTTPS);
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->configuration_.proxyConfiguration.customProxy.url.find("http://") != std::string::npos) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYTYPE, CURLPROXY_HTTP);
        return static_cast<uint32_t>(CURLE_OK);
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyAuthOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    long authType = CURLAUTH_ANY;
    const auto &authentication =
        request->configuration_.proxyConfiguration.customProxy.securityConfiguration.serverAuthentication;
    switch (authentication.authenticationType) {
        case AuthenticationType::BASIC:
            authType = CURLAUTH_BASIC;
            break;
        case AuthenticationType::NTLM:
            authType = CURLAUTH_NTLM;
            break;
        case AuthenticationType::DIGEST:
            authType = CURLAUTH_DIGEST;
            break;
        case AuthenticationType::AUTO:
        default:
            break;
    }
    const auto &username = authentication.credential.username;
    const auto &password = authentication.credential.password;
    if (!username.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXYUSERNAME.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYUSERNAME, username.data.c_str());
        // https://curl.se/libcurl/c/CURLOPT_PROXYAUTH.html
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYAUTH, authType);
    }
    if (!password.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXYPASSWORD.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYPASSWORD, password.data.c_str());
    }

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyCaOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.skipCertificatesValidation) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSL_VERIFYHOST, 0L);
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSL_VERIFYPEER, 0L);
        return static_cast<uint32_t>(CURLE_OK);
    }
    // They are all empty, use system ca
    SET_OPTIONS_WRAPPER(curl, response, SetProxySystemCaOptions);

    // API level certificate
    // priority: content > filePath > folderPath
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificateAuthority.content
             .empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_CAINFO_BLOB.html
        curl_blob blob = {};
        blob.data = const_cast<char *>(request->configuration_.proxyConfiguration.customProxy.securityConfiguration
                                           .certificateAuthority.content.c_str());
        blob.len = request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificateAuthority
                       .content.size();
        blob.flags = CURL_BLOB_COPY;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAINFO_BLOB, &blob);
    }

    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificateAuthority.filePath
             .empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_CAINFO.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAINFO,
                                                  request->configuration_.proxyConfiguration.customProxy
                                                      .securityConfiguration.certificateAuthority.filePath.c_str());
    } else {
        // if you want to use CURLOPT_PROXY_CAPATH, you need to ser CURLOPT_PROXY_CAINFO to nullptr
        // but we already set CURLOPT_PROXY_CAINFO in SetProxySystemCaOptions, so do not do anything here
    }

    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificateAuthority.folderPath
             .empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAPATH,
                                                  request->configuration_.proxyConfiguration.customProxy
                                                      .securityConfiguration.certificateAuthority.folderPath.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxySystemCaOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    auto appCaDir = GetApplicationCaDir(request->configuration_.proxyConfiguration.customProxy.url);
    if (!appCaDir.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAPATH, appCaDir.c_str());
    } else {
        auto systemCaDir = GetSystemCaDir();
        // https://curl.se/libcurl/c/CURLOPT_PROXY_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAPATH, systemCaDir.c_str());
    }
    // https://curl.se/libcurl/c/CURLOPT_PROXY_CAINFO.html
    // The application does not have to keep the string around after setting this option.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_CAINFO, nullptr);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetProxyCertOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.content.empty() &&
        request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.filePath.empty()) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    // priority: content > filePath
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.content.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_SSLCERT_BLOB.html
        curl_blob blob = {};
        blob.data = const_cast<char *>(
            request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.content.c_str());
        blob.len =
            request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.content.size();
        blob.flags = CURL_BLOB_COPY;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSLCERT_BLOB, &blob);
    }
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.filePath.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_SSLCERT.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_PROXY_SSLCERT,
            request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.filePath.c_str());
    }
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.key.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_SSLKEY.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_PROXY_SSLKEY,
            request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.key.data.c_str());
    }
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.keyPassword.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_KEYPASSWD.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_KEYPASSWD,
                                                  request->configuration_.proxyConfiguration.customProxy
                                                      .securityConfiguration.certificate.keyPassword.data.c_str());
    }
    auto type =
        request->configuration_.proxyConfiguration.customProxy.securityConfiguration.certificate.GetCertTypeString();
    if (!type.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PROXY_SSLCERTTYPE.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY_SSLCERTTYPE, type.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetSystemProxyOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (!response->shouldUseDefaultProxy_) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    auto request = response->request_;
#ifdef USE_NETMANAGER_PROXY
    auto &receiver = SystemProxyReceiver::GetProxyReceiver();
    auto httpProxy = receiver.GetProxy();
    if (!httpProxy.has_value()) {
        auto code = SystemProxyReceiver::GetErrCode();
        response->rcpExtendResponseInfo_->proxyError = code;
        // https://curl.se/libcurl/c/curl_easy_cleanup.html
        return Error::GetSystemProxyFailed;
    }
    auto host = httpProxy->GetHost();
    auto port = httpProxy->GetPort();
    if (host.empty() || CommonUtils::IsHostNameExcluded(request->url_, httpProxy->GetExclusionList())) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    auto curlTunnelValue = (request->url_.find("https://") != std::string::npos) ? 1L : 0L;
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPPROXYTUNNEL, curlTunnelValue);
    response->rcpExtendResponseInfo_->proxyType = "system";
    response->rcpExtendResponseInfo_->proxyUpdateTimeMs = receiver.GetProxyUpdateTime();
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXY, host.c_str());
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYPORT, port);
    if (host.find("https://") != std::string::npos) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYTYPE, CURLPROXY_HTTPS);
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (host.find("http://") != std::string::npos) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PROXYTYPE, CURLPROXY_HTTP);
        return static_cast<uint32_t>(CURLE_OK);
    }
    return static_cast<uint32_t>(CURLE_OK);
#else
    (void)curl;
    return static_cast<uint32_t>(CURLE_OK);
#endif
}

uint32_t CurlRequestParser::SetAuthOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    long authType = CURLAUTH_ANY;
    const auto &authentication = request->configuration_.securityConfiguration.serverAuthentication;
    switch (authentication.authenticationType) {
        case AuthenticationType::BASIC:
            authType = CURLAUTH_BASIC;
            break;
        case AuthenticationType::NTLM:
            authType = CURLAUTH_NTLM;
            break;
        case AuthenticationType::DIGEST:
            authType = CURLAUTH_DIGEST;
            break;
        case AuthenticationType::AUTO:
        default:
            break;
    }
    const auto &username = authentication.credential.username;
    const auto &password = authentication.credential.password;
    if (!username.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_HTTPAUTH.html
        // CURLAUTH_ANY
        // This is a convenience macro that sets all bits and thus makes libcurl pick any it finds suitable. libcurl
        // automatically selects the one it finds most secure.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HTTPAUTH, authType);
        // https://curl.se/libcurl/c/CURLOPT_USERPWD.html
        // Pass a char * as parameter, pointing to a null-terminated login details string for the connection. The format
        // of which is: [user name]:[password].
        // "clark:kent"
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_USERNAME, username.data.c_str());
    }
    if (!password.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_PASSWORD.html
        // The application does not have to keep the string around after setting this option.
        // "clark"
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_PASSWORD, password.data.c_str());
    }

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetDnsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
#ifdef CURL_USE_ARES
    curl_ares_socket_functions functions = {
        .functions = &aresSocketFunctions_,
        .userp = response.get(),
    };
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_ARES_SOCKET_FUNCTION, &functions);
#endif
    auto request = response->request_;
    if (response->FromDefaultSession()) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_DNS_CACHE_TIMEOUT, 0);
    }
    if (request->configuration_.dnsConfiguration.dnsRules == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->configuration_.dnsConfiguration.dnsRules->GetType() == typeid(DnsServers)) {
        // https://curl.se/libcurl/c/CURLOPT_DNS_SERVERS.html
        // The application does not have to keep the string around after setting this option.
        auto s = request->configuration_.dnsConfiguration.dnsRules->ToDnsServers().ToString();
        if (!s.empty()) {
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_DNS_SERVERS, s.c_str());
        }
        return static_cast<uint32_t>(CURLE_OK);
    }

    return SetDnsRuleOptions(curl, response);
}

uint32_t CurlRequestParser::SetDnsRuleOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.dnsConfiguration.dnsRules->GetType() == typeid(StaticDnsRule)) {
        std::shared_ptr<curl_slist> resolve;
        if (request->configuration_.dnsConfiguration.happyEyeballOnDnsRule) {
            resolve = CurlParseStaticDnsRuleHappyEyeball(request->configuration_.dnsConfiguration.dnsRules,
                                                         response->rcpExtendResponseInfo_->dnsRuleValidate);
        } else {
            resolve = CurlParseStaticDnsRule(request->configuration_.dnsConfiguration.dnsRules,
                                             response->rcpExtendResponseInfo_->dnsRuleValidate);
        }
        if (resolve) {
            // https://curl.se/libcurl/c/CURLOPT_RESOLVE.html
            response->dnsRule_ = resolve;
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_RESOLVE, resolve.get());
        }
        return static_cast<uint32_t>(CURLE_OK);
    }
    if (request->configuration_.dnsConfiguration.dnsRules->GetType() == typeid(DynamicDnsRule)) {
        std::shared_ptr<curl_slist> resolve;
        if (request->configuration_.dnsConfiguration.happyEyeballOnDnsRule) {
            resolve =
                CurlParseDynamicDnsRuleHappyEyeball(request->url_, request->configuration_.dnsConfiguration.dnsRules,
                                                    response->rcpExtendResponseInfo_->dnsRuleValidate);
        } else {
            resolve = CurlParseDynamicDnsRule(request->url_, request->configuration_.dnsConfiguration.dnsRules,
                                              response->rcpExtendResponseInfo_->dnsRuleValidate);
        }
        if (resolve) {
            // https://curl.se/libcurl/c/CURLOPT_RESOLVE.html
            response->dnsRule_ = resolve;
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_RESOLVE, resolve.get());
        }
        return static_cast<uint32_t>(CURLE_OK);
    }

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetCaOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.securityConfiguration.skipCertificatesValidation) {
        /*
         * So many options here, so we do not explain for each one
         * We disable all verifications
         * */
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        return static_cast<uint32_t>(CURLE_OK);
    }
    // They are all empty, use system ca
    SET_OPTIONS_WRAPPER(curl, response, SetSystemCaOptions);

    // API level certificate
    // priority: content > filePath > folderPath
    if (!request->configuration_.securityConfiguration.certificateAuthority.content.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_CAINFO_BLOB.html
        // Pass a pointer to a curl_blob structure, which contains information (pointer and size) about a memory block
        // with binary data of PEM encoded content holding one or more certificates to verify the HTTPS server with.
        // Actually, the libcurl doc did not say should we keep the memory of content, so we keep it
        curl_blob blob = {};
        blob.data =
            const_cast<char *>(request->configuration_.securityConfiguration.certificateAuthority.content.c_str());
        blob.len = request->configuration_.securityConfiguration.certificateAuthority.content.size();
        blob.flags = CURL_BLOB_COPY;
        response->rcpExtendResponseInfo_->selfDefinedCaBlob = true;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CAINFO_BLOB, &blob);
    }

    if (!request->configuration_.securityConfiguration.certificateAuthority.filePath.empty()) {
        response->rcpExtendResponseInfo_->selfDefinedCaFile = true;
        // https://curl.se/libcurl/c/CURLOPT_CAINFO.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_CAINFO, request->configuration_.securityConfiguration.certificateAuthority.filePath.c_str());
    } else {
        // if you want to use CURLOPT_CAPATH, you need to ser CURLOPTY_CAINFO to nullptr
        // but we already set CURLOPTY_CAINFO in SetProxySystemCaOptions, so do not do anything here
    }

    if (!request->configuration_.securityConfiguration.certificateAuthority.folderPath.empty()) {
        response->rcpExtendResponseInfo_->selfDefinedCaPath = true;
        // https://curl.se/libcurl/c/CURLOPT_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_CAPATH,
            request->configuration_.securityConfiguration.certificateAuthority.folderPath.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetDnsOverHttpsOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    const auto &url = request->configuration_.dnsConfiguration.dnsOverHttps.url;
    if (!url.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_DOH_URL.html
        // Returns CURLE_OK on success or CURLE_OUT_OF_MEMORY if there was insufficient heap space.
        // So we guess the url will be copied
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_DOH_URL, url.c_str());
        if (request->configuration_.dnsConfiguration.dnsOverHttps.skipCertificatesValidation) {
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_DOH_SSL_VERIFYHOST, 0L);
            CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_DOH_SSL_VERIFYPEER, 0L);
        }
    }
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetSystemCaOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    auto appCaDir = GetApplicationCaDir(request->url_);
    if (!appCaDir.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CAPATH, appCaDir.c_str());
    } else {
        auto systemCaDir = GetSystemCaDir();
        // https://curl.se/libcurl/c/CURLOPT_CAPATH.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CAPATH, systemCaDir.c_str());
    }
    // https://curl.se/libcurl/c/CURLOPT_CAINFO.html
    // The application does not have to keep the string around after setting this option.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_CAINFO, nullptr);
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlRequestParser::SetCertOptions(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request->configuration_.securityConfiguration.alwaysGetIssuerName) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_GET_ISSUER_NAME, 1L);
    }
    if (request->configuration_.securityConfiguration.certificate.content.empty() &&
        request->configuration_.securityConfiguration.certificate.filePath.empty()) {
        return static_cast<uint32_t>(CURLE_OK);
    }

    // priority: content > filePath
    if (!request->configuration_.securityConfiguration.certificate.content.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_SSLCERT_BLOB.html
        curl_blob blob = {};
        blob.data = const_cast<char *>(request->configuration_.securityConfiguration.certificate.content.c_str());
        blob.len = request->configuration_.securityConfiguration.certificate.content.size();
        blob.flags = CURL_BLOB_COPY;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLCERT_BLOB, &blob);
    }
    if (!request->configuration_.securityConfiguration.certificate.filePath.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_SSLCERT.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_SSLCERT, request->configuration_.securityConfiguration.certificate.filePath.c_str());
    }
    if (!request->configuration_.securityConfiguration.certificate.key.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_SSLKEY.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_SSLKEY, request->configuration_.securityConfiguration.certificate.key.data.c_str());
    }
    if (!request->configuration_.securityConfiguration.certificate.keyPassword.Empty()) {
        // https://curl.se/libcurl/c/CURLOPT_KEYPASSWD.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(
            curl, CURLOPT_KEYPASSWD,
            request->configuration_.securityConfiguration.certificate.keyPassword.data.c_str());
    }
    auto type = request->configuration_.securityConfiguration.certificate.GetCertTypeString();
    if (!type.empty()) {
        // https://curl.se/libcurl/c/CURLOPT_SSLCERTTYPE.html
        // The application does not have to keep the string around after setting this option.
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSLCERTTYPE, type.c_str());
    }
    return static_cast<uint32_t>(CURLE_OK);
}

std::string CurlRequestParser::GetApplicationCaDir(const std::string &Url)
{
    (void)Url;
    // PLEASE DO implements this
    return "";
}

std::string CurlRequestParser::GetSystemCaDir()
{
#ifndef NODE_RCP
    return "/etc/security/certificates";
#else
    return "/etc/ssl/certs/";
#endif
}

uint32_t CurlRequestParser::SetSSLContext(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    bool hasCallback = false;
    if (request->configuration_.securityConfiguration.validationCallback) {
        hasCallback = true;
        SERVER_FAKE_CA.SetForHandle(curl);
    }
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback) {
        hasCallback = true;
        PROXY_FAKE_CA.SetForHandle(curl);
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_DATA, response.get());
    if (hasCallback) {
        response->rcpExtendResponseInfo_->selfDefinedRemoteVerify = true;
        response->rcpExtendResponseInfo_->trustGlobalUsr = false;
        response->rcpExtendResponseInfo_->trustCurrentUsr = false;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_FUNCTION, SSLCallbackProcess);
    } else {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_FUNCTION, SSLCaDirProcess);
    }
    return static_cast<uint32_t>(CURLE_OK);
}

std::any CurlRequestParser::Parse(const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    if (request == nullptr) {
        RCP_LOGE("request in response is null, return Error::NullPtr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
    CURL *curl = request->netId_ != -1 ? curl_easy_init_with_netid(request->netId_) : curl_easy_init();
    if (curl == nullptr) {
        RCP_LOGE("curl init failed, return Error::NullPtr");
        return static_cast<uint32_t>(Error::NullPtr);
    }
    response->lowLevelHttpLibPointer_ = curl;
    SET_OPTIONS_WRAPPER(curl, response, SetCommonOptions); // URL, CUSTOMREQUEST, COOKIE
    SET_OPTIONS_WRAPPER(curl, response, SetMethodOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetContentOptions);
    // Set Headers after Content to override the headers which is set by libcurl
    SET_OPTIONS_WRAPPER(curl, response, SetHeaderOptions);
    SET_OPTIONS_WRAPPER(curl, response, SetConfigurationOptions);
#ifdef USE_OPENHITLS
    if (request->configuration_.securityConfiguration.securityLayerType == SecurityLayerType::TLCP) {
            SET_OPTIONS_WRAPPER(curl, response, SetHitlsContext);
            return curl;
        }
#endif
    SET_OPTIONS_WRAPPER(curl, response, SetSSLContext);
    return curl;
}

#ifndef NODE_RCP
void CurlRequestParser::SetIpVersion(const std::shared_ptr<Response> &response, int32_t netId)
{
    if (response == nullptr) {
        return;
    }
    if (response->lowLevelHttpLibPointer_.has_value() && response->lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(response->lowLevelHttpLibPointer_);
        if (curl == nullptr) {
            return;
        }
        bool ipv6Enable = NetSysIsIpv6Enable(static_cast<uint16_t>(netId));
        bool ipv4Enable = NetSysIsIpv4Enable(static_cast<uint16_t>(netId));
        if (!ipv6Enable) {
            curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
        } else if (!ipv4Enable) {
            curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V6);
        } else {
            curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_WHATEVER);
        }
    }
}
void CurlRequestParser::HandleCellularTimeout(const std::shared_ptr<Response> &response)
{
    if (response && response->rcpExtendResponseInfo_->throwCellularError) {
        response->errCode_ =
            OHOS::NetManagerStandard::NetConnClient::IsAPIVersionSupported(CommonUtils::SdkVersion::EIGHTEEN)
                ? Error::CellularCannotEstablishLink
                : CurlErrorConvertor::ConvertErrorCode(CURLE_OPERATION_TIMEDOUT);
        RCP_LOGE("Cellular timeout, throw error: %{public}d", response->errCode_);
    }
}

CellularNetconnCallback::CallbackWithCellular CurlRequestParser::MakeCallback(
    const std::shared_ptr<Response> &response, const RequestParser::RequestCallback &requestCallback)
{
    return std::make_shared<std::function<void(const sptr<NetManagerStandard::NetHandle> &, const int32_t)>>(
        [response, requestCallback](const sptr<NetManagerStandard::NetHandle> &handle, const int32_t errCode) -> void {
            if (errCode == CURLE_OPERATION_TIMEDOUT) {
                HandleCellularTimeout(response);
                (*requestCallback)();
                return;
            }
            if (errCode != 0) {
                response->errCode_ = errCode;
                (*requestCallback)();
                return;
            }
            if (!handle) {
                response->errCode_ = Error::NullPtr;
                (*requestCallback)();
                return;
            }
            auto netId = handle->GetNetId();
            if (GetDefaultNetId() != netId) {
                response->shouldUseDefaultProxy_ = false;
            }

            StaticDnsRule staticDnsRule;
            StaticDnsRule oldStaticDnsRule;
            if (response->request_->configuration_.dnsConfiguration.dnsRules &&
                response->request_->configuration_.dnsConfiguration.dnsRules->GetType() == typeid(StaticDnsRule)) {
                staticDnsRule = response->request_->configuration_.dnsConfiguration.dnsRules->ToStaticDnsRule();
                oldStaticDnsRule = response->request_->configuration_.dnsConfiguration.dnsRules->ToStaticDnsRule();
            }
            GetAddrByCellular(handle, response->request_, staticDnsRule);
            response->request_->configuration_.dnsConfiguration.SetStaticDnsRule(staticDnsRule);

            NetManagerStandard::NetLinkInfo linkInfo;
            DfxUtils::CallNetManagerFunctionSync(
                [&handle, &linkInfo]() -> int32_t {
                    return NetManagerStandard::NetConnClient::GetInstance().GetConnectionProperties(*handle, linkInfo);
                },
                "RCP_OneStepLogInGetNetLinkInfo", DfxUtils::NetManagerFunctions::CELLULAR_GET_NET_LINK_INFO);
            const auto &oldInterface = response->request_->configuration_.transferConfiguration.specifiedInterface;
            response->request_->configuration_.transferConfiguration.specifiedInterface = linkInfo.ifaceName_;

            (*requestCallback)();
            SetIpVersion(response, netId);
            response->request_->configuration_.dnsConfiguration.SetStaticDnsRule(oldStaticDnsRule);
            response->request_->configuration_.transferConfiguration.specifiedInterface = oldInterface;
        });
}

CellularNetconnCallback::CallbackWithCellular CurlRequestParser::MakeBetterCellularCallback(
    const std::shared_ptr<Response> &response, const RequestParser::RequestCallback &requestCallback)
{
    return std::make_shared<std::function<void(const sptr<NetManagerStandard::NetHandle> &, const int32_t)>>(
        [response, requestCallback](const sptr<NetManagerStandard::NetHandle> &handle, const int32_t errCode) -> void {
            if (errCode != 0 || !handle) {
        (*requestCallback)();
                return;
            }
            auto netId = handle->GetNetId();
            if (GetDefaultNetId() != netId) {
                response->shouldUseDefaultProxy_ = false;
    }
            NetManagerStandard::NetLinkInfo linkInfo;
            DfxUtils::CallNetManagerFunctionSync(
                [&handle, &linkInfo]() -> int32_t {
                    return NetManagerStandard::NetConnClient::GetInstance().GetConnectionProperties(*handle, linkInfo);
                },
                "RCP_OneStepLogInGetNetLinkInfo", DfxUtils::NetManagerFunctions::CELLULAR_GET_NET_LINK_INFO);
            const auto &oldInterface = response->request_->configuration_.transferConfiguration.specifiedInterface;
            response->request_->configuration_.transferConfiguration.specifiedInterface = linkInfo.ifaceName_;
            response->request_->configuration_.transferConfiguration.dnsSpecifiedInterface = linkInfo.ifaceName_;
            response->request_->netId_ = netId;
            (*requestCallback)();
            SetIpVersion(response, netId);
            response->request_->configuration_.transferConfiguration.specifiedInterface = oldInterface;
            response->request_->configuration_.transferConfiguration.dnsSpecifiedInterface = oldInterface;
        });
}
int32_t CurlRequestParser::RequestWithCellular(const std::shared_ptr<Response> &response,
    const RequestParser::RequestCallback &requestCallback)
{
    NetManagerStandard::PreferCellularType preferCellularUrlType = NetManagerStandard::PreferCellularType::NOT_PREFER;
    switch (DfxUtils::CallNetManagerFunctionSync(
        [&response, &preferCellularUrlType]() -> int32_t {
            return NetManagerStandard::NetConnClient::GetInstance().IsPreferCellularUrl(response->request_->url_,
                                                                                        preferCellularUrlType);
        },
        "RCP_IsPreferCellularUrl", DfxUtils::NetManagerFunctions::IS_PREFER_CELLULAR_URL)) {
        case NetManagerStandard::NETMANAGER_SUCCESS:
            break;
        case NetManagerStandard::NETMANAGER_ERR_PERMISSION_DENIED: {
            RCP_LOGE("NetManager no permission.");
            Response::Callback(response, Error::PermissionDenied);
            return 0;
        }
        default: {
            RCP_LOGE("preferCellularUrlType error.");
            Response::Callback(response, Error::Internal);
            return 0;
        }
    }
    response->rcpExtendResponseInfo_->preferCellularTypeExtend = static_cast<int>(preferCellularUrlType);
    bool userDefinedThrow = response->request_->configuration_.transferConfiguration.throwErrorWhenEnableCellularFailed;
    RCP_LOGI("URL preferCellularTypeExtend: type=%{public}d, userDefinedThrow=%{public}d",
        response->rcpExtendResponseInfo_->preferCellularTypeExtend, userDefinedThrow);
    if (preferCellularUrlType == NetManagerStandard::PreferCellularType::NOT_PREFER && !userDefinedThrow) {
        (*requestCallback)();
        return 0;
    }
    response->rcpExtendResponseInfo_->throwCellularError =
        (preferCellularUrlType == NetManagerStandard::PreferCellularType::LEGACY) || userDefinedThrow;
    auto callbackWithCellular = MakeCallback(response, requestCallback);
    response->HandleResponseWithCellular(callbackWithCellular);
    return 0;
}
#endif
int32_t CurlRequestParser::SendNonblockingRequest(const std::shared_ptr<Response> &response,
    const RequestParser::RequestCallback &requestCallback)
{
    auto &transferConfiguration = response->request_->configuration_.transferConfiguration;
    if (transferConfiguration.sessionPathPreference != PathPreference::AUTO) {
        transferConfiguration.pathPreference = transferConfiguration.sessionPathPreference;
    }
    if (transferConfiguration.pathPreference == PathPreference::CELLULAR_IF_COULD) {
        auto callbackWithBatterCellular = MakeBetterCellularCallback(response, requestCallback);
        if (response->HandleResponseWithBatterCellular(callbackWithBatterCellular) != Error::NoErr) {
            (*requestCallback)();
        }
        return 0;
    } else if (transferConfiguration.pathPreference  == PathPreference::CELLULAR) {
        return RequestWithCellular(response, requestCallback);
    }
    RCP_LOGD("Not Cellular network.");
    (*requestCallback)();
    return 0;
}

#ifndef NODE_RCP
void CurlRequestParser::GetAddrByCellular(const sptr<NetManagerStandard::NetHandle> &handle,
                                          const std::shared_ptr<Request> &request,
                                          std::vector<StaticDnsRuleItem> &staticDnsRuleItems)
{
    std::string host;
    uint16_t port = 0;
    CommonUtils::ParseUrlStr(request->url_, host, port);
    addrinfo *res = nullptr;
    queryparam qp_param{};
    qp_param.qp_type = 0;
    qp_param.qp_netid = handle->GetNetId();
    int status = getaddrinfo_ext(host.c_str(), nullptr, nullptr, &res, &qp_param);
    if (status < 0) {
        RCP_LOGE("getaddrinfo_ext err status: %{public}d, %{public}d, %{public}s", status, errno, strerror(errno));
    }
    std::vector<std::string> ipAddresses;
    for (addrinfo *tmp = res; tmp != nullptr; tmp = tmp->ai_next) {
        std::string tmpHost;
        if (tmp->ai_family == AF_INET) {
            auto addr = reinterpret_cast<sockaddr_in *>(tmp->ai_addr);
            char ip[MAX_IPV4_STR_LEN] = {0};
            inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip));
            tmpHost = ip;
        } else if (tmp->ai_family == AF_INET6) {
            auto addr = reinterpret_cast<sockaddr_in6 *>(tmp->ai_addr);
            char ip[MAX_IPV6_STR_LEN] = {0};
            inet_ntop(AF_INET6, &addr->sin6_addr, ip, sizeof(ip));
            tmpHost = ip;
        } else {
            continue;
        }
        ipAddresses.emplace_back(tmpHost);
    }
    StaticDnsRuleItem dnsRuleItem;
    dnsRuleItem.host = std::move(host);
    dnsRuleItem.port = port;
    dnsRuleItem.ipAddresses = std::move(ipAddresses);
    staticDnsRuleItems.emplace_back(dnsRuleItem);
}
#endif

CURLcode CurlRequestParser::SSLCaDirProcess(CURL *curl, void *ctx, void *user)
{
    (void)curl;
    auto resp = reinterpret_cast<Response *>(user);
    if (!resp) {
        return CURLE_OK;
    }
    auto request = resp->request_;
    if (!request) {
        return CURLE_OK;
    }
    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::TLS_STARTED;
    const std::string stageTls = CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::TLS, request->GetUrl());
    request->GetTrace().Tracepoint(stageTls);
#ifndef NODE_RCP
    auto sslCtx = reinterpret_cast<SSL_CTX *>(ctx);
    if (!sslCtx) {
        return CURLE_OK;
    }
    RegisterCertificateDecompression(sslCtx, request.get(), resp);
    for (const auto &path : request->configuration_.securityConfiguration.externCaPath) {
        if (access(path.c_str(), F_OK) == 0) {
            SSL_CTX_load_verify_locations(sslCtx, nullptr, path.c_str());
        }
    }
    if (NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUser0Ca()) {
        if (access(USER_CERT_ROOT_PATH, F_OK) == 0) {
            resp->rcpExtendResponseInfo_->trustGlobalUsr = true;
            SSL_CTX_load_verify_locations(sslCtx, nullptr, USER_CERT_ROOT_PATH);
        } else {
            resp->rcpExtendResponseInfo_->trustGlobalUsr = false;
        }
    } else {
        resp->rcpExtendResponseInfo_->trustGlobalUsr = false;
    }
    if (NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUserCa()) {
        std::string userCertPath = BASE_PATH + std::to_string(getuid() / UID_TRANSFORM_DIVISOR);
        if (access(userCertPath.c_str(), F_OK) == 0) {
            resp->rcpExtendResponseInfo_->trustCurrentUsr = true;
            SSL_CTX_load_verify_locations(sslCtx, nullptr, userCertPath.c_str());
        } else {
            resp->rcpExtendResponseInfo_->trustCurrentUsr = false;
        }
    } else {
        resp->rcpExtendResponseInfo_->trustCurrentUsr = false;
    }
#else
    (void)ctx;
#endif
    return CURLE_OK;
}

CURLcode CurlRequestParser::HiTlsCaDirProcess(CURL *curl, void *ctx, void *user)
{
    (void)curl;
    auto resp = reinterpret_cast<Response *>(user);
    if (!resp) {
        return CURLE_OK;
    }
    auto request = resp->request_;
    if (!request) {
        return CURLE_OK;
    }
    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::TLS_STARTED;
    const std::string stageTls = CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::TLS, request->GetUrl());
    request->GetTrace().Tracepoint(stageTls);
#ifdef USE_OPENHITLS
    auto hitlsCtx = reinterpret_cast<HITLS_Config *>(ctx);
    if (!hitlsCtx) {
        return CURLE_OK;
    }
    resp->rcpExtendResponseInfo_->trustGlobalUsr =
        NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUser0Ca() &&
        access(USER_CERT_ROOT_PATH, F_OK) == 0;
    if (NetManagerStandard::NetworkSecurityConfig::GetInstance().TrustUserCa()) {
        std::string userCertPath = BASE_PATH + std::to_string(getuid() / UID_TRANSFORM_DIVISOR);
        if (access(userCertPath.c_str(), F_OK) == 0) {
            resp->rcpExtendResponseInfo_->trustCurrentUsr = true;
        } else {
            resp->rcpExtendResponseInfo_->trustCurrentUsr = false;
        }
    } else {
        resp->rcpExtendResponseInfo_->trustCurrentUsr = false;
    }
#endif
    return CURLE_OK;
}
bool CurlRequestParser::IsBuiltWithOpenSSL()
{
    const auto data = curl_version_info(CURLVERSION_NOW);
    if (!data || !data->ssl_version) {
        return false;
    }

    const auto sslVersion = CommonUtils::ToLower(data->ssl_version);
    return sslVersion.find("openssl") != std::string::npos;
}

CURLcode CurlRequestParser::SSLCallbackProcess(CURL *curl, void *ctx, void *user)
{
    auto sslCtx = reinterpret_cast<SSL_CTX *>(ctx);
    if (!sslCtx) {
        return CURLE_OK;
    }
    auto store = SSL_CTX_get_cert_store(sslCtx);
    if (!store) {
        return CURLE_OK;
    }
    auto resp = reinterpret_cast<Response *>(user);
    if (!resp) {
        return CURLE_OK;
    }
    auto request = resp->request_;
    if (!request) {
        return CURLE_OK;
    }
    RegisterCertificateDecompression(sslCtx, request.get(), resp);
    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::TLS_STARTED;
    const std::string stage = CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::TLS, request->GetUrl());
    request->GetTrace().Tracepoint(stage);
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *) &&
        std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_) != curl) {
        return CURLE_OK; // Here we are called for DOH
    }
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback &&
        PROXY_FAKE_CA.IsItYours(store)) {
        SSL_CTX_set_cert_verify_callback(sslCtx, ProxyValidationCallback, resp);
    } else if (request->configuration_.securityConfiguration.validationCallback && SERVER_FAKE_CA.IsItYours(store)) {
        SSL_CTX_set_cert_verify_callback(sslCtx, ServerValidationCallback, resp);
    }
    return CURLE_OK;
}
CURLcode CurlRequestParser::TLCPCallbackProcess(CURL *curl, void *ctx, void *user)
{
#ifdef USE_OPENHITLS
    auto hitlsCtx = reinterpret_cast<HITLS_Config *>(ctx);
    if (!hitlsCtx) {
        return CURLE_OK;
    }
    auto resp = reinterpret_cast<Response *>(user);
    if (!resp) {
        return CURLE_OK;
    }
    auto request = resp->request_;
    if (!request) {
        return CURLE_OK;
    }
    resp->rcpExtendResponseInfo_->httpPhase |= HttpPhase::TLS_STARTED;
    const std::string stage = CommonUtils::DebugConfig::MakeDebugEvent(TraceEvents::TLS, request->GetUrl());
    request->GetTrace().Tracepoint(stage);
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *) &&
        std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_) != curl) {
        return CURLE_OK;
    }
    auto type = (HiTlsConfigType*) HITLS_CFG_GetConfigUserData(hitlsCtx);
    if (!type) {
        return CURLE_OK;
    }
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback &&
        *type == HiTlsConfigType::HITLS_CONFIG_PROXY) {
        HITLS_CFG_SetCertVerifyCb(hitlsCtx, ProxyValidationHITLSCallback, resp);
    } else if (request->configuration_.securityConfiguration.validationCallback &&
        *type == HiTlsConfigType::HITLS_CONFIG_SERVER) {
        HITLS_CFG_SetCertVerifyCb(hitlsCtx, ServerValidationHitlsCallback, resp);
    }
#endif
    return CURLE_OK;
}

int CurlRequestParser::ProxyValidationCallback(X509_STORE_CTX *ctx, void *arg)
{
    /*
     * https://www.openssl.org/docs/man1.0.2/man3/SSL_CTX_set_cert_verify_callback.html
     * callback should return 1 to indicate verification success and 0 to indicate verification failure.
     * */
    auto resp = reinterpret_cast<Response *>(arg);
    if (!resp) {
        return 1;
    }
    auto request = resp->request_;
    if (!request) {
        return 1;
    }
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback) {
        return 1;
    }
    char *ip = nullptr;
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_);
        if (curl) {
            curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &ip);
        }
    }
    return request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback({
        .pemCerts = GetRemotePartyCertificates(ctx),
        .host = request->configuration_.proxyConfiguration.customProxy.url,
        .ip = ip ? ip : "",
    });
}

int CurlRequestParser::ServerValidationCallback(X509_STORE_CTX *ctx, void *arg)
{
    /*
     * https://www.openssl.org/docs/man1.0.2/man3/SSL_CTX_set_cert_verify_callback.html
     * callback should return 1 to indicate verification success and 0 to indicate verification failure.
     * */
    auto resp = reinterpret_cast<Response *>(arg);
    if (!resp) {
        return 1;
    }
    auto request = resp->request_;
    if (!request) {
        return 1;
    }
    if (!request->configuration_.securityConfiguration.validationCallback) {
        return 1;
    }
    char *url = nullptr;
    char *ip = nullptr;
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_);
        if (curl) {
            curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &url);
            curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &ip);
        }
    }
    return request->configuration_.securityConfiguration.validationCallback({
        .pemCerts = GetRemotePartyCertificates(ctx),
        .host = url ? url : "",
        .ip = ip ? ip : "",
    });
}

#ifdef USE_OPENHITLS
uint32_t CurlRequestParser::SetHitlsContext(CURL *curl, const std::shared_ptr<Response> &response)
{
    auto request = response->request_;
    bool hasCallback = false;
    if (request->configuration_.securityConfiguration.validationCallback) {
        hasCallback = true;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_UNIFIED_USERDATA, &CERTIFICATE_HITLS_SERVER);
    }
    if (request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback) {
        hasCallback = true;
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_UNIFIED_PROXY_USERDATA,
            &CERTIFICATE_HITLS_PROXY);
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_SSL_CTX_DATA, response.get());
    if (!hasCallback) {
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HITLS_CTX_FUNCTION, HiTlsCaDirProcess);
        return static_cast<uint32_t>(CURLE_OK);
    }
    response->rcpExtendResponseInfo_->selfDefinedRemoteVerify = true;
    response->rcpExtendResponseInfo_->trustGlobalUsr = false;
    response->rcpExtendResponseInfo_->trustCurrentUsr = false;
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_HITLS_CTX_FUNCTION, TLCPCallbackProcess);
    return static_cast<uint32_t>(CURLE_OK);
}
int32_t CurlRequestParser::ServerValidationHitlsCallback(HITLS_CERT_StoreCtx *ctx, void *arg)
{
    auto resp = reinterpret_cast<Response *>(arg);
    if (!resp) {
        return 1;
    }
    auto request = resp->request_;
    if (!request) {
        return 1;
    }
    if (!request->configuration_.securityConfiguration.validationCallback) {
        return 1;
    }
    char *url = nullptr;
    char *ip = nullptr;
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_);
        if (curl) {
            curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &url);
            curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &ip);
        }
    }
    return request->configuration_.securityConfiguration.validationCallback({
        .pemCerts = GetRemotePartyHITLSCertificates(ctx),
        .host = url ? url : "",
        .ip = ip ? ip : "",
    });
}
int32_t CurlRequestParser::ProxyValidationHITLSCallback(HITLS_CERT_StoreCtx *ctx, void *arg)
{
    auto resp = reinterpret_cast<Response *>(arg);
    if (!resp) {
        return 1;
    }
    auto request = resp->request_;
    if (!request) {
        return 1;
    }
    if (!request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback) {
        return 1;
    }
    char *ip = nullptr;
    if (resp->lowLevelHttpLibPointer_.type() == typeid(CURL *)) {
        auto curl = std::any_cast<CURL *>(resp->lowLevelHttpLibPointer_);
        if (curl) {
            curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &ip);
        }
    }
    return request->configuration_.proxyConfiguration.customProxy.securityConfiguration.validationCallback({
        .pemCerts = GetRemotePartyHITLSCertificates(ctx),
        .host = request->configuration_.proxyConfiguration.customProxy.url,
        .ip = ip ? ip : "",
    });
}
#endif
bool CurlRequestParser::IsValidCurl(const std::any &data)
{
    return data.type() == typeid(CURL *);
}

bool CurlRequestParser::IsValidError(const std::any &data, OHOS::NetStackExt::Rcp::Error error)
{
    return data.type() == typeid(uint32_t) && std::any_cast<uint32_t>(data) == static_cast<uint32_t>(error);
}

CURL *CurlRequestParser::GetValidCurl(const std::any &data)
{
    return std::any_cast<CURL *>(data);
}
void CurlRequestParser::RegisterCertificateDecompression(SSL_CTX *sslCtx, const Request *request,
                                                         Response *resp)
{
#ifdef RCP_USING_BORINGSSL
    const auto &certDecompress = request->configuration_.securityConfiguration.certificateDecompress;
    if (certDecompress.empty()) {
        return;
    }
    std::string certDecompressStr;
    for (const auto &alg : certDecompress) {
        if (alg == CertificateDecompress::ZLIB) {
            certDecompressStr += "zlib,";
        } else if (alg == CertificateDecompress::BROTLI) {
            certDecompressStr += "brotli,";
        }
    }
    if (!certDecompressStr.empty()) {
        certDecompressStr.pop_back();
    }
    resp->rcpExtendResponseInfo_->certificateDecompress = "{" + certDecompressStr + "}";
    for (const auto &alg : certDecompress) {
        if (alg == CertificateDecompress::ZLIB) {
            SSL_CTX_add_cert_compression_alg(sslCtx, TLSEXT_cert_compression_zlib, nullptr,
                                             CurlRequestParser::ZlibDecompress);
        } else if (alg == CertificateDecompress::BROTLI) {
            SSL_CTX_add_cert_compression_alg(sslCtx, TLSEXT_cert_compression_brotli, nullptr,
                                             CurlRequestParser::BrotliDecompress);
        }
    }
#endif
}
#ifdef RCP_USING_BORINGSSL
int CurlRequestParser::ZlibDecompress(SSL *, CRYPTO_BUFFER **out, size_t uncompressedLen,
                                      const uint8_t *in, size_t compressedLen)
{
    if (uncompressedLen > std::numeric_limits<uLongf>::max() ||
        compressedLen > std::numeric_limits<uLong>::max()) {
        RCP_LOGI("ZlibDecompress failed: size overflow");
        return DECOMPRESS_FAILED;
    }
    uint8_t *data = nullptr;
    *out = CRYPTO_BUFFER_alloc(&data, uncompressedLen);
    if (*out == nullptr || data == nullptr) {
        RCP_LOGI("ZlibDecompress failed: CRYPTO_BUFFER_alloc failed");
        return DECOMPRESS_FAILED;
    }
    uLongf len = static_cast<uLongf>(uncompressedLen);
    if (uncompress(data, &len, in, static_cast<uLong>(compressedLen)) != Z_OK) {
        RCP_LOGI("ZlibDecompress failed: uncompress returned error");
        CRYPTO_BUFFER_free(*out);
        *out = nullptr;
        return DECOMPRESS_FAILED;
    }
    if (len != uncompressedLen) {
        RCP_LOGI("ZlibDecompress failed: length mismatch");
        CRYPTO_BUFFER_free(*out);
        *out = nullptr;
        return DECOMPRESS_FAILED;
    }
    RCP_LOGD("ZlibDecompress success");
    return DECOMPRESS_SUCCESS;
}
int CurlRequestParser::BrotliDecompress(SSL *, CRYPTO_BUFFER **out, size_t uncompressedLen, const uint8_t *in,
                                        size_t compressedLen)
{
    uint8_t *data = nullptr;
    *out = CRYPTO_BUFFER_alloc(&data, uncompressedLen);
    if (*out == nullptr || data == nullptr) {
        RCP_LOGI("BrotliDecompress failed: CRYPTO_BUFFER_alloc failed");
        return DECOMPRESS_FAILED;
    }
    size_t len = uncompressedLen;
    if (BrotliDecoderDecompress(compressedLen, in, &len, data) != BROTLI_DECODER_RESULT_SUCCESS) {
        RCP_LOGI("BrotliDecompress failed: BrotliDecoderDecompress returned error");
        CRYPTO_BUFFER_free(*out);
        *out = nullptr;
        return DECOMPRESS_FAILED;
    }
    if (len != uncompressedLen) {
        RCP_LOGI("BrotliDecompress failed: length mismatch");
        CRYPTO_BUFFER_free(*out);
        *out = nullptr;
        return DECOMPRESS_FAILED;
    }
    RCP_LOGD("BrotliDecompress success");
    return DECOMPRESS_SUCCESS;
}
#endif
} // namespace OHOS::NetStackExt::Rcp
