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

#include <netinet/tcp.h>

#include "rcp_native_common_utils.h"

#include "rcp/configuration.h"
#include "rcp/curl/curl_dns_rule.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {
struct CipherSuiteConvertor {
    CipherSuite cipherSuite = CipherSuite::INVALID;
    const char *innerName = nullptr;
    const char *standardName = nullptr;
};

static constexpr const CipherSuiteConvertor CIPHER_SUITE_CONVERTOR[] = {
    {
        .cipherSuite = CipherSuite::TLS_AES_128_GCM_SHA256,
        .innerName = "TLS_AES_128_GCM_SHA256",
        .standardName = "TLS_AES_128_GCM_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_AES_256_GCM_SHA384,
        .innerName = "TLS_AES_256_GCM_SHA384",
        .standardName = "TLS_AES_256_GCM_SHA384",
    },
    {
        .cipherSuite = CipherSuite::TLS_CHACHA20_POLY1305_SHA256,
        .innerName = "TLS_CHACHA20_POLY1305_SHA256",
        .standardName = "TLS_CHACHA20_POLY1305_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
        .innerName = "ECDHE-ECDSA-AES128-GCM-SHA256",
        .standardName = "TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        .innerName = "ECDHE-RSA-AES128-GCM-SHA256",
        .standardName = "TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,
        .innerName = "ECDHE-ECDSA-AES256-GCM-SHA384",
        .standardName = "TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,
        .innerName = "ECDHE-RSA-AES256-GCM-SHA384",
        .standardName = "TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,
        .innerName = "ECDHE-ECDSA-CHACHA20-POLY1305",
        .standardName = "TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
        .innerName = "ECDHE-RSA-CHACHA20-POLY1305",
        .standardName = "TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_RSA_WITH_AES_128_GCM_SHA256,
        .innerName = "AES128-GCM-SHA256",
        .standardName = "TLS_RSA_WITH_AES_128_GCM_SHA256",
    },
    {
        .cipherSuite = CipherSuite::TLS_RSA_WITH_AES_256_GCM_SHA384,
        .innerName = "AES256-GCM-SHA384",
        .standardName = "TLS_RSA_WITH_AES_256_GCM_SHA384",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA,
        .innerName = "ECDHE-ECDSA-AES128-SHA",
        .standardName = "TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA,
        .innerName = "ECDHE-RSA-AES128-SHA",
        .standardName = "TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA,
        .innerName = "ECDHE-ECDSA-AES256-SHA",
        .standardName = "TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA,
        .innerName = "ECDHE-RSA-AES256-SHA",
        .standardName = "TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_RSA_WITH_AES_128_CBC_SHA,
        .innerName = "AES128-SHA",
        .standardName = "TLS_RSA_WITH_AES_128_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_RSA_WITH_AES_256_CBC_SHA,
        .innerName = "AES256-SHA",
        .standardName = "TLS_RSA_WITH_AES_256_CBC_SHA",
    },
    {
        .cipherSuite = CipherSuite::TLS_RSA_WITH_3DES_EDE_CBC_SHA,
        .innerName = "DES-CBC3-SHA",
        .standardName = "TLS_RSA_WITH_3DES_EDE_CBC_SHA",
    },
};

void Exclusions::SetExclusionFunction(const ExclusionFunction &func)
{
    emplace<ExclusionFunction>(func);
}

void Exclusions::SetUrlVec(const UrlVec &vec)
{
    emplace<UrlVec>(vec);
}

ExclusionFunction Exclusions::ToExclusionFunction() const
{
    return std::any_cast<ExclusionFunction>(*this);
}

UrlVec Exclusions::ToUrlVec() const
{
    return std::any_cast<UrlVec>(*this);
}

std::string ClientCertificate::GetCertTypeString() const
{
    switch (type) {
        case CertType::PEM:
            return "PEM";
        case CertType::DER:
            return "DER";
        case CertType::P12:
            return "P12";
        default:
            break;
    }
    return "";
}

void DnsConfiguration::SetDnsServers(const DnsServers &dnsServers)
{
    if (dnsRules == nullptr) {
        dnsRules = std::make_shared<DnsRule>();
    }
    dnsRules->SetDnsServers(dnsServers);
}

void DnsConfiguration::SetDynamicDnsRule(const DynamicDnsRule &dynamicDnsRule)
{
    if (dnsRules == nullptr) {
        dnsRules = std::make_shared<DnsRule>();
    }
    dnsRules->SetDynamicDnsRule(dynamicDnsRule);
}

void DnsConfiguration::SetStaticDnsRule(const StaticDnsRule &staticDnsRule)
{
    if (dnsRules == nullptr) {
        dnsRules = std::make_shared<DnsRule>();
    }
    dnsRules->SetStaticDnsRule(staticDnsRule);
}

void DnsRule::SetDnsServers(const DnsServers &dnsServers)
{
    emplace<DnsServers>(dnsServers);
}

void DnsRule::SetDynamicDnsRule(const DynamicDnsRule &dynamicDnsRule)
{
    emplace<DynamicDnsRule>(dynamicDnsRule);
}

void DnsRule::SetStaticDnsRule(const StaticDnsRule &staticDnsRule)
{
    emplace<StaticDnsRule>(staticDnsRule);
}

DnsServers DnsRule::ToDnsServers() const
{
    return std::any_cast<DnsServers>(*this);
}

DynamicDnsRule DnsRule::ToDynamicDnsRule() const
{
    return std::any_cast<DynamicDnsRule>(*this);
}

StaticDnsRule DnsRule::ToStaticDnsRule() const
{
    return std::any_cast<StaticDnsRule>(*this);
}

const std::type_info &DnsRule::GetType() const
{
    return type();
}

const std::type_info &Exclusions::GetType() const
{
    return type();
}

std::string DnsServers::ToString() const
{
    std::string s;
    for (const auto &server : *this) {
        // Do not add 0
        s.append(server.ip).append(server.port != 0 ? ":" + std::to_string(server.port) : "").append(",");
    }
    if (!s.empty()) {
        s.pop_back(); // last ','
    }
    return s;
}

bool WebProxy::MatchExclusion(const Url &host) const
{
    if (exclusions.GetType() == typeid(UrlVec)) {
        return CommonUtils::IsHostNameExcluded(host, exclusions.ToUrlVec());
    }
    if (exclusions.GetType() == typeid(ExclusionFunction)) {
        auto func = exclusions.ToExclusionFunction();
        if (func) {
            return func(host);
        }
        return false;
    }
    return false;
}

std::string TransferRange::ToHeaderString() const
{
    std::string s;
    for (const auto &range : *this) {
        if (!range.from && !range.to) {
            continue;
        }
        std::string from = range.from ? std::to_string(range.from.value()) : "";
        std::string to = range.to ? std::to_string(range.to.value()) : "";
        s.append(from).append("-").append(to).append(", ");
    }
    if (s.size() > std::string(", ").size()) {
        s.pop_back(); // pop last ', '
        s.pop_back(); // pop last ', '
    }
    return s;
}

CipherSuite GetCipherSuiteFromStandardName(const std::string &standardName)
{
    for (const auto &suite : CIPHER_SUITE_CONVERTOR) {
        if (suite.standardName == standardName) {
            return suite.cipherSuite;
        }
    }
    return CipherSuite::INVALID;
}

std::string GetInnerNameFromCipherSuite(CipherSuite cipherSuite)
{
    for (const auto &suite : CIPHER_SUITE_CONVERTOR) {
        if (suite.cipherSuite == cipherSuite) {
            return suite.innerName;
        }
    }
    return {};
}

TlsVersion ConvertTlsVersion(const std::string &tlsVersion)
{
    if (tlsVersion == "default") {
        return TlsVersion::DEFAULT;
    }
    if (tlsVersion == "TlsV1.0") {
        return TlsVersion::TLSv1_0;
    }
    if (tlsVersion == "TlsV1.1") {
        return TlsVersion::TLSv1_1;
    }
    if (tlsVersion == "TlsV1.2") {
        return TlsVersion::TLSv1_2;
    }
    if (tlsVersion == "TlsV1.3") {
        return TlsVersion::TLSv1_3;
    }
    return TlsVersion::DEFAULT;
}

TlsVersionRange ConvertTlsVersion(TlsVersion tlsVersion)
{
    TlsVersionRange range;
    if (tlsVersion == TlsVersion::DEFAULT) {
        return range;
    }
    if (tlsVersion == TlsVersion::TLSv1_0) {
        range.min.emplace(CURL_SSLVERSION_TLSv1_0);
        range.max.emplace(CURL_SSLVERSION_MAX_TLSv1_0);
        return range;
    }
    if (tlsVersion == TlsVersion::TLSv1_1) {
        range.min.emplace(CURL_SSLVERSION_TLSv1_1);
        range.max.emplace(CURL_SSLVERSION_MAX_TLSv1_1);
        return range;
    }
    if (tlsVersion == TlsVersion::TLSv1_2) {
        range.min.emplace(CURL_SSLVERSION_TLSv1_2);
        range.max.emplace(CURL_SSLVERSION_MAX_TLSv1_2);
        return range;
    }
    if (tlsVersion == TlsVersion::TLSv1_3) {
        range.min.emplace(CURL_SSLVERSION_TLSv1_3);
        range.max.emplace(CURL_SSLVERSION_MAX_TLSv1_3);
        return range;
    }
    return range;
}

static bool IsTlsV13Cipher(const std::string &innerName)
{
    return innerName == "TLS_AES_128_GCM_SHA256" || innerName == "TLS_AES_256_GCM_SHA384" ||
           innerName == "TLS_CHACHA20_POLY1305_SHA256";
}

TlsCipherString ConvertCipherSuiteToCipherString(const std::unordered_set<CipherSuite> &cipherSuite)
{
    TlsCipherString cipherString;
    for (const auto &cipher : cipherSuite) {
        auto innerName = GetInnerNameFromCipherSuite(cipher);
        if (innerName.empty()) {
            continue;
        }
        if (IsTlsV13Cipher(innerName)) {
            cipherString.tlsV13CiperSuiteString.append(innerName).append(":");
        } else {
            cipherString.ciperSuiteString.append(innerName).append(":");
        }
    }
    if (!cipherString.tlsV13CiperSuiteString.empty()) {
        cipherString.tlsV13CiperSuiteString.pop_back();
    }
    if (!cipherString.ciperSuiteString.empty()) {
        cipherString.ciperSuiteString.pop_back();
    }
    return cipherString;
}

HashAlgorithm GetHashAlgorithm(const std::string &hashAlgorithm)
{
    if (hashAlgorithm == "SHA-256") {
        return HashAlgorithm::SHA256;
    }
    return HashAlgorithm::INVALID;
}

void TcpConfiguration::SetOptionToSocket(int sock)
{
    int proto = -1;
    auto len = static_cast<socklen_t>(sizeof(proto));
    // https://man7.org/linux/man-pages/man2/getsockopt.2.html
    // RETURN VALUE         top
    //        On success, zero is returned for the standard options.  On error,
    //        -1 is returned, and errno is set to indicate the error.
    //
    //        Netfilter allows the programmer to define custom socket options
    //        with associated handlers; for such options, the return value on
    //        success is the value returned by the handler.
    auto res = getsockopt(sock, SOL_SOCKET, SO_PROTOCOL, &proto, &len);
    if (res != 0 || proto != IPPROTO_TCP) {
        return;
    }

    // These options are commented in struct definition.
    if (userTimeout > 0 && setsockopt(sock, SOL_TCP, TCP_USER_TIMEOUT, &userTimeout, sizeof(userTimeout)) != 0) {
        RCP_LOGE("TCP_USER_TIMEOUT set failed errno = %{public}d userTimeout = %{public}d sock = %{public}d", errno,
                 userTimeout, sock);
        return;
    }

    bool shouldSetKeepAlive = keepIdle > 0 || keepCnt > 0 || keepInterval > 0;
    if (!shouldSetKeepAlive) {
        return;
    }

    int keepAlive = 1;
    // https://man7.org/linux/man-pages/man7/socket.7.html
    // SO_KEEPALIVE
    //               Enable sending of keep-alive messages on connection-
    //               oriented sockets.  Expects an integer boolean flag.
    //
    // https://man7.org/linux/man-pages/man3/setsockopt.3p.html
    // RETURN VALUE         top
    //        Upon successful completion, setsockopt() shall return 0.
    //        Otherwise, -1 shall be returned and errno set to indicate the
    //        error.
    if (setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, &keepAlive, sizeof(keepAlive)) != 0) {
        RCP_LOGE("SO_KEEPALIVE set failed errno = %{public}d sock = %{public}d", errno, sock);
        return;
    }

    if (keepIdle > 0 && setsockopt(sock, SOL_TCP, TCP_KEEPIDLE, &keepIdle, sizeof(keepIdle)) != 0) {
        RCP_LOGE("TCP_KEEPIDLE set failed errno = %{public}d keepIdle = %{public}d sock = %{public}d", errno, keepIdle,
                 sock);
        return;
    }
    if (keepCnt > 0 && setsockopt(sock, SOL_TCP, TCP_KEEPCNT, &keepCnt, sizeof(keepCnt)) != 0) {
        RCP_LOGE("TCP_KEEPCNT set failed errno = %{public}d keepCnt = %{public}d sock = %{public}d", errno, keepCnt,
                 sock);
        return;
    }
    if (keepInterval > 0 && setsockopt(sock, SOL_TCP, TCP_KEEPINTVL, &keepInterval, sizeof(keepInterval)) != 0) {
        RCP_LOGE("TCP_KEEPINTVL set failed errno = %{public}d keepInterval = %{public}d sock = %{public}d", errno,
                 keepInterval, sock);
        return;
    }
}
} // namespace OHOS::NetStackExt::Rcp