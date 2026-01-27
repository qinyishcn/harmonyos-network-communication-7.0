/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_DNS_RULE_H
#define REMOTE_COMMUNICATION_CURL_DNS_RULE_H

#include "rcp/configuration.h"
#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {
[[nodiscard]] std::shared_ptr<curl_slist> CurlParseStaticDnsRule(const std::shared_ptr<DnsRule> &dnsRule,
                                                                 std::vector<std::string> &validate);
[[nodiscard]] std::shared_ptr<curl_slist> CurlParseDynamicDnsRule(const Url &url,
                                                                  const std::shared_ptr<DnsRule> &dnsRule,
                                                                  std::vector<std::string> &validate);
[[nodiscard]] std::shared_ptr<curl_slist> CurlParseStaticDnsRuleHappyEyeball(const std::shared_ptr<DnsRule> &dnsRule,
                                                                             std::vector<std::string> &validate);
[[nodiscard]] std::shared_ptr<curl_slist> CurlParseDynamicDnsRuleHappyEyeball(const Url &url,
                                                                              const std::shared_ptr<DnsRule> &dnsRule,
                                                                              std::vector<std::string> &validate);
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_CURL_DNS_RULE_H */
