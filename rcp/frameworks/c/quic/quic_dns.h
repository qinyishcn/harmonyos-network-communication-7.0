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

#ifndef REMOTE_COMMUNICATION_QUIC_DNS_H
#define REMOTE_COMMUNICATION_QUIC_DNS_H

#include "quic_eat_setopt.h"

inline constexpr size_t MAX_BYTES_TO_HEX_LEN = 4096;
inline constexpr size_t HEX_BUF_SIZE = 4;
inline constexpr size_t PORT_STR_BUF_SIZE = 8;

typedef struct DnsResult {
    std::string ip;
    uint16_t port;
} DnsResult;

Rcp_QuicErrorCode QuicDnsPerformDnsAndSetAddress(QuicConnectionContext *ctx, const char *serverName, uint16_t port);
Rcp_QuicErrorCode PerformDnsResolution(QuicConnectionContext *ctx, const char *host, uint16_t port,
                                       std::vector<DnsResult> &results);
Rcp_QuicErrorCode PerformStaticDnsResolution(QuicConnectionContext *conn, const char *host, uint16_t port,
                                             std::vector<DnsResult> &results);
Rcp_QuicErrorCode ValidateStaticDnsIp(const QuicConnectionContext *conn, bool &isIPv4, bool &isIPv6);
Rcp_QuicErrorCode PerformCustomDnsResolution(QuicConnectionContext *conn, const char *host, uint16_t port,
                                             std::vector<DnsResult> &results);
Rcp_QuicErrorCode FilterDnsResultsByIpResolve(QuicConnectionContext *conn, const char *host, uint16_t port,
                                              std::vector<DnsResult> &results);
Rcp_QuicErrorCode ConfigureServerAddress(std::string perrAddr, EAT_Config &config, uint16_t port);
Rcp_QuicErrorCode PerformSystemDnsResolution(const char *host, uint16_t port, std::vector<DnsResult> &results);

#endif // REMOTE_COMMUNICATION_QUIC_DNS_H
