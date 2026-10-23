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

#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <cstring>

#include "securec.h"
#include "quic_eat_setopt.h"
#include "quic_dns.h"
#include "quic_log.h"

Rcp_QuicErrorCode ConfigureServerAddress(std::string peerAddr, EAT_Config &config, uint16_t port)
{
    struct in_addr ipv4Addr;
    struct in6_addr ipv6Addr;
    bool isIPv4 = (inet_pton(AF_INET, peerAddr.c_str(), &ipv4Addr) == 1);
    bool isIPv6 = (inet_pton(AF_INET6, peerAddr.c_str(), &ipv6Addr) == 1);

    if (isIPv4) {
        struct sockaddr_in *remoteAddr = &config.route.remoteAddress.ipv4;
        errno_t err = memset_s(remoteAddr, sizeof(struct sockaddr_in), 0, sizeof(struct sockaddr_in));
        if (err != 0) {
            QUIC_LOGE("ConfigureServerAddress: memset_s failed for IPv4, error: %d", err);
            return RCP_QUIC_ERROR_CODE_FAILED;
        }
        remoteAddr->sin_family = AF_INET;
        remoteAddr->sin_port = htons(port);
        remoteAddr->sin_addr.s_addr = ipv4Addr.s_addr;
        QUIC_LOGI("ConfigureServerAddress: Using IPv4 address");
    } else if (isIPv6) {
        struct sockaddr_in6 *remoteAddr6 = &config.route.remoteAddress.ipv6;
        errno_t err = memset_s(remoteAddr6, sizeof(struct sockaddr_in6), 0, sizeof(struct sockaddr_in6));
        if (err != 0) {
            QUIC_LOGE("ConfigureServerAddress: memset_s failed for IPv6, error: %d", err);
            return RCP_QUIC_ERROR_CODE_FAILED;
        }
        remoteAddr6->sin6_family = AF_INET6;
        remoteAddr6->sin6_port = htons(port);
        err = memcpy_s(&remoteAddr6->sin6_addr, sizeof(struct in6_addr), &ipv6Addr, sizeof(struct in6_addr));
        if (err != 0) {
            QUIC_LOGE("ConfigureServerAddress: memcpy_s failed for IPv6 address, error: %d", err);
            return RCP_QUIC_ERROR_CODE_FAILED;
        }
        QUIC_LOGI("ConfigureServerAddress: Using IPv6 address");
    } else {
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode FilterDnsResultsByIpResolve(QuicConnectionContext *connCtx, const char *host, uint16_t port,
                                              std::vector<DnsResult> &results)
{
    if (connCtx->ipResolve == RCP_QUIC_IP_RESOLVE_WHATEVER || results.empty()) {
        return RCP_QUIC_ERROR_CODE_SUCCESS;
    }

    std::vector<DnsResult> filteredResults;
    for (const auto &result : results) {
        struct in_addr ipv4Addr;
        struct in6_addr ipv6Addr;
        bool isIPv4 = (inet_pton(AF_INET, result.ip.c_str(), &ipv4Addr) == 1);
        bool isIPv6 = (inet_pton(AF_INET6, result.ip.c_str(), &ipv6Addr) == 1);
        if (connCtx->ipResolve == RCP_QUIC_IP_RESOLVE_V4 && isIPv4) {
            filteredResults.push_back(result);
            break;
        } else if (connCtx->ipResolve == RCP_QUIC_IP_RESOLVE_V6 && isIPv6) {
            filteredResults.push_back(result);
            break;
        }
    }
    if (filteredResults.empty()) {
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    results = std::move(filteredResults);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode PerformSystemDnsResolution(const char *host, uint16_t port, std::vector<DnsResult> &results)
{
    QUIC_LOGI("Using system getaddrinfo for resolution");

    struct addrinfo hints;
    struct addrinfo *res = nullptr;

    errno_t err = memset_s(&hints, sizeof(hints), 0, sizeof(hints));
    if (err != 0) {
        QUIC_LOGE("SystemGetaddrinfo: memset_s failed, error: %d", err);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    char portStr[PORT_STR_BUF_SIZE];
    int ret = snprintf_s(portStr, sizeof(portStr), sizeof(portStr) - 1, "%u", port);
    if (ret < 0) {
        QUIC_LOGE("SystemGetaddrinfo: snprintf_s failed for port, error: %d", ret);
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    ret = getaddrinfo(host, portStr, &hints, &res);
    if (ret != 0) {
        QUIC_LOGE("getaddrinfo failed, error: %s", gai_strerror(ret));
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    struct addrinfo *p = res;
    while (p != nullptr) {
        char ipStr[INET6_ADDRSTRLEN] = {0};

        if (p->ai_family == AF_INET) {
            struct sockaddr_in *ipv4 = reinterpret_cast<struct sockaddr_in *>(p->ai_addr);
            inet_ntop(AF_INET, &(ipv4->sin_addr), ipStr, INET_ADDRSTRLEN);
        } else if (p->ai_family == AF_INET6) {
            struct sockaddr_in6 *ipv6 = reinterpret_cast<struct sockaddr_in6 *>(p->ai_addr);
            inet_ntop(AF_INET6, &(ipv6->sin6_addr), ipStr, INET6_ADDRSTRLEN);
        }

        if (strlen(ipStr) > 0) {
            DnsResult result;
            result.ip = std::string(ipStr);
            result.port = port;
            results.push_back(result);
        }

        p = p->ai_next;
    }

    freeaddrinfo(res);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode PerformCustomDnsResolution(QuicConnectionContext *connCtx, const char *host, uint16_t port,
                                             std::vector<DnsResult> &results)
{
    QUIC_LOGI("Using custom DNS callback for resolution");

    Rcp_QuicIpAddress ipAddress = connCtx->dnsFunction(connCtx->handle, connCtx->userObject, host, port);
    if (ipAddress.ip[0] == '\0') {
        QUIC_LOGE("Custom DNS callback returned empty IP address");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    DnsResult result;
    result.ip = std::string(ipAddress.ip);
    result.port = port;
    results.push_back(result);
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode ValidateStaticDnsIp(const QuicConnectionContext *connCtx, bool &isIPv4, bool &isIPv6)
{
    struct in_addr ipv4Addr;
    struct in6_addr ipv6Addr;
    isIPv4 = (inet_pton(AF_INET, connCtx->staticDnsIpAddresses.c_str(), &ipv4Addr) == 1);
    isIPv6 = (inet_pton(AF_INET6, connCtx->staticDnsIpAddresses.c_str(), &ipv6Addr) == 1);
    if (!isIPv4 && !isIPv6) {
        QUIC_LOGE("Invalid static DNS IP address");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    if (connCtx->ipResolve == RCP_QUIC_IP_RESOLVE_V4 && !isIPv4) {
        QUIC_LOGE("Static DNS rule returned IPv6 address, but RCP_QUIC_CONN_IP_RESOLVE_V4 specified");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }
    if (connCtx->ipResolve == RCP_QUIC_IP_RESOLVE_V6 && !isIPv6) {
        QUIC_LOGE("Static DNS rule returned IPv4 address, but RCP_QUIC_CONN_IP_RESOLVE_V6 specified");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode PerformStaticDnsResolution(QuicConnectionContext *connCtx, const char *host, uint16_t port,
                                             std::vector<DnsResult> &results)
{
    QUIC_LOGI("Using static DNS rule");
    bool isIPv4 = false;
    bool isIPv6 = false;
    Rcp_QuicErrorCode ret = ValidateStaticDnsIp(connCtx, isIPv4, isIPv6);
    if (ret != RCP_QUIC_ERROR_CODE_SUCCESS) {
        return ret;
    }

    DnsResult result;
    result.ip = connCtx->staticDnsIpAddresses;
    result.port = port;
    results.push_back(result);
    connCtx->stats.dnsTimeMs = 0;
    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode PerformDnsResolution(QuicConnectionContext *connCtx, const char *host, uint16_t port,
                                       std::vector<DnsResult> &results)
{
    if (connCtx == nullptr || host == nullptr) {
        QUIC_LOGE("Invalid parameters for DNS resolution");
        return RCP_QUIC_ERROR_CODE_INVALID_PARAM;
    }

    if (!connCtx->staticDnsIpAddresses.empty()) {
        return PerformStaticDnsResolution(connCtx, host, port, results);
    }

    connCtx->stats.dnsStartTimeTicks =
        static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());

    Rcp_QuicErrorCode ret;
    if (connCtx->dnsFunction != nullptr) {
        ret = PerformCustomDnsResolution(connCtx, host, port, results);
    } else {
        ret = PerformSystemDnsResolution(host, port, results);
        if (ret != RCP_QUIC_ERROR_CODE_SUCCESS) {
            return ret;
        }
        ret = FilterDnsResultsByIpResolve(connCtx, host, port, results);
    }

    if (ret != RCP_QUIC_ERROR_CODE_SUCCESS) {
        return ret;
    }
    if (results.empty()) {
        QUIC_LOGE("DNS resolution returned no results");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }

    auto startDuration = std::chrono::steady_clock::duration(connCtx->stats.dnsStartTimeTicks);
    auto startTime = std::chrono::steady_clock::time_point(startDuration);
    auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startTime);
    connCtx->stats.dnsTimeMs = std::max(UINT32_C(1), static_cast<uint32_t>(durationMs.count()));

    QUIC_LOGI("DNS resolution completed, took %u ms, found %zu results", connCtx->stats.dnsTimeMs,
        results.size());

    return RCP_QUIC_ERROR_CODE_SUCCESS;
}

Rcp_QuicErrorCode QuicDnsPerformDnsAndSetAddress(QuicConnectionContext *connCtx, const char *serverName, uint16_t port)
{
    std::vector<DnsResult> dnsResults;
    Rcp_QuicErrorCode dnsRet = PerformDnsResolution(connCtx, serverName, port, dnsResults);
    if (dnsRet != RCP_QUIC_ERROR_CODE_SUCCESS) {
        QUIC_LOGE("PerformDnsAndSetAddress: DNS resolution failed");
        return dnsRet;
    }

    if (dnsResults.empty()) {
        QUIC_LOGE("PerformDnsAndSetAddress: No DNS results");
        return RCP_QUIC_ERROR_CODE_FAILED;
    }
    std::string peerAddr = dnsResults[0].ip;
    return ConfigureServerAddress(peerAddr, connCtx->config, port);
}