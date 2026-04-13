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
