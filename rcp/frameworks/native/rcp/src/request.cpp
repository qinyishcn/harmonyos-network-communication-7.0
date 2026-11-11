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

#include <atomic>

#include "rcp/curl/curl_request_parser.h"
#include "rcp/request.h"

namespace OHOS::NetStackExt::Rcp {
Request::~Request() = default;

void Request::SetUrl(const std::string &url)
{
    url_ = url;
}

void Request::SetMethod(const std::string &method)
{
    method_ = method;
}

void Request::AddHeader(const std::string &name, const std::string &value)
{
    if (headers_ == nullptr) {
        headers_ = std::make_shared<Headers>();
    }
    headers_->operator[](name).emplace_back(value);
}

void Request::SetHeaders(const std::shared_ptr<Headers> &headers)
{
    headers_ = headers;
}

void Request::SetContent(const std::shared_ptr<RequestContent> &content)
{
    content_ = content;
}

void Request::SetConfiguration(const Configuration &configuration)
{
    configuration_ = configuration;
}

void Request::SetConnectOnly(bool connectOnly)
{
    connectOnly_ = connectOnly;
}

bool Request::IsConnectOnly() const
{
    return connectOnly_;
}

std::string Request::GetId() const
{
    return id_;
}

std::string Request::GenerateId()
{
    static std::atomic<uint64_t> id = 0;
    return std::to_string(id++);
}

std::string Request::GetMethod()
{
    return method_;
}

Configuration Request::GetConfiguration() const
{
    return configuration_;
}

std::shared_ptr<RequestContent> Request::GetContent()
{
    return content_;
}

std::shared_ptr<Headers> Request::GetHeaders()
{
    return headers_;
}

Url Request::GetUrl() const
{
    return url_;
}

TransferRange Request::GetTransferRange() const
{
    return transferRange_;
}

RequestCookies Request::GetRequestCookies() const
{
    return cookies_;
}

void Request::SetRequestCookies(const RequestCookies &cookies)
{
    cookies_ = cookies;
}

void Request::SetTransferRange(const TransferRange &range)
{
    transferRange_ = range;
}

void Request::AssociateData(const std::any &data)
{
    std::lock_guard lock(associatedDataMutex_);
    associatedData_ = data;
}

void Request::SetCookiesIdentifier(std::string &&identifier)
{
    cookieRepoIdentifier_ = identifier;
}

void Request::SetSessionPathPreference(PathPreference &&pathPreference)
{
    configuration_.transferConfiguration.sessionPathPreference = pathPreference;
}
std::string &Request::GetCookieRepoIdent()
{
    return cookieRepoIdentifier_;
}

std::any Request::GetAssociatedData() const
{
    std::shared_lock lock(associatedDataMutex_);
    return associatedData_;
}

bool Request::IsValidTimeout() const
{
    return configuration_.transferConfiguration.timeout.inactivityMs.has_value();
}

RequestTracer::Trace &Request::GetTrace()
{
    return trace_;
}
} // namespace OHOS::NetStackExt::Rcp
