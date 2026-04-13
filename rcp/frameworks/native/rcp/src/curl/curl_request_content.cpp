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

#include "rcp_native_log.h"
#include "securec.h"

#include "rcp/response.h"
#include "rcp/request.h"
#include "rcp/curl/curl_request_content.h"
#include "rcp/curl/curl_easy_helper.h"
#include "rcp/curl/curl_error_convertor.h"

#include "rcp/curl/epoll_request_handler.h"
#include "rcp/curl/from_callback_request_body_provider.h"

namespace OHOS::NetStackExt::Rcp {
uint32_t CurlStringContent::SetForHandle(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (curl == nullptr) {
        return Error::NullPtr;
    }

    auto content = response->GetRequest()->GetContent();
    if (content->GetType() != typeid(std::shared_ptr<std::string>)) {
        return Error::InvalidContentType;
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POST, 1L);

    auto data = content->ToString();
    if (data == nullptr) {
        return static_cast<uint32_t>(CURLE_OK);
    }
    // https://curl.se/libcurl/c/CURLOPT_POSTFIELDS.html
    // The data pointed to is NOT copied by the library: as a consequence, it must be preserved by the calling
    // application until the associated transfer finishes.
    // data is a shared_ptr, it will be kept in request.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDS, data->c_str());
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDSIZE, data->size());
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlFormContent::SetForHandle(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (curl == nullptr) {
        return Error::NullPtr;
    }

    auto content = response->GetRequest()->GetContent();
    if (content->GetType() != typeid(std::shared_ptr<Form>)) {
        return Error::InvalidContentType;
    }

    auto form = content->ToForm();
    if (form == nullptr) {
        return Error::InvalidContentType;
    }

    form->ToFinalString();
    if (form->formDataString == nullptr || form->formDataString->empty()) {
        return Error::InvalidContentType;
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POST, 1L);
    // https://curl.se/libcurl/c/CURLOPT_POSTFIELDS.html
    // The data pointed to is NOT copied by the library: as a consequence, it must be preserved by the calling
    // application until the associated transfer finishes.
    // data is a shared_ptr, it will be kept in request.
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDS, form->formDataString->c_str());
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDSIZE, form->formDataString->size());
    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlGetDataCallbackContent::SetForHandle(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (curl == nullptr) {
        return Error::NullPtr;
    }

    auto content = response->GetRequest()->GetContent();
    if (content->GetType() != typeid(GetDataExtCallback)) {
        return Error::InvalidContentType;
    }

    auto callback = content->ToGetDataExtCallback();
    if (callback == nullptr) {
        return Error::InvalidContentType;
    }

    auto dataProvider = std::make_shared<FromCallbackRequestBodyProvider>(
        response, curl, callback, response->GetRequest()->GetConfiguration().transferConfiguration.pausePolicy.sending);
    response->requestBodyProviders_.push_back(dataProvider);

    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_READFUNCTION, FromCallbackRequestBodyProvider::OnReadData);
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_READDATA, dataProvider.get());
    // https://github.com/curl/curl/issues/10313
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDSIZE, -1L);
    if (response && response->request_->headers_) {
        auto it = response->request_->headers_->find("Content-Length");
        if (it == response->request_->headers_->end()) {
            it = response->request_->headers_->find("content-length");
        }
        if (it != response->request_->headers_->end() && !it->second.empty()) {
            constexpr int LONG_BASE = 10;
            char *end = nullptr;
            auto postSize = std::strtol((*it->second.begin()).c_str(), &end, LONG_BASE);
            if (end && *end == '\0') {
                CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDSIZE, postSize);
            }
        }
    }
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POSTFIELDS, nullptr);
    CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_POST, 1L);

    return static_cast<uint32_t>(CURLE_OK);
}

uint32_t CurlMultipartFormContent::SetForHandle(CURL *curl, const std::shared_ptr<Response> &response)
{
    if (curl == nullptr) {
        return Error::NullPtr;
    }

    auto content = response->GetRequest()->GetContent();
    if (content->GetType() != typeid(std::shared_ptr<MultipartForm>)) {
        return Error::InvalidContentType;
    }

    auto multipartForm = content->ToMultipartForm();
    if (multipartForm == nullptr) {
        return Error::InvalidContentType;
    }

    auto parsingResult = ParseMultipartFormInternal(curl, response, multipartForm);
    if (parsingResult && parsingResult.use_count() > 0) {
        // https://curl.se/libcurl/c/CURLOPT_MIMEPOST.html
        response->multipartData_ = parsingResult;
        response->requestBodyProviders_ = std::move(parsingResult->partsGetDataCallback);
        CURL_EASY_SET_OPTION_RET_ERROR_WITH_CLEAN(curl, CURLOPT_MIMEPOST, parsingResult->mime);
    }
    return static_cast<uint32_t>(CURLE_OK);
}

void CurlMultipartFormContent::Parser::AddPathPart(const std::string &name, const FormFieldFileValue &field)
{
    if (!field.contentOrPath) {
        return;
    }
    auto path = field.contentOrPath->ToPath();
    if (path.empty()) {
        return;
    }
    ++partNum_;
    auto part = curl_mime_addpart(mime_);
    // https://curl.se/libcurl/c/curl_mime_name.html
    // The name string is copied into the part, thus the associated storage may safely be released or
    // reused after call. Setting a part's name multiple times is valid: only the value set by the last
    // call is retained. It is possible to reset the name of a part by setting name to NULL.
    (void)curl_mime_name(part, name.c_str());

    // https://curl.se/libcurl/c/curl_mime_filedata.html
    // filename points to the null-terminated file's path name. The pointer can be NULL to detach the previous part
    // contents settings. Filename storage can be safely be reused after this call.
    (void)curl_mime_filedata(part, path.c_str());

    if (!field.contentType.empty()) {
        // https://curl.se/libcurl/c/curl_mime_type.html
        // The mime type string is copied into the part, thus the associated storage may safely be released or reused
        // after call. Setting a part's type multiple times is valid: only the value set by the last call is retained.
        (void)curl_mime_type(part, field.contentType.c_str());
    }
    if (!field.remoteFileName.empty()) {
        // https://curl.se/libcurl/c/curl_mime_filename.html
        // The remote file name string is copied into the part, thus the associated storage may safely be released or
        // reused after call. Setting a part's file name multiple times is valid: only the value set by the last call is
        // retained.
        (void)curl_mime_filename(part, field.remoteFileName.c_str());
    }
}

void CurlMultipartFormContent::Parser::AddDataPart(const std::string &name, const FormFieldFileValue &field)
{
    if (!field.contentOrPath) {
        return;
    }
    auto data = field.contentOrPath->ToFileContent();
    if (!data || data->empty()) {
        return;
    }
    ++partNum_;
    auto part = curl_mime_addpart(mime_);
    // https://curl.se/libcurl/c/curl_mime_name.html
    // The name string is copied into the part, thus the associated storage may safely be released or
    // reused after call. Setting a part's name multiple times is valid: only the value set by the last
    // call is retained. It is possible to reset the name of a part by setting name to NULL.
    (void)curl_mime_name(part, name.c_str());

    // https://curl.se/libcurl/c/curl_mime_data.html
    // data points to the data that gets copied by this function. The storage may safely be reused after the call.
    (void)curl_mime_data(part, data->c_str(), data->size());

    if (!field.contentType.empty()) {
        // https://curl.se/libcurl/c/curl_mime_type.html
        // The mime type string is copied into the part, thus the associated storage may safely be released or reused
        // after call. Setting a part's type multiple times is valid: only the value set by the last call is retained.
        (void)curl_mime_type(part, field.contentType.c_str());
    }
    if (!field.remoteFileName.empty()) {
        // https://curl.se/libcurl/c/curl_mime_filename.html
        // The remote file name string is copied into the part, thus the associated storage may safely be released or
        // reused after call. Setting a part's file name multiple times is valid: only the value set by the last call is
        // retained.
        (void)curl_mime_filename(part, field.remoteFileName.c_str());
    }
}

void CurlMultipartFormContent::Parser::AddCallbackPart(const std::string &name, const FormFieldFileValue &field)
{
    auto callback = field.contentOrPath->ToGetDataExtCallback();
    if (!callback) {
        return;
    }
    ++partNum_;
    auto part = curl_mime_addpart(mime_);
    // https://curl.se/libcurl/c/curl_mime_name.html
    // The name string is copied into the part, thus the associated storage may safely be released or
    // reused after call. Setting a part's name multiple times is valid: only the value set by the last
    // call is retained. It is possible to reset the name of a part by setting name to NULL.
    (void)curl_mime_name(part, name.c_str());

    // https://curl.se/libcurl/c/curl_mime_data_cb.html
    // set size to UINT64_MAX, let callback decide when to stop

    auto dataProvider = std::make_shared<FromCallbackRequestBodyProvider>(
        response_, curl_, callback, response_->request_->GetConfiguration().transferConfiguration.pausePolicy.sending);
    partsGetDataCallback_.push_back(dataProvider);
    (void)curl_mime_data_cb(part, UINT64_MAX, FromCallbackRequestBodyProvider::OnReadData, nullptr, nullptr,
                            dataProvider.get());

    if (!field.contentType.empty()) {
        // https://curl.se/libcurl/c/curl_mime_type.html
        // The mime type string is copied into the part, thus the associated storage may safely be released or reused
        // after call. Setting a part's type multiple times is valid: only the value set by the last call is retained.
        (void)curl_mime_type(part, field.contentType.c_str());
    }
    if (!field.remoteFileName.empty()) {
        // https://curl.se/libcurl/c/curl_mime_filename.html
        // The remote file name string is copied into the part, thus the associated storage may safely be released or
        // reused after call. Setting a part's file name multiple times is valid: only the value set by the last call is
        // retained.
        (void)curl_mime_filename(part, field.remoteFileName.c_str());
    }
}

void CurlMultipartFormContent::Parser::AddFilePart(const std::string &name, const FormFieldFileValue &field)
{
    if (!field.contentOrPath || !field.contentOrPath->IsTypeValid()) {
        return;
    }
    if (field.contentOrPath->GetType() == typeid(Path)) {
        AddPathPart(name, field);
        return;
    }
    if (field.contentOrPath->GetType() == typeid(std::shared_ptr<std::string>)) {
        AddDataPart(name, field);
        return;
    }
    if (field.contentOrPath->GetType() == typeid(GetDataExtCallback)) {
        AddCallbackPart(name, field);
        return;
    }

    RCP_LOGE("AddFilePart failed, type error");
}

void CurlMultipartFormContent::Parser::AddSimplePart(const std::string &name, const FormFieldValue &filed)
{
    auto data = filed.ToFinalString();
    if (data.empty()) {
        return;
    }
    ++partNum_;
    auto part = curl_mime_addpart(mime_);
    // https://curl.se/libcurl/c/curl_mime_name.html
    // The name string is copied into the part, thus the associated storage may safely be released or
    // reused after call. Setting a part's name multiple times is valid: only the value set by the last
    // call is retained. It is possible to reset the name of a part by setting name to NULL.
    (void)curl_mime_name(part, name.c_str());

    // https://curl.se/libcurl/c/curl_mime_data.html
    // data points to the data that gets copied by this function. The storage may safely be reused after the call.
    (void)curl_mime_data(part, data.c_str(), data.size());
}

void CurlMultipartFormContent::Parser::AddFormFieldItemNormalPart(const std::string &name,
                                                                  const MultipartFormFieldsItem &fieldItem)
{
    for (const auto &field : fieldItem) {
        if (field.GetType() == typeid(FormFieldValue)) {
            auto simpleForm = field.ToFormFieldSimpleValue();
            AddSimplePart(name, simpleForm);
        } else if (field.GetType() == typeid(FormFieldFileValue)) {
            auto fileForm = field.ToFormFieldFileValue();
            AddFilePart(name, fileForm);
        }
    }
}

uint32_t CurlMultipartFormContent::CurlBoundaryMaxLength()
{
    return static_cast<uint32_t>(curl_boundary_max_length());
}

std::shared_ptr<CurlMultipartFormContent::InternalParsingResult> CurlMultipartFormContent::ParseMultipartFormInternal(
    CURL *curl, const std::shared_ptr<Response> &response, const std::shared_ptr<MultipartForm> &sourceForm)
{
    if (sourceForm == nullptr) {
        RCP_LOGE("sourceForm is nullptr");
        return nullptr;
    }
    if (sourceForm->fields.empty()) {
        return nullptr;
    }

    curl_mime *mime = nullptr;
    if (!sourceForm->boundary.empty()) {
        mime = curl_mime_init_with_boundary(curl, sourceForm->boundary.data(), sourceForm->boundary.length());
    } else {
        mime = curl_mime_init(curl);
    }

    if (!mime) {
        return nullptr;
    }

    Parser parser(curl, response, mime);
    if (sourceForm->keys.has_value()) {
        std::set<std::string> alreadSend;
        const auto &formKeys = sourceForm->keys.value();
        for (const auto &name: formKeys) {
            if (!alreadSend.insert(name).second) {
                continue;
            }
            auto it = sourceForm->fields.find(name);
            if (it == sourceForm->fields.end()) {
                continue;
            }
            const auto &fieldItem = it->second;
            if (fieldItem.empty()) {
                continue;
            }
            parser.AddFormFieldItemNormalPart(name, fieldItem);
        }
    } else {
        for (const auto &[name, fieldItem] : sourceForm->fields) {
            if (fieldItem.empty()) {
                continue;
            }
            parser.AddFormFieldItemNormalPart(name, fieldItem);
        }
    }
    if (parser.GetNonEmptyPartsNum() == 0) {
        curl_mime_free(mime);
        return nullptr;
    }
    return std::make_shared<CurlMultipartFormContent::InternalParsingResult>(mime,
                                                                             parser.GetContentToKeepDuringTransfer());
}
} // namespace OHOS::NetStackExt::Rcp