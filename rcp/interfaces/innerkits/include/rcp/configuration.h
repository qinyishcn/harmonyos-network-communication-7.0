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

#ifndef REMOTE_COMMUNICATION_HTTP_MESSAGE_HANDLING_H
#define REMOTE_COMMUNICATION_HTTP_MESSAGE_HANDLING_H

#include <functional>
#include <map>
#include <netdb.h>
#include <string>
#include <vector>
#include <unordered_set>

#include "securec.h"

#include "http_options.h"
#include "interceptor.h"
#include "url.h"
#include "rcp_native_common_utils.h"

namespace OHOS::NetStackExt::Rcp {
struct TimeInfo {
    double totalTime = 0;
    double nameLookUpTime = 0;
    double connectTime = 0;
    double preTransferTime = 0;
    double fileTime = 0;
    double fileTimeT = 0;
    double startTransferTime = 0;
    double redirectTime = 0;
    double tlsHandshakeTime = 0;
};
 
enum class CipherSuite {
    INVALID = -1,
    TLS_AES_128_GCM_SHA256 = 0x1301,
    TLS_AES_256_GCM_SHA384 = 0x1302,
    TLS_CHACHA20_POLY1305_SHA256 = 0x1303,
    TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256 = 0xc02b,
    TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256 = 0xc02f,
    TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384 = 0xc02c,
    TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384 = 0xc030,
    TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256 = 0xcca9,
    TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256 = 0xcca8,
    TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA = 0xc009,
    TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA = 0xc013,
    TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA = 0xc00a,
    TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA = 0xc014,
    TLS_RSA_WITH_AES_128_GCM_SHA256 = 0x009c,
    TLS_RSA_WITH_AES_256_GCM_SHA384 = 0x009d,
    TLS_RSA_WITH_AES_128_CBC_SHA = 0x002f,
    TLS_RSA_WITH_AES_256_CBC_SHA = 0x0035,
    TLS_RSA_WITH_3DES_EDE_CBC_SHA = 0x000a,
};

enum class TlsVersion {
    DEFAULT = 0,
    TLSv1_0 = 4,
    TLSv1_1 = 5,
    TLSv1_2 = 6,
    TLSv1_3 = 7,
};

struct TlsCipherString {
    std::string ciperSuiteString;
    std::string tlsV13CiperSuiteString;
};

struct TlsVersionRange {
    std::optional<long> min;
    std::optional<long> max;
};

[[nodiscard]] CipherSuite GetCipherSuiteFromStandardName(const std::string &standardName);
[[nodiscard]] std::string GetInnerNameFromCipherSuite(CipherSuite cipherSuite);
[[nodiscard]] TlsVersion ConvertTlsVersion(const std::string &tlsVersion);
[[nodiscard]] TlsVersionRange ConvertTlsVersion(TlsVersion tlsVersion);
[[nodiscard]] TlsCipherString ConvertCipherSuiteToCipherString(const std::unordered_set<CipherSuite> &cipherSuite);

/*
 * export interface ServerAuthentication {
 *     credential: Credential;
 *     authenticationType?: AuthenticationType;
 * }
 * */

enum class AuthenticationType {
    AUTO,
    BASIC,
    NTLM,
    DIGEST,
};

struct Credential {
    CommonUtils::SecureData username;
    CommonUtils::SecureData password;
};

struct ServerAuthentication {
    Credential credential;
    AuthenticationType authenticationType = AuthenticationType::AUTO;
};

using ExclusionFunction = std::function<bool(const Url &url)>;
using UrlVec = std::list<std::string>;

/*
 * Should be UrlOrStringVec or ExclusionFunction
 * */
struct Exclusions : private std::any {
    void SetUrlVec(const UrlVec &vec);
    void SetExclusionFunction(const ExclusionFunction &func);
    [[nodiscard]] UrlVec ToUrlVec() const;
    [[nodiscard]] ExclusionFunction ToExclusionFunction() const;
    [[nodiscard]] const std::type_info &GetType() const;
};

/*
 * export interface Certificates {
 *     skipCertificatesValidation?: boolean;
 *     content?: string | Buffer;
 *     filePath?: string;
 *     folderPath?: string;
 *     content?: string | Buffer;
 *     filePath?: string;
 *     type?: 'PEM' | 'DER' | 'P12';
 * }
 * */

enum class CertType {
    PEM,
    DER,
    P12,
};

struct CertificateAuthority {
    std::string content;
    std::string filePath;
    std::string folderPath;
};

struct ClientCertificate {
    std::string content;
    std::string filePath;
    CommonUtils::SecureData key;
    CommonUtils::SecureData keyPassword;
    CertType type = CertType::PEM;
    [[nodiscard]] std::string GetCertTypeString() const;
};

struct ValidationContext {
    std::vector<std::string> pemCerts;
    std::string host;
    std::string ip;
};

using ValidationCallback = std::function<bool(const ValidationContext &)>;

struct TlsOption {
    std::unordered_set<CipherSuite> cipherSuite;
    TlsVersion tlsVersion = TlsVersion::DEFAULT;
};

struct TlsVersionRangeOptions {
    TlsVersion min = TlsVersion::DEFAULT;
    TlsVersion max = TlsVersion::DEFAULT;
    std::unordered_set<CipherSuite> cipherSuite;
};

enum class HashAlgorithm {
    SHA256,
    INVALID,
};

struct CertificatePinning {
    HashAlgorithm hashAlgorithm = HashAlgorithm::SHA256;
    std::string publicKeyHash;
};
[[nodiscard]] HashAlgorithm GetHashAlgorithm(const std::string &hashAlgorithm);

enum class CertificateDecompress : uint32_t {
    ZLIB,
    BROTLI,
};
enum class SecurityLayerType {
    SSL_TLS,
    TLCP,
};
struct SecurityConfiguration {
    bool skipCertificatesValidation = false;
    CertificateAuthority certificateAuthority;
    ValidationCallback validationCallback;
    ClientCertificate certificate;
    ClientCertificate certificateEnc;
    TlsOption tlsOption;
    std::optional<TlsVersionRangeOptions> tlsRangeOptions;
    ServerAuthentication serverAuthentication;
    SecurityLayerType securityLayerType = SecurityLayerType::SSL_TLS;
    std::vector<CertificatePinning> certificatePinning;
    std::vector<std::string> externCaPath;
    bool alwaysGetIssuerName = false;
    std::set<CertificateDecompress> certificateDecompress;
};

enum class ProxyTunnelMode { AUTO, ALWAYS };

/*
 * export interface WebProxy {
 *     url: URLOrString;
 *     createTunnel?: 'auto' | 'always';
 *     exclusion?: URLOrString[] | ((url: URLOrString) => boolean);
 *     authentication?: ServerAuthentication;
 *     certificates?: Certificates;
 * }
 * */
struct WebProxy {
    Url url;
    ProxyTunnelMode createTunnel = ProxyTunnelMode::AUTO;
    Exclusions exclusions;
    SecurityConfiguration securityConfiguration;
    [[nodiscard]] bool MatchExclusion(const Url &host) const;
};

/*
 * export interface StaticDnsRule {
 *     host: string;
 *     port: number;
 *     ipAddresses: IpAddress[];
 * }
 * */

struct IpAndPort {
    std::string ip;
    uint16_t port = 0;
};

struct DnsServers : public std::vector<IpAndPort> {
    [[nodiscard]] std::string ToString() const;
};

struct StaticDnsRuleItem {
    std::string host;
    uint16_t port = 0;
    std::vector<std::string> ipAddresses;
};

using StaticDnsRule = std::vector<StaticDnsRuleItem>;
using DynamicDnsRule = std::function<std::vector<std::string>(const std::string &host, uint16_t port)>;

/*
 * Type should be StaticDnsRule | DynamicDnsRule | DnsServers
 * DnsServers means using specified DNS servers
 * */
struct DnsRule : private std::any {
    void SetDnsServers(const DnsServers &dnsServers);
    void SetStaticDnsRule(const StaticDnsRule &staticDnsRule);
    void SetDynamicDnsRule(const DynamicDnsRule &dynamicDnsRule);
    [[nodiscard]] DnsServers ToDnsServers() const;
    [[nodiscard]] StaticDnsRule ToStaticDnsRule() const;
    [[nodiscard]] DynamicDnsRule ToDynamicDnsRule() const;
    [[nodiscard]] const std::type_info &GetType() const;
};

/*
 * export interface ResponseHandling {
 *     onDataReceive?: (incomingData: Buffer) => void;
 *     onProgress?: (totalSize: number, receiveSize: number) => void;
 *     onHeaderReceive?: (headers: Headers) => void;
 *     onDataEnd?: () => void;
 *     onCanceled?: () => void;
 * }
 * */

struct DataReceiveCallbackResult {
    bool abort = true;
    std::string error;

    [[nodiscard]] const char *ToString() const
    {
        return abort ? error.c_str() : "OK";
    }

    DataReceiveCallbackResult() : abort(false) {}

    static DataReceiveCallbackResult CreatePositive()
    {
        return {false, ""};
    }

    static DataReceiveCallbackResult CreateNegative(const std::string &error)
    {
        return {true, error};
    }

private:
    DataReceiveCallbackResult(bool abort, std::string error) : abort(abort), error(std::move(error)) {}
};

using DeferredDataReceiveCallbackResultCallback = std::function<void(DataReceiveCallbackResult)>;

using OnDataReceiveCallback = std::function<size_t(const std::shared_ptr<std::string> &data)>;
using OnDataReceiveExtCallback = std::function<void(
    const std::shared_ptr<std::string> &data, const DeferredDataReceiveCallbackResultCallback &deferredResultCallback)>;
using OnProgressCallback = std::function<void(uint64_t totalSize, uint64_t transferredSize)>;
using OnHeaderReceiveCallback = std::function<void(const std::shared_ptr<Headers> &headers)>;
using OnTimeInfoCallback = std::function<void(const std::optional<OHOS::NetStackExt::Rcp::TimeInfo> &timeInfo)>;
using OnVoidCallback = std::function<void()>;
using OnRawHeaderReceiveCallback = std::function<void(const std::string &header)>;
using OnStatusCodeReceiveCallback = std::function<void(uint32_t statusCode)>;

struct HttpEventsHandler {
    friend struct TracingConfigurationNapiParser;
    friend class HttpSession;
    friend class CurlRequestProxy;
    OnDataReceiveCallback onDataReceive;
    OnDataReceiveCallback simpleOnDataReceive;
    OnProgressCallback onUploadProgress;
    OnProgressCallback onDownloadProgress;
    OnHeaderReceiveCallback onHeaderReceive;
    OnVoidCallback onDataEnd;
    OnVoidCallback onCanceled;
    OnRawHeaderReceiveCallback onRawHeaderReceive;
    OnTimeInfoCallback onTimeInfo;
    OnStatusCodeReceiveCallback onStatusCodeReceive;

private:
    OnDataReceiveExtCallback onDataReceiveExt;
};

/*
 * export interface Timeout {
 *     connectMs?: number;
 *     transferMs?: number;
 * }
 * export interface DnsOverHttpsHandling {
 *     url: URLOrString;
 *     skipCertificatesValidation?: boolean;
 * }
 * */

struct Timeout {
    int64_t connectMs = 60 * 1000;
    int64_t transferMs = 60 * 1000;
    std::optional<int64_t> inactivityMs;
};

struct DnsOverHttps {
    Url url;
    bool skipCertificatesValidation = false;
};

/*
 * export interface HttpMessageHandling {
 *     interceptors?: HttpInterceptor[];
 *     autoRedirect?: boolean;
 *     verbose?: boolean;
 *     lowLevelTracing?: LowLevelTracing;
 *     timeout?: Timeout;
 *     proxy?: WebProxy;
 *     authentication?: ServerAuthentication;
 *     dnsRules?: StaticDnsRule[] | ((host: string, port: number) => IpAddress[]);
 *     requestGroup?: string;
 *     responseHandling?: ResponseHandling;
 *     certificates?: Certificates;
 *     dnsOverHttps?: DnsOverHttpsHandling;
 * }
 * */

enum class PathPreference {
    AUTO,
    WIFI,
    CELLULAR,
    CELLULAR_IF_COULD,
    MPTCP,
};

struct TransferRangeItem {
    std::optional<int64_t> from;
    std::optional<int64_t> to;
};

struct TransferRange : public std::vector<TransferRangeItem> {
    [[nodiscard]] std::string ToHeaderString() const;
};

struct PausePolicy {
    struct Receiving {
        std::optional<size_t> cacheSize = 512 * 1024;
        std::optional<long> timeoutMs;
    } receiving;

    struct Sending {
        long timeoutMs = 0;
    } sending;
};

enum class SocketPurpose {
    FOR_IP_CONNECTION,
    FOR_ACCEPT,
    LAST,
};

using OpenSocketFunction =
    std::function<int(int family, int type, int protocol, sockaddr_storage storage, SocketPurpose purpose)>;

// https://man7.org/linux/man-pages/man7/tcp.7.html
struct TcpConfiguration {
    friend class CurlRequestParser;
    // TCP_KEEPIDLE (since Linux 2.4)
    //               The time (in seconds) the connection needs to remain idle
    //               before TCP starts sending keepalive probes, if the socket
    //               option SO_KEEPALIVE has been set on this socket.  This
    //               option should not be used in code intended to be portable.
    // For example, if the server will send FIN packet after 60 seconds, we suggest that set <keepIdle> to 61.
    int keepIdle = 60 * 5; // Default value according to <NetworkKit> Cloud Service.
    // TCP_KEEPINTVL (since Linux 2.4)
    //               The time (in seconds) between individual keepalive probes.
    //               This option should not be used in code intended to be
    //               portable.
    // <keepCnt> == 1 means that we just probe once, if it fails, we close the connection.
    int keepCnt = 1;
    // TCP_KEEPINTVL (since Linux 2.4)
    //               The time (in seconds) between individual keepalive probes.
    //               This option should not be used in code intended to be
    //               portable.
    int keepInterval = 1;
    // TCP_USER_TIMEOUT (since Linux 2.6.37)
    //        This option takes an unsigned int as an argument.  When
    //        the value is greater than 0, it specifies the maximum
    //        amount of time in milliseconds that transmitted data may
    //        remain unacknowledged, or buffered data may remain
    //        untransmitted (due to zero window size) before TCP will
    //        forcibly close the corresponding connection and return
    //        ETIMEDOUT to the application.  If the option value is
    //        specified as 0, TCP will use the system default.
    //
    //        Increasing user timeouts allows a TCP connection to
    //        survive extended periods without end-to-end connectivity.
    //        Decreasing user timeouts allows applications to "fail
    //        fast", if so desired.  Otherwise, failure may take up to
    //        20 minutes with the current system defaults in a normal
    //        WAN environment.
    //
    //        This option can be set during any state of a TCP
    //        connection, but is effective only during the synchronized
    //        states of a connection (ESTABLISHED, FIN-WAIT-1, FIN-
    //        WAIT-2, CLOSE-WAIT, CLOSING, and LAST-ACK).  Moreover,
    //        when used with the TCP keepalive (SO_KEEPALIVE) option,
    //        TCP_USER_TIMEOUT will override keepalive to determine when
    //        to close a connection due to keepalive failure.
    //
    //        The option has no effect on when TCP retransmits a packet,
    //        nor when a keepalive probe is sent.
    //
    //        This option, like many others, will be inherited by the
    //        socket returned by accept(2), if it was set on the
    //        listening socket.
    //
    //        Further details on the user timeout feature can be found
    //        in RFC 793 and RFC 5482 ("TCP User Timeout Option").
    int userTimeout = 60 * 5; // Suppose it equal to keepIdle.

private:
    void SetOptionToSocket(int sock);
};

enum class ConnectionReusePolicy {
    BALANCED,
    FORBIDDEN,
    NAIVE,
};

enum class HttpVersionToSelect {
    AUTO,
    HTTP1_0,
    HTTP1_1,
    HTTP2,
    HTTP3,
};
struct TransferConfiguration {
    bool autoRedirect = true;
    long maxAutoRedirects = 50;
    Timeout timeout;
    bool assumesHTTP3Capable = false;
    PathPreference pathPreference = PathPreference::AUTO;
    PathPreference sessionPathPreference = PathPreference::AUTO;
    std::string requestGroup;
    PausePolicy pausePolicy;
    std::string specifiedInterface;
    std::string dnsSpecifiedInterface;
    OpenSocketFunction openSocket;
    bool setDefaultHTTPHeaders = true;
    std::optional<TcpConfiguration> tcpConfiguration;
    ConnectionReusePolicy connectionReusePolicy = ConnectionReusePolicy::NAIVE;
    bool throwErrorWhenEnableCellularFailed = false;
    HttpVersionToSelect httpVersionToSelect = HttpVersionToSelect::AUTO;
};

struct InfoToCollect {
    bool textual = false;
    bool incomingHeader = false;
    bool outgoingHeader = false;
    bool incomingData = false;
    bool outgoingData = false;
    bool incomingSslData = false;
    bool outgoingSslData = false;
    bool srcAddr = false;
    bool dstAddr = false;
    bool redirectCount = false;
};

struct TracingConfiguration {
    bool verbose = false;
    InfoToCollect infoToCollect;
    bool collectTimeInfo = false;
    HttpEventsHandler httpEventsHandler;
    bool plaintextInException = false;
};

enum class ProxyType {
    SYSTEM,
    CUSTOM,
    NO_PROXY,
};

struct ProxyConfiguration {
    ProxyType proxyType = ProxyType::SYSTEM;
    WebProxy customProxy;
};

struct DnsConfiguration {
    void SetDnsServers(const DnsServers &dnsServers);
    void SetStaticDnsRule(const StaticDnsRule &staticDnsRule);
    void SetDynamicDnsRule(const DynamicDnsRule &dynamicDnsRule);
    std::shared_ptr<DnsRule> dnsRules;
    bool happyEyeballOnDnsRule = false;
    DnsOverHttps dnsOverHttps;
};

struct InterceptorsConfiguration {
    std::list<std::shared_ptr<HttpInterceptor>> httpInterceptors;
    std::list<std::shared_ptr<SyncHttpInterceptor>> syncHttpInterceptors;
};

/*
 * Configuration in cpp equals HttpMessageHandling in ts.
 * */
struct Configuration {
    TransferConfiguration transferConfiguration;
    TracingConfiguration tracingConfiguration;
    ProxyConfiguration proxyConfiguration;
    DnsConfiguration dnsConfiguration;
    SecurityConfiguration securityConfiguration;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_HTTP_MESSAGE_HANDLING_H
