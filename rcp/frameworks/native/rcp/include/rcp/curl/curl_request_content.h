/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_REQUEST_CONTENT_H
#define REMOTE_COMMUNICATION_CURL_REQUEST_CONTENT_H

#include <utility>

#include "rcp/request_content.h"
#include "curl/curl.h"

namespace OHOS::NetStackExt::Rcp {
class Response;
class FromCallbackRequestBodyProvider;

struct CurlStringContent {
    static uint32_t SetForHandle(CURL *curl, const std::shared_ptr<Response> &response);
};

struct CurlGetDataCallbackContent {
    static uint32_t SetForHandle(CURL *curl, const std::shared_ptr<Response> &response);
};

struct CurlFormContent {
    static uint32_t SetForHandle(CURL *curl, const std::shared_ptr<Response> &response);
};

struct CurlMultipartFormContent {
    static uint32_t SetForHandle(CURL *curl, const std::shared_ptr<Response> &response);
    static uint32_t CurlBoundaryMaxLength();

private:
    class Parser {
    public:
        explicit Parser(CURL *curl, std::shared_ptr<Response> response, curl_mime *mime)
            : curl_(curl), response_(std::move(response)), mime_(mime)
        {
        }

        void AddFormFieldItemNormalPart(const std::string &name, const MultipartFormFieldsItem &fieldItem);

        [[nodiscard]] uint32_t GetNonEmptyPartsNum() const
        {
            return partNum_;
        }

        [[nodiscard]] std::vector<std::shared_ptr<FromCallbackRequestBodyProvider>> GetContentToKeepDuringTransfer()
            const
        {
            return partsGetDataCallback_;
        }

    private:
        CURL *curl_;
        std::shared_ptr<Response> response_;
        curl_mime *mime_;
        uint32_t partNum_ = 0;
        std::vector<std::shared_ptr<FromCallbackRequestBodyProvider>> partsGetDataCallback_;

        void AddSimplePart(const std::string &name, const FormFieldValue &filed);
        void AddFilePart(const std::string &name, const FormFieldFileValue &filed);
        void AddPathPart(const std::string &name, const FormFieldFileValue &filed);
        void AddDataPart(const std::string &name, const FormFieldFileValue &filed);
        void AddCallbackPart(const std::string &name, const FormFieldFileValue &filed);
    };

    struct InternalParsingResult {
        curl_mime *mime = nullptr;
        std::vector<std::shared_ptr<FromCallbackRequestBodyProvider>> partsGetDataCallback;

        InternalParsingResult(curl_mime *mime,
                              std::vector<std::shared_ptr<FromCallbackRequestBodyProvider>> partsGetDataCallback)
            : mime(mime), partsGetDataCallback(std::move(partsGetDataCallback))
        {
        }
        ~InternalParsingResult()
        {
            if (mime) {
                curl_mime_free(mime);
            }
        }
    };
    static std::shared_ptr<InternalParsingResult> ParseMultipartFormInternal(
        CURL *curl, const std::shared_ptr<Response> &response, const std::shared_ptr<MultipartForm> &sourceForm);
};
} // namespace OHOS::NetStackExt::Rcp
#endif /* REMOTE_COMMUNICATION_CURL_REQUEST_CONTENT_H */
