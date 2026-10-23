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

#include "rcp/cache/response/response_serialization.h"

#include <cstdint>
#include <memory>
#include "securec.h"
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "rcp/cache/cache_errors.h"
#include "rcp/error.h"
#include "rcp/http_options.h"

using json = nlohmann::json;
namespace OHOS::NetStackExt::Rcp::Cache::RSerialization {

constexpr size_t HEADER_SIZE = 12;

struct FieldNames {
    static constexpr const char *OriginalRequestId = "id";
    static constexpr const char *StatusCode = "sc";
    static constexpr const char *EffectiveUrl = "eu";
    static constexpr const char *ReasonPhrase = "rp";
    static constexpr const char *HttpVersion = "hv";
    static constexpr const char *TimeStamp = "ts";
    static constexpr const char *Headers = "hd";
};

static std::string StringifyMetaData(const CachedResponse &response)
{
    json metaData;
    metaData[FieldNames::OriginalRequestId] = response.originalRequestId;
    metaData[FieldNames::StatusCode] = static_cast<int64_t>(response.statusCode);
    metaData[FieldNames::EffectiveUrl] = response.effectiveUrl;
    metaData[FieldNames::ReasonPhrase] = response.reasonPhrase;
    metaData[FieldNames::HttpVersion] = response.httpVersion;
    metaData[FieldNames::TimeStamp] = response.timeStamp.time_since_epoch().count();

    if (response.headers) {
        json jHeaders;

        const auto &headers = *response.headers;
        for (const auto &headerValues : headers) {
            const auto &header = headerValues.first;
            auto jHeader = json::array();
            for (const auto &value : headerValues.second) {
                jHeader.push_back(value);
            }
            jHeaders[header] = jHeader;
        }
        metaData[FieldNames::Headers] = jHeaders;
    } else {
        metaData[FieldNames::Headers] = json::object();
    }

    return metaData.dump();
}

SerializeResult Serialize(const CachedResponse &response)
{
    static auto copyError = SerializeResult::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);

    auto stringifiedMetaData = StringifyMetaData(response);
    auto buffer = std::make_shared<CacheValue>(HEADER_SIZE + stringifiedMetaData.size() + response.body.size() +
                                               response.extra.size());

    uint32_t metaDataSize = stringifiedMetaData.size();
    uint32_t extensionSize = response.extra.size();
    uint32_t bodySize = response.body.size();

    auto dest = buffer->data();
    if (memcpy_s(dest, sizeof(metaDataSize), &metaDataSize, sizeof(metaDataSize)) != EOK) {
        return copyError;
    }
    dest += sizeof(metaDataSize);
    if (memcpy_s(dest, sizeof(extensionSize), &extensionSize, sizeof(extensionSize)) != EOK) {
        return copyError;
    }
    dest += sizeof(extensionSize);
    if (memcpy_s(dest, sizeof(bodySize), &bodySize, sizeof(bodySize)) != EOK) {
        return copyError;
    }
    dest += sizeof(bodySize);

    auto metaDataSrc = reinterpret_cast<const uint8_t *>(stringifiedMetaData.data());
    if (memcpy_s(dest, stringifiedMetaData.size(), metaDataSrc, stringifiedMetaData.size()) != EOK) {
        return copyError;
    }
    dest += stringifiedMetaData.size();

    if (!response.extra.empty()) {
        if (memcpy_s(dest, response.extra.size(), response.extra.data(), response.extra.size()) != EOK) {
            return copyError;
        }
        dest += response.extra.size();
    }

    if (!response.body.empty()) {
        if (memcpy_s(dest, response.body.size(), response.body.data(), response.body.size()) != EOK) {
            return copyError;
        }
    }

    return SerializeResult::Success(buffer);
}

DeserializeResult ParseMetaData(const std::string &stringifiedMetaData)
{
    auto metaData = json::parse(stringifiedMetaData, nullptr, false);
    if (metaData.is_discarded()) {
        return DeserializeResult::Error(Errors::ResponseCache::ParseMetaData(), Error::FileSystem);
    }

    auto response = std::make_shared<CachedResponse>();
    response->statusCode = StatusCode::NONE;
    if (metaData.contains(FieldNames::OriginalRequestId) && metaData[FieldNames::OriginalRequestId].is_string()) {
        metaData[FieldNames::OriginalRequestId].get_to(response->originalRequestId);
    }
    if (metaData.contains(FieldNames::StatusCode) && metaData[FieldNames::StatusCode].is_number_integer()) {
        metaData[FieldNames::StatusCode].get_to(response->statusCode);
    }
    if (metaData.contains(FieldNames::EffectiveUrl) && metaData[FieldNames::EffectiveUrl].is_string()) {
        metaData[FieldNames::EffectiveUrl].get_to(response->effectiveUrl);
    }
    if (metaData.contains(FieldNames::ReasonPhrase) && metaData[FieldNames::ReasonPhrase].is_string()) {
        metaData[FieldNames::ReasonPhrase].get_to(response->reasonPhrase);
    }
    if (metaData.contains(FieldNames::HttpVersion) && metaData[FieldNames::HttpVersion].is_string()) {
        metaData[FieldNames::HttpVersion].get_to(response->httpVersion);
    }

    if (metaData.contains(FieldNames::TimeStamp) && metaData[FieldNames::TimeStamp].is_number()) {
        decltype(response->timeStamp.time_since_epoch().count()) ticks = 0;
        metaData[FieldNames::TimeStamp].get_to(ticks);
        response->timeStamp = decltype(response->timeStamp)(decltype(response->timeStamp.time_since_epoch())(ticks));
    }

    if (!metaData.contains(FieldNames::Headers) || !metaData[FieldNames::Headers].is_object()) {
        return DeserializeResult::Success(response);
    }

    auto jHeaders = metaData[FieldNames::Headers];

    response->headers = std::make_shared<Headers>();
    for (auto headerItr = jHeaders.begin(); headerItr != jHeaders.end(); ++headerItr) {
        auto jValues = *headerItr;
        if (!jValues.is_array()) {
            continue;
        }
        std::vector<std::string> values;
        for (auto &jValue : jValues) {
            if (jValue.is_string()) {
                values.emplace_back("");
                jValue.get_to(values.back());
            }
        }
        (*response->headers)[headerItr.key()] = values;
    }

    return DeserializeResult::Success(response);
}

DeserializeResult Deserialize(std::shared_ptr<CacheValue> &serializedResponse)
{
    static auto copyError = DeserializeResult::Error(Errors::Serialization::CopyOperation(), Error::FileSystem);

    if (!serializedResponse || serializedResponse->size() < HEADER_SIZE) {
        return DeserializeResult::Error(Errors::ResponseCache::IncorrectSerializedResponse(), Error::FileSystem);
    }
    uint32_t metaDataSize;
    uint32_t extensionSize;
    uint32_t bodySize;

    auto src = serializedResponse->data();
    if (memcpy_s(&metaDataSize, sizeof(metaDataSize), src, sizeof(metaDataSize)) != EOK) {
        return copyError;
    }
    src += sizeof(metaDataSize);
    if (memcpy_s(&extensionSize, sizeof(extensionSize), src, sizeof(extensionSize)) != EOK) {
        return copyError;
    }
    src += sizeof(extensionSize);
    if (memcpy_s(&bodySize, sizeof(bodySize), src, sizeof(bodySize)) != EOK) {
        return copyError;
    }
    src += sizeof(bodySize);

    if (metaDataSize == 0) {
        return DeserializeResult::Error(Errors::ResponseCache::CorruptedResponse(), Error::FileSystem);
    }

    uint64_t totalSize = static_cast<uint64_t>(metaDataSize) +
                         static_cast<uint64_t>(extensionSize) +
                         static_cast<uint64_t>(bodySize) +
                         static_cast<uint64_t>(HEADER_SIZE);
    if (totalSize != serializedResponse->size()) {
        return DeserializeResult::Error(Errors::ResponseCache::CorruptedResponse(), Error::FileSystem);
    }

    std::string stringifiedMetaData(src, src + metaDataSize);
    src += metaDataSize;

    auto result = ParseMetaData(stringifiedMetaData);
    if (!result) {
        return result;
    }
    const auto &response = result.Value();

    if (extensionSize > 0) {
        response->extra = std::vector(src, src + extensionSize);
        src += extensionSize;
    }

    if (bodySize > 0) {
        response->body = std::vector(src, src + bodySize);
    }

    return result;
}

} // namespace OHOS::NetStackExt::Rcp::Cache::RSerialization