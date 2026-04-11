/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "curl/curl.h"

#include "rcp/curl/curl_dns_rule.h"
#include "rcp_native_common_utils.h"

namespace OHOS::NetStackExt::Rcp {
std::shared_ptr<curl_slist> CurlParseStaticDnsRule(const std::shared_ptr<DnsRule> &dnsRule,
                                                   std::vector<std::string> &validate)
{
    if (dnsRule->GetType() != typeid(StaticDnsRule)) {
        return {};
    }
    curl_slist *list = nullptr;
    for (const auto &item : dnsRule->ToStaticDnsRule()) {
        for (const auto &ip : item.ipAddresses) {
            validate.emplace_back(std::to_string(CommonUtils::DetectIPType(ip)));
            std::string s;
            // port is needed
            s.append(item.host).append(":").append(std::to_string(item.port)).append(":").append(ip);
            // curl_slist_append appends a string to a linked list of strings. The existing list should be passed as
            // the first argument and the new list is returned from this function. Pass in NULL in the list argument
            // to create a new list. The specified string has been appended when this function returns.
            // curl_slist_append copies the string.
            list = curl_slist_append(list, s.c_str());
        }
    }
    return {list, curl_slist_free_all};
}

std::shared_ptr<curl_slist> CurlParseDynamicDnsRule(const Url &url, const std::shared_ptr<DnsRule> &dnsRule,
                                                    std::vector<std::string> &validate)
{
    if (dnsRule->GetType() != typeid(DynamicDnsRule)) {
        return {};
    }
    std::string host;
    uint16_t port = 0;
    CommonUtils::ParseUrlStr(url, host, port);
    auto func = dnsRule->ToDynamicDnsRule();
    if (!func) {
        return {};
    }
    auto ipAddresses = func(host, port);
    curl_slist *list = nullptr;
    for (const auto &ip : ipAddresses) {
        validate.emplace_back(std::to_string(CommonUtils::DetectIPType(ip)));
        std::string s;
        s.append(host).append(":").append(std::to_string(port)).append(":").append(ip);
        list = curl_slist_append(list, s.c_str());
    }
    return {list, curl_slist_free_all};
}

static curl_slist *GetHappyEyeballDnsRule(const std::string &host, uint16_t port,
                                          const std::vector<std::string> &ipAddresses, curl_slist *list,
                                          std::vector<std::string> &validate)
{
    if (ipAddresses.empty()) {
        return list;
    }
    std::string s;
    s.append(host).append(":").append(std::to_string(port)).append(":");
    for (size_t i = 0; i < ipAddresses.size(); ++i) {
        validate.emplace_back(std::to_string(CommonUtils::DetectIPType(ipAddresses[i])));
        s.append(ipAddresses[i]);
        if (i != ipAddresses.size() - 1) {
            s.append(",");
        }
    }
    return curl_slist_append(list, s.c_str());
}

std::shared_ptr<curl_slist> CurlParseStaticDnsRuleHappyEyeball(const std::shared_ptr<DnsRule> &dnsRule,
                                                               std::vector<std::string> &validate)
{
    if (dnsRule->GetType() != typeid(StaticDnsRule)) {
        return {};
    }
    curl_slist *list = nullptr;
    for (const auto &item : dnsRule->ToStaticDnsRule()) {
        list = GetHappyEyeballDnsRule(item.host, item.port, item.ipAddresses, list, validate);
    }
    if (list == nullptr) {
        return {};
    }
    return {list, curl_slist_free_all};
}

std::shared_ptr<curl_slist> CurlParseDynamicDnsRuleHappyEyeball(const Url &url, const std::shared_ptr<DnsRule> &dnsRule,
                                                                std::vector<std::string> &validate)
{
    if (dnsRule->GetType() != typeid(DynamicDnsRule)) {
        return {};
    }
    std::string host;
    uint16_t port = 0;
    CommonUtils::ParseUrlStr(url, host, port);
    auto func = dnsRule->ToDynamicDnsRule();
    if (!func) {
        return {};
    }
    auto ipAddresses = func(host, port);
    auto list = GetHappyEyeballDnsRule(host, port, ipAddresses, nullptr, validate);
    if (list == nullptr) {
        return {};
    }
    return {list, curl_slist_free_all};
}
} // namespace OHOS::NetStackExt::Rcp