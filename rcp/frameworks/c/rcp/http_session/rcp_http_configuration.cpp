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

#include "rcp_http_configuration.h"
#include "rcp/configuration.h"
#include "rcp/connection_configuration.h"
#include "rcp/session.h"
#include "rcp_common_utils.h"

#define PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, handlerName, func)                      \
    do {                                                                                                  \
        if ((cEventsHandler)->handlerName.callback) {                                                     \
            (tracingConfiguration).httpEventsHandler.handlerName = (func)((cEventsHandler)->handlerName); \
        }                                                                                                 \
    } while (0)

using namespace OHOS::NetStackExt::Rcp;

namespace OHOS::NetStackExt::RcpC {
static OnVoidCallback RcpMakeOnVoidCallback(const Rcp_OnVoidCallback &cOnVoid)
{
    return [callback = cOnVoid.callback, usrCtx = cOnVoid.usrObject]() {
        if (callback) {
            callback(usrCtx);
        }
    };
}

static OnDataReceiveCallback RcpMakeOnDataReceiveCallback(const Rcp_OnDataReceiveCallback &cOnDataReceive)
{
    return [callback = cOnDataReceive.callback,
            usrCtx = cOnDataReceive.usrObject](const std::shared_ptr<std::string> &data) -> size_t {
        if (data == nullptr || callback == nullptr) {
            return 0;
        }
        const char *charData = data->c_str();
        return callback(usrCtx, charData);
    };
}

static OnProgressCallback RcpMakeOnProgressCallback(const Rcp_OnProgressCallback &cOnProgress)
{
    return [callback = cOnProgress.callback, usrCtx = cOnProgress.usrObject](uint64_t totalSize,
                                                                             uint64_t transferredSize) {
        if (callback) {
            callback(usrCtx, totalSize, transferredSize);
        }
    };
}

static OnHeaderReceiveCallback RcpMakeOnHeaderReceiveCallback(const Rcp_OnHeaderReceiveCallback &cOnHeaderReceive)
{
    return [callback = cOnHeaderReceive.callback,
            usrCtx = cOnHeaderReceive.usrObject](const std::shared_ptr<Headers> &headers) {
        if (headers == nullptr || callback == nullptr) {
            return;
        }
        // headers need to be released in callback function
        return callback(usrCtx, RcpToCHeaders(headers));
    };
}

static void RcpToCppSessionListener(SessionListener &sessionListener, const Rcp_SessionListener &cSessionListener)
{
    sessionListener.onClosed = cSessionListener.onClosed;
    sessionListener.onCanceled = cSessionListener.onCanceled;
}

Rcp_Headers *RcpToCHeaders(const std::shared_ptr<Headers> &headers)
{
    Rcp_Headers *cHeaders = HMS_Rcp_CreateHeaders();
    if (cHeaders == nullptr) {
        return nullptr;
    }

    // std::unordered_map<std::string, std::vector<std::string>>
    for (const auto &header : *headers) {
        std::string key = header.first;
        const auto headerValues = header.second;
        for (const auto &headerValue : headerValues) {
            (void)HMS_Rcp_SetHeaderValue(cHeaders, key.c_str(), headerValue.c_str());
        }
    }

    return cHeaders;
}

static void RcpToCppTransferConfiguration(TransferConfiguration &transferConfiguration,
                                          const Rcp_TransferConfiguration &cTransferConfiguration)
{
    transferConfiguration.assumesHTTP3Capable = cTransferConfiguration.assumesHTTP3Capable;
    transferConfiguration.autoRedirect = cTransferConfiguration.autoRedirect;
    transferConfiguration.pathPreference = static_cast<PathPreference>(cTransferConfiguration.pathPreference);

    if (cTransferConfiguration.timeout.connectMs != 0) {
        transferConfiguration.timeout.connectMs = static_cast<int64_t>(cTransferConfiguration.timeout.connectMs);
    }
    if (cTransferConfiguration.timeout.transferMs != 0) {
        transferConfiguration.timeout.transferMs = static_cast<int64_t>(cTransferConfiguration.timeout.transferMs);
    }
}

static void RcpToCppInfoToCollect(TracingConfiguration &tracingConfiguration,
                                  const Rcp_TracingConfiguration &cTracingConfiguration)
{
    tracingConfiguration.infoToCollect.incomingData = cTracingConfiguration.infoToCollect.incomingData;
    tracingConfiguration.infoToCollect.incomingHeader = cTracingConfiguration.infoToCollect.incomingHeader;
    tracingConfiguration.infoToCollect.incomingSslData = cTracingConfiguration.infoToCollect.incomingSslData;
    tracingConfiguration.infoToCollect.outgoingData = cTracingConfiguration.infoToCollect.outgoingData;
    tracingConfiguration.infoToCollect.outgoingHeader = cTracingConfiguration.infoToCollect.outgoingHeader;
    tracingConfiguration.infoToCollect.outgoingSslData = cTracingConfiguration.infoToCollect.outgoingSslData;
    tracingConfiguration.infoToCollect.textual = cTracingConfiguration.infoToCollect.textual;
}

static void RcpToCppHttpEventsHandler(TracingConfiguration &tracingConfiguration,
                                      const Rcp_TracingConfiguration &cTracingConfiguration)
{
    auto cEventsHandler = &cTracingConfiguration.httpEventsHandler;
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onDataReceive, RcpMakeOnDataReceiveCallback);
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onDownloadProgress, RcpMakeOnProgressCallback);
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onUploadProgress, RcpMakeOnProgressCallback);
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onHeaderReceive, RcpMakeOnHeaderReceiveCallback);
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onDataEnd, RcpMakeOnVoidCallback);
    PARSE_EVENT_HANDLER(cEventsHandler, tracingConfiguration, onCanceled, RcpMakeOnVoidCallback);
}

static bool RcpSwitchTracingConfigurationVerbose(TracingConfiguration &tracingConfiguration)
{
    const InfoToCollect *infoToCollect = &tracingConfiguration.infoToCollect;
    return tracingConfiguration.verbose || infoToCollect->incomingData || infoToCollect->incomingHeader ||
           infoToCollect->incomingSslData || infoToCollect->outgoingData || infoToCollect->outgoingHeader ||
           infoToCollect->outgoingSslData || infoToCollect->textual;
}

static void RcpToCppTracingConfiguration(TracingConfiguration &tracingConfiguration,
                                         const Rcp_TracingConfiguration &cTracingConfiguration)
{
    // tracingConfiguration
    tracingConfiguration.collectTimeInfo = cTracingConfiguration.collectTimeInfo;
    // infoToCollect
    RcpToCppInfoToCollect(tracingConfiguration, cTracingConfiguration);
    tracingConfiguration.verbose = RcpSwitchTracingConfigurationVerbose(tracingConfiguration);
    // httpEventsHandler
    RcpToCppHttpEventsHandler(tracingConfiguration, cTracingConfiguration);
}

static void RcpToCppCertificateAuthority(CertificateAuthority &certificateAuthority,
                                         const Rcp_CertificateAuthority *cCertificateAuthority)
{
    if (cCertificateAuthority != nullptr) {
        certificateAuthority.content = HMS_Rcp_ToString(cCertificateAuthority->content);
        certificateAuthority.filePath = HMS_Rcp_ToString(cCertificateAuthority->filePath);
        certificateAuthority.folderPath = HMS_Rcp_ToString(cCertificateAuthority->folderPath);
    }
}

void RcpToCppSecurityConfiguration(SecurityConfiguration &securityConfiguration,
                                   const Rcp_SecurityConfiguration &cSecurityConfiguration)
{
    if (cSecurityConfiguration.remoteValidationType == RCP_REMOTE_VALIDATION_SKIP) {
        securityConfiguration.skipCertificatesValidation = true;
    } else if (cSecurityConfiguration.remoteValidationType == RCP_REMOTE_VALIDATION_CERTIFICATE_AUTHORITY) {
        // Rcp_CertificateAuthority certificateAuthority
        RcpToCppCertificateAuthority(securityConfiguration.certificateAuthority,
                                     &cSecurityConfiguration.certificateAuthority);
    }

    // Rcp_ClientCertificate certificate;
    securityConfiguration.certificate.content = HMS_Rcp_ToString(cSecurityConfiguration.certificate.content);
    securityConfiguration.certificate.filePath = HMS_Rcp_ToString(cSecurityConfiguration.certificate.filePath);

    const char *key = cSecurityConfiguration.certificate.key;
    // why should here judge Empty or not? the old logic did this, need to check it later, maybe it should be deleted.
    if (key != nullptr && securityConfiguration.certificate.key.Empty()) {
        CommonUtils::SecureData secureKey(key);
        securityConfiguration.certificate.key.Swap(secureKey);
    }
    if (cSecurityConfiguration.certificate.keyPassword != nullptr) {
        CommonUtils::SecureData secureKeyPassword(cSecurityConfiguration.certificate.keyPassword);
        securityConfiguration.certificate.keyPassword.Swap(secureKeyPassword);
    }
    securityConfiguration.certificate.type = static_cast<CertType>(cSecurityConfiguration.certificate.type);

    // Rcp_ServerAuthentication serverAuthentication
    securityConfiguration.serverAuthentication.authenticationType =
        static_cast<AuthenticationType>(cSecurityConfiguration.serverAuthentication.authenticationType);
    if (cSecurityConfiguration.serverAuthentication.credential.username) {
        CommonUtils::SecureData secureUsername(cSecurityConfiguration.serverAuthentication.credential.username);
        securityConfiguration.serverAuthentication.credential.username.Swap(secureUsername);
    }
    if (cSecurityConfiguration.serverAuthentication.credential.password) {
        CommonUtils::SecureData securePassword(cSecurityConfiguration.serverAuthentication.credential.password);
        securityConfiguration.serverAuthentication.credential.password.Swap(securePassword);
    }
}

static void RcpSetCppExclusionUrl(WebProxy &webProxy, const Rcp_WebProxy &cWebProxy)
{
    UrlVec urlVec;
    Rcp_Urls *cUrls = cWebProxy.exclusions.data.urls;
    if (cUrls != nullptr) {
        while (cUrls != nullptr) {
            if (cUrls->url != nullptr) {
                urlVec.emplace_back(cUrls->url);
            }
            cUrls = cUrls->next;
        }
        webProxy.exclusions.SetUrlVec(urlVec);
    }
}

static void RcpSetCppExclusionFunction(WebProxy &webProxy, const Rcp_WebProxy &cWebProxy)
{
    Rcp_ExclusionFunction cExclusionFunction = cWebProxy.exclusions.data.exclusionFunction;
    if (cExclusionFunction != nullptr) {
        ExclusionFunction exclusionFunction = [cExclusionFunction](const Url &url) {
            const char *cUrl = url.c_str();
            return cExclusionFunction(cUrl);
        };
        webProxy.exclusions.SetExclusionFunction(exclusionFunction);
    }
}

static void RcpToCppWebProxy(WebProxy &webProxy, const Rcp_WebProxy &cWebProxy)
{
    webProxy.url = HMS_Rcp_ToString(cWebProxy.url);
    webProxy.createTunnel = (ProxyTunnelMode)cWebProxy.createTunnel;

    switch (cWebProxy.exclusions.type) {
        case RCP_EXCLUSION_USE_URL_ARRAY:
            RcpSetCppExclusionUrl(webProxy, cWebProxy);
            break;
        case RCP_EXCLUSION_USE_CALLBACK:
            RcpSetCppExclusionFunction(webProxy, cWebProxy);
            break;
        default:
            break;
    }

    // typedef struct Rcp_SecurityConfiguration
    RcpToCppSecurityConfiguration(webProxy.securityConfiguration, cWebProxy.securityConfiguration);
}

static void RcpToCppProxyConfiguration(ProxyConfiguration &proxyConfiguration,
                                       const Rcp_ProxyConfiguration &cProxyConfiguration)
{
    proxyConfiguration.proxyType = static_cast<ProxyType>(cProxyConfiguration.proxyType);

    // Rcp_WebProxy customProxy
    if (cProxyConfiguration.proxyType == RCP_PROXY_CUSTOM) {
        RcpToCppWebProxy(proxyConfiguration.customProxy, cProxyConfiguration.customProxy);
    }
}

static void RcpSetCppDnsServers(const std::shared_ptr<DnsRule> &dnsRules, Rcp_DnsRule *cDnsRules)
{
    if (cDnsRules->data.dnsServers != nullptr) {
        // dnsServers -> std::vector<IpAndPort>
        DnsServers dnsServers;
        Rcp_DnsServers *cDnsServer = cDnsRules->data.dnsServers;
        while (cDnsServer != nullptr) {
            IpAndPort ipAndPort;
            ipAndPort.ip = std::string(cDnsServer->ipAndPort.ip);
            ipAndPort.port = cDnsServer->ipAndPort.port;
            dnsServers.emplace_back(ipAndPort);
            cDnsServer = cDnsServer->next;
        }
        dnsRules->SetDnsServers(dnsServers);
    }
}

static void RcpSetCppDnsStaticDnsRules(const std::shared_ptr<DnsRule> &dnsRules, Rcp_DnsRule *cDnsRules)
{
    if (cDnsRules->data.staticDnsRule != nullptr) {
        // staticDnsRule -> std::vector<StaticDnsRuleItem>
        StaticDnsRule staticDnsRules;
        Rcp_StaticDnsRule *cDnsStaticDnsRules = cDnsRules->data.staticDnsRule;
        while (cDnsStaticDnsRules != nullptr) {
            StaticDnsRuleItem staticDnsRuleItem;
            staticDnsRuleItem.host = std::string(cDnsStaticDnsRules->staticDnsRule.host);
            staticDnsRuleItem.port = cDnsStaticDnsRules->staticDnsRule.port;
            Rcp_IpAddress *cStaticDnsRuleIpAddresses = cDnsStaticDnsRules->staticDnsRule.ipAddresses;
            while (cStaticDnsRuleIpAddresses != nullptr) {
                staticDnsRuleItem.ipAddresses.emplace_back(cStaticDnsRuleIpAddresses->ipAddress);
                cStaticDnsRuleIpAddresses = cStaticDnsRuleIpAddresses->next;
            }
            staticDnsRules.emplace_back(staticDnsRuleItem);
            cDnsStaticDnsRules = cDnsStaticDnsRules->next;
        }
        dnsRules->SetStaticDnsRule(staticDnsRules);
    }
}

static void RcpSetCppDnsDynamicDnsRules(const std::shared_ptr<DnsRule> &dnsRules, Rcp_DnsRule *cDnsRules)
{
    if (cDnsRules->data.dynamicDnsRule != nullptr) {
        // dynamicDnsRule -> std::function<std::vector<std::string>(const std::string &host, uint16_t port)>
        DynamicDnsRule dynamicDnsRule = [cDnsRules](const std::string &host,
                                                    uint16_t port) -> std::vector<std::string> {
            const char *cHost = host.c_str();
            Rcp_IpAddress *cResult = cDnsRules->data.dynamicDnsRule(cHost, port);
            std::vector<std::string> dynamicDnsRules;
            while (cResult != nullptr) {
                dynamicDnsRules.emplace_back(cResult->ipAddress);
                Rcp_IpAddress *delNode = cResult;
                cResult = cResult->next;
                free(delNode);
            }
            return dynamicDnsRules;
        };
        dnsRules->SetDynamicDnsRule(dynamicDnsRule);
    }
}

static void RcpToCppDnsRules(const std::shared_ptr<DnsRule> &dnsRules, Rcp_DnsRule *cDnsRules)
{
    if (dnsRules == nullptr || cDnsRules == nullptr) {
        return;
    }
    switch (cDnsRules->type) {
        case RCP_DNS_RULE_DNS_SERVERS:
            RcpSetCppDnsServers(dnsRules, cDnsRules);
            break;
        case RCP_DNS_RULE_STATIC:
            RcpSetCppDnsStaticDnsRules(dnsRules, cDnsRules);
            break;
        case RCP_DNS_RULE_DYNAMIC:
            RcpSetCppDnsDynamicDnsRules(dnsRules, cDnsRules);
            break;
        default:
            break;
    }
}

static void RcpToCppDnsConfiguration(DnsConfiguration &dnsConfiguration, const Rcp_DnsConfiguration &cDnsConfiguration)
{
    dnsConfiguration.dnsRules = std::make_shared<DnsRule>();
    RcpToCppDnsRules(dnsConfiguration.dnsRules, cDnsConfiguration.dnsRules);

    dnsConfiguration.dnsOverHttps.skipCertificatesValidation =
        cDnsConfiguration.dnsOverHttps.skipCertificatesValidation;
    dnsConfiguration.dnsOverHttps.url = HMS_Rcp_ToString(cDnsConfiguration.dnsOverHttps.url);
}

void RcpToCppConfiguration(Configuration &configuration, const Rcp_Configuration *cConfiguration)
{
    if (cConfiguration == nullptr) {
        return;
    }
    // convert transferConfiguration
    RcpToCppTransferConfiguration(configuration.transferConfiguration, cConfiguration->transferConfiguration);

    // convert tracingConfiguration
    RcpToCppTracingConfiguration(configuration.tracingConfiguration, cConfiguration->tracingConfiguration);

    // convert proxyConfiguration
    RcpToCppProxyConfiguration(configuration.proxyConfiguration, cConfiguration->proxyConfiguration);

    // convert dnsConfiguration
    RcpToCppDnsConfiguration(configuration.dnsConfiguration, cConfiguration->dnsConfiguration);

    // convert securityConfiguration
    RcpToCppSecurityConfiguration(configuration.securityConfiguration, cConfiguration->securityConfiguration);
}

static void RcpToCppConnectionConfiguration(ConnectionConfiguration &connectionConfiguration,
                                            const Rcp_ConnectionConfiguration &cConnectionConfiguration)
{
    if (cConnectionConfiguration.maxConnectionsPerHost > 0) {
        connectionConfiguration.maxConnectionsPerHost = cConnectionConfiguration.maxConnectionsPerHost;
    }
    if (cConnectionConfiguration.maxTotalConnections > 0) {
        connectionConfiguration.maxTotalConnections = cConnectionConfiguration.maxTotalConnections;
    }
    if (cConnectionConfiguration.maxCacheConnections > 0) {
        connectionConfiguration.maxConnects = cConnectionConfiguration.maxCacheConnections;
    }
}

std::shared_ptr<SessionConfiguration> RcpToCppSessionConfiguration(
    const Rcp_SessionConfiguration *cSessionConfiguration)
{
    std::shared_ptr<SessionConfiguration> sessionConfiguration = std::make_shared<SessionConfiguration>();
    if (cSessionConfiguration == nullptr) {
        return sessionConfiguration;
    }
    sessionConfiguration->headers = RcpToCppHeaders(cSessionConfiguration->headers);
    RequestCookies requestCookies;
    RcpToCppRequestCookies(cSessionConfiguration->cookies, requestCookies);
    sessionConfiguration->cookies = requestCookies.empty() ? std::nullopt : std::optional(requestCookies);

    // convert sessionListener
    RcpToCppSessionListener(sessionConfiguration->sessionListener, cSessionConfiguration->sessionListener);

    // convert connectionConfiguration
    RcpToCppConnectionConfiguration(sessionConfiguration->connectionConfiguration,
                                    cSessionConfiguration->connectionConfiguration);

    RcpToCppConfiguration(sessionConfiguration->requestConfiguration, cSessionConfiguration->requestConfiguration);

    return sessionConfiguration;
}
} // namespace OHOS::NetStackExt::RcpC