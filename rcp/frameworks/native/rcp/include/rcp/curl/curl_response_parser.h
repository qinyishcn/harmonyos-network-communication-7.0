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

#ifndef REMOTE_COMMUNICATION_CURL_RESPONSE_PARSER_H
#define REMOTE_COMMUNICATION_CURL_RESPONSE_PARSER_H

#include "curl/curl.h"
#include <arpa/inet.h>
#include "rcp/response.h"

namespace OHOS::NetStackExt::Rcp {
class ResponseParser;
class CurlResponseParser : public ResponseParser {
public:
    friend class ResponseParser;
    CurlResponseParser() = default;
    ~CurlResponseParser() override = default;

    [[nodiscard]] uint32_t Parse(const std::shared_ptr<Response> &response, std::any data) override;
    static void DumpErrorInfo(CURLcode resultCode, CURL *handle, const std::string &taskId,
                              const std::shared_ptr<Response> &response);
    static void InitializeTimeInfo(const std::shared_ptr<Response> &response, CURL *curl);

private:
    static void AddTimeInfo(const TimeInfo &timeInfo, const std::shared_ptr<Response> &response);
    static void ReportNetworkQuality(const std::shared_ptr<Response> &response, CURL *curl);
    static uint32_t GetTimeInfoFromCurl(CURL *curl, TimeInfo &timeInfo);
    static void GetExtendInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo);
    static void GetTlsInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo);
    static void GetTcpInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo);
    static void GetTcpConnectInfoFromCurl(CURL *curl, ExtendResponseInfo &extendInfo);
    static uint32_t GetDataFromCurl(const std::shared_ptr<Response> &response, CURL *curl);
    static curl_off_t GetSizeFromCurl(const std::shared_ptr<Response> &response, CURL *curl);
    static bool MethodForPost(const std::string &method);
    static void DumpPerformTime(const std::shared_ptr<Response> &response, const TimeInfo &timeInfo, curl_off_t size);
    static void SendNetworkProfiler(const std::shared_ptr<Response> &response, const TimeInfo &timeInfo);
    static void AddContentLengthExtInfo(const std::shared_ptr<Response> &response);
    static void SanitizeConnectOnlyResponse(const std::shared_ptr<Response> &response);
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_CURL_RESPONSE_PARSER_H */
