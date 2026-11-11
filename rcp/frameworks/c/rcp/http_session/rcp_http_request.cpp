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

#include "rcp_http_request.h"
#include "rcp/curl/curl_headers.h"
#include "rcp/curl/curl_request_content.h"
#include "rcp/request.h"
#include "rcp_hash_map.h"
#include "rcp_http_configuration.h"
#include "rcp_trace.h"

using namespace OHOS::NetStackExt::Rcp;

namespace OHOS::NetStackExt::RcpC {
static constexpr size_t MAX_GET_DATA_SIZE = 1024UL * 1024UL * 1024UL;
static const std::string RCP_STRING_CONTENT_TYPE = "content-type";
static const std::string RCP_STRING_CONTENT_TYPE_TEXT = "text/plain";
static const std::string RCP_STRING_CONTENT_TYPE_FORM = "application/x-www-form-urlencoded";
static const std::string RCP_STRING_CONTENT_TYPE_MULTIPARTFORM = "multipart/form-data";
static const std::string RCP_STRING_CONTENT_TYPE_OCTSTREAM = "application/octet-stream";

std::shared_ptr<Headers> RcpToCppHeaders(const Rcp_Headers *cHeaders)
{
    auto headers = std::make_shared<Headers>();

    if (cHeaders == nullptr || cHeaders->fields == nullptr) {
        return headers;
    }
    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(cHeaders->fields);
    if (ite == nullptr) {
        return headers;
    }

    while (ite->currentEntry != nullptr) {
        const char *key = ite->currentEntry->key;
        auto *valuePtr = static_cast<Rcp_HeaderValue *>(ite->currentEntry->value);
        std::vector<std::string> valueVec;
        while (valuePtr != nullptr && valuePtr->value != nullptr) {
            valueVec.emplace_back(valuePtr->value);
            valuePtr = valuePtr->next;
        }
        headers->emplace(key, valueVec);
        HMS_Rcp_MapIterateNext(ite);
    }
    HMS_Rcp_DestroyMapIterator(ite);
    return headers;
}

static int RcpToCppFormFieldValue(Rcp_FormFieldValue *valuePtr, FormFieldValue &value)
{
    std::string varStr;
    switch (valuePtr->type) {
        case RCP_FORM_VALUE_TYPE_INT32:
            value.SetInt32(valuePtr->data.varInt32);
            break;
        case RCP_FORM_VALUE_TYPE_INT64:
            value.SetInt64(valuePtr->data.varInt64);
            break;
        case RCP_FORM_VALUE_TYPE_BOOL:
            value.SetBool(valuePtr->data.varBool);
            break;
        case RCP_FORM_VALUE_TYPE_STRING:
            varStr = std::string(valuePtr->data.varStr.buffer, valuePtr->data.varStr.length);
            value.SetString(varStr);
            break;
        case RCP_FORM_VALUE_TYPE_DOUBLE:
            value.SetDouble(valuePtr->data.varDouble);
            break;
        default:
            return -1;
    }
    return 0;
}

static std::vector<FormFieldValue> RcpToCppFormFieldValueVec(Rcp_FormFieldValue *valuePtr)
{
    std::vector<FormFieldValue> valueVec;
    while (valuePtr != nullptr) {
        FormFieldValue value;
        if (RcpToCppFormFieldValue(valuePtr, value) < 0) {
            valuePtr = valuePtr->next;
            continue;
        }
        valueVec.emplace_back(value);
        valuePtr = valuePtr->next;
    }
    return valueVec;
}

static std::shared_ptr<Form> RcpToCppForm(Rcp_Form *cForm)
{
    if (cForm == nullptr || cForm->fields == nullptr) {
        return nullptr;
    }
    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(cForm->fields);
    if (ite == nullptr) {
        return nullptr;
    }
    std::shared_ptr<Form> form = std::make_shared<Form>();
    while (ite->currentEntry != nullptr) {
        const char *key = ite->currentEntry->key;
        auto valuePtr = static_cast<Rcp_FormFieldValue *>(ite->currentEntry->value);
        form->fields.emplace(key, RcpToCppFormFieldValueVec(valuePtr));
        HMS_Rcp_MapIterateNext(ite);
    }
    HMS_Rcp_DestroyMapIterator(ite);

    if (cForm->order.keys) {
        form->keys = std::vector<std::string>();
        for (size_t i = 0; i < cForm->order.size; i++) {
            if (cForm->order.keys[i]) {
                form->keys->emplace_back(cForm->order.keys[i]);
            }
        }
    }
    return form;
}

static GetDataCallback RcpMakeGetDataCallback(Rcp_GetDataCallback &getCallback)
{
    return [getCallback](size_t maxSize) -> std::shared_ptr<std::string> {
        if (maxSize == 0 || maxSize > MAX_GET_DATA_SIZE) {
            return nullptr;
        }
        char *out = static_cast<char *>(malloc(maxSize * sizeof(char)));
        if (out == nullptr) {
            return nullptr;
        }
        int size = getCallback(out, maxSize);
        if (size < 0) {
            free(out);
            return nullptr;
        }
        if (size == 0) {
            free(out);
            return std::make_shared<std::string>();
        }
        std::string str(out, size);
        free(out);
        return std::make_shared<std::string>(str);
    };
}

static GetDataCallback RcpMakeOnGetDataCallback(const Rcp_OnGetDataCallback &onGetDataCallback)
{
    return [callback = onGetDataCallback.callback,
            userObject = onGetDataCallback.userObject](size_t maxSize) -> std::shared_ptr<std::string> {
        if (callback == nullptr) {
            return nullptr;
        }

        if (maxSize == 0 || maxSize > MAX_GET_DATA_SIZE) {
            return nullptr;
        }
        char *out = static_cast<char *>(malloc(maxSize * sizeof(char)));
        if (out == nullptr) {
            return nullptr;
        }

        size_t size = callback(userObject, reinterpret_cast<uint8_t *>(out), maxSize);
        if (size == 0) {
            free(out);
            return std::make_shared<std::string>();
        }

        std::string str(out, size);
        free(out);
        return std::make_shared<std::string>(str);
    };
}

static int RcpToCppFormFieldFileValue(Rcp_FormFieldFileValue *valuePtr, FormFieldFileValue &value)
{
    value.contentType = valuePtr->contentType;
    value.remoteFileName = valuePtr->remoteFileName;

    value.contentOrPath = std::make_shared<ContentOrPathOrGetDataCallback>();
    switch (valuePtr->contentOrPathOrCb.type) {
        case RCP_FILE_VALUE_TYPE_CONTENT:
            value.contentOrPath->SetFileContent(std::make_shared<std::string>(std::string(
                valuePtr->contentOrPathOrCb.data.content.buffer, valuePtr->contentOrPathOrCb.data.content.length)));
            break;
        case RCP_FILE_VALUE_TYPE_PATH:
            value.contentOrPath->SetPath(valuePtr->contentOrPathOrCb.data.path);
            break;
        case RCP_FILE_VALUE_TYPE_CALLBACK:
            value.contentOrPath->SetGetDataCallback(RcpMakeGetDataCallback(valuePtr->contentOrPathOrCb.data.callback));
            break;
        default:
            return -1;
    }
    return 0;
}

static int RcpToCppMultipartFormFieldValue(Rcp_MultipartFormFieldValue *valuePtr, MultipartFormFieldValue &value)
{
    FormFieldValue value0;
    FormFieldFileValue value1;
    switch (valuePtr->type) {
        case RCP_TYPE_FORM_FIELD_VALUE:
            if (RcpToCppFormFieldValue(&valuePtr->data.formValue, value0) < 0) {
                return -1;
            }
            value.SetFormFieldSimpleValue(value0);
            break;
        case RCP_TYPE_FORM_FIELD_FILE_VALUE:
            if (RcpToCppFormFieldFileValue(&valuePtr->data.formFileValue, value1) < 0) {
                return -1;
            }
            value.SetFormFieldFileValue(value1);
            break;
        default:
            return -1;
    }
    return 0;
}

static std::shared_ptr<MultipartForm> RcpToCppMultipartForm(Rcp_MultipartForm *cMultipartForm)
{
    if (cMultipartForm == nullptr || cMultipartForm->fields == nullptr) {
        return nullptr;
    }
    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(cMultipartForm->fields);
    if (ite == nullptr) {
        return nullptr;
    }
    std::shared_ptr<MultipartForm> multipartForm = std::make_shared<MultipartForm>();
    while (ite->currentEntry != nullptr) {
        const char *key = ite->currentEntry->key;
        auto valuePtr = static_cast<Rcp_MultipartFormFieldValue *>(ite->currentEntry->value);
        std::vector<MultipartFormFieldValue> valueVec;
        while (valuePtr != nullptr) {
            MultipartFormFieldValue value;
            if (RcpToCppMultipartFormFieldValue(valuePtr, value) == 0) {
                valueVec.emplace_back(value);
            }
            valuePtr = valuePtr->next;
        }
        multipartForm->fields.emplace(key, valueVec);
        HMS_Rcp_MapIterateNext(ite);
    }
    HMS_Rcp_DestroyMapIterator(ite);

    if (cMultipartForm->order.keys) {
        multipartForm->keys = std::vector<std::string>();
        for (size_t i = 0; i < cMultipartForm->order.size; i++) {
            if (cMultipartForm->order.keys[i]) {
                multipartForm->keys->emplace_back(cMultipartForm->order.keys[i]);
            }
        }
    }
    return multipartForm;
}

static std::shared_ptr<RequestContent> RcpToCppRequestContent(const Rcp_Request *cRequest,
                                                              Rcp_RequestContent *cRequestContent)
{
    if (cRequestContent == nullptr) {
        return nullptr;
    }

    // Priority: Rcp_OnGetDataCallback > Rcp_GetDataCallback
    auto content = std::make_shared<RequestContent>();
    if (cRequest != nullptr && cRequest->requestPrivate != nullptr) {
        auto requestPrivate = static_cast<Rcp_RequestPrivate *>(cRequest->requestPrivate);
        if (requestPrivate->getDataCallback.callback != nullptr) {
            int64_t startTime = std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch())
                                    .count();
            RcpTraceApiEvent(RCP_API_RESULT_SUCCESS, RCP_CODE_SUCCESS, startTime, std::nullopt,
                             "HMS_Rcp_SetRequestGetDataCallback");
            content->SetGetDataCallback(RcpMakeOnGetDataCallback(requestPrivate->getDataCallback));
            return content;
        }
    }

    switch (cRequestContent->type) {
        case RCP_CONTENT_TYPE_STRING:
            content->SetString(std::make_shared<std::string>(
                std::string(cRequestContent->data.contentStr.buffer, cRequestContent->data.contentStr.length)));
            break;
        case RCP_CONTENT_TYPE_FORM:
            content->SetForm(RcpToCppForm(cRequestContent->data.form));
            break;
        case RCP_CONTENT_TYPE_MULTIPARTFORM:
            content->SetMultipartForm(RcpToCppMultipartForm(cRequestContent->data.multipartForm));
            break;
        case RCP_CONTENT_TYPE_GETCALLBACK:
            content->SetGetDataCallback(RcpMakeGetDataCallback(cRequestContent->data.getDataCallback));
            break;
        default:
            return nullptr;
    }
    return content;
}

void RcpToCppRequestCookies(Rcp_RequestCookies *cRequestCookies, RequestCookies &cookies)
{
    if (cRequestCookies == nullptr || cRequestCookies->fields == nullptr) {
        return;
    }
    auto ite = HMS_Rcp_CreateMapIterator(cRequestCookies->fields);
    if (ite == nullptr) {
        return;
    }

    while (ite->currentEntry != nullptr) {
        const char *key = ite->currentEntry->key;
        char *value = static_cast<char *>(ite->currentEntry->value);
        cookies.emplace(key, value);
        HMS_Rcp_MapIterateNext(ite);
    }
    HMS_Rcp_DestroyMapIterator(ite);
}

static void RcpToCppTransferRange(Rcp_TransferRange *cRange, TransferRange &range)
{
    while (cRange != nullptr) {
        TransferRangeItem item;
        if (cRange->from != 0 || cRange->hasZeroFrom) {
            item.from.emplace(cRange->from);
        }
        if (cRange->to != 0 || cRange->hasZeroTo) {
            item.to.emplace(cRange->to);
        }
        range.emplace_back(item);
        cRange = cRange->next;
    }
}

static void RcpMergeRequestCookiesFromSession(RequestCookies &cookies, const Rcp_SessionConfiguration *configuration)
{
    if (configuration == nullptr || configuration->cookies == nullptr) {
        return;
    }
    auto entries = HMS_Rcp_GetRequestCookieEntries(configuration->cookies);
    Rcp_RequestCookieEntry *delEntries = entries;
    while (entries != nullptr) {
        if (entries->key != nullptr && entries->value != nullptr &&
            cookies.find(std::string(entries->key)) == cookies.end()) {
            cookies[std::string(entries->key)] = std::string(entries->value);
        }
        entries = entries->next;
    }
    HMS_Rcp_DestroyRequestCookieEntries(delEntries);
}

static void RcpAddCppHeader(const std::shared_ptr<Headers> &headers, const std::string &key, const std::string &value)
{
    if (headers->find(key) != headers->end()) {
        std::vector<std::string> values = (*headers)[key];
        auto it = std::find(values.begin(), values.end(), value);
        if (it != values.end()) {
            return;
        }
    }
    (*headers)[key].push_back(value);
}

static void RcpMergeHeadersFromSession(const std::shared_ptr<Headers> &headers,
                                       const Rcp_SessionConfiguration *configuration)
{
    if (headers == nullptr || configuration == nullptr || configuration->headers == nullptr) {
        return;
    }
    Rcp_HeaderEntry *entries = HMS_Rcp_GetHeaderEntries(configuration->headers);
    Rcp_HeaderValue *headerValue;
    Rcp_HeaderEntry *delEntries = entries;
    while (entries != nullptr) {
        headerValue = entries->value;
        while (headerValue != nullptr && entries->key != nullptr) {
            RcpAddCppHeader(headers, std::string(entries->key), std::string(headerValue->value));
            headerValue = headerValue->next;
        }
        entries = entries->next;
    }
    HMS_Rcp_DestroyHeaderEntries(delEntries);
}

static void RcpSetContentType(const std::shared_ptr<Headers> &headers, const std::string &value)
{
    if (headers->find(RCP_STRING_CONTENT_TYPE) == headers->end()) {
        (*headers)[RCP_STRING_CONTENT_TYPE].push_back(value);
    }
}

static void RcpSetContentTypeForRequest(const Rcp_Request *cRequest, const std::shared_ptr<Headers> &headers,
                                        Rcp_RequestContent *cRequestContent)
{
    if (cRequestContent == nullptr || headers == nullptr) {
        return;
    }

    if (cRequest != nullptr && cRequest->requestPrivate != nullptr) {
        auto requestPrivate = static_cast<Rcp_RequestPrivate *>(cRequest->requestPrivate);
        if (requestPrivate->getDataCallback.callback != nullptr) {
            RcpSetContentType(headers, RCP_STRING_CONTENT_TYPE_OCTSTREAM);
            return;
        }
    }

    switch (cRequestContent->type) {
        case RCP_CONTENT_TYPE_STRING:
            RcpSetContentType(headers, RCP_STRING_CONTENT_TYPE_TEXT);
            break;
        case RCP_CONTENT_TYPE_FORM:
            RcpSetContentType(headers, RCP_STRING_CONTENT_TYPE_FORM);
            break;
        case RCP_CONTENT_TYPE_MULTIPARTFORM:
            RcpSetContentType(headers, RCP_STRING_CONTENT_TYPE_MULTIPARTFORM);
            break;
        case RCP_CONTENT_TYPE_GETCALLBACK:
            RcpSetContentType(headers, RCP_STRING_CONTENT_TYPE_OCTSTREAM);
            break;
        default:
            break;
    }
}

static void RcpAppendRequestUrl(std::string &baseUrl, const char *url)
{
    // Add a simple error tolerance mechanism for URL combination.
    if (!baseUrl.empty() && baseUrl.back() == '/' && url[0] == '/') {
        baseUrl.append(++url);
    } else if (!baseUrl.empty() && baseUrl.back() != '/' && url[0] != '/') {
        baseUrl.append("/");
        baseUrl.append(url);
    } else {
        baseUrl.append(url);
    }
}

static std::string RcpCombineRequestUrl(const Rcp_SessionConfiguration *sessionConfiguration,
                                        const Rcp_Request *request)
{
    if (sessionConfiguration == nullptr || sessionConfiguration->baseUrl == nullptr) {
        return request->url;
    }

    std::string requestUrl = std::string(sessionConfiguration->baseUrl);
    if (request->url != nullptr) {
        RcpAppendRequestUrl(requestUrl, request->url);
    }
    return requestUrl;
}

static OnDataReceiveCallback RcpMakeOnBinaryDataReceiveCallback(const Rcp_OnBinaryReceiveCallback &cOnDataReceive)
{
    return [callback = cOnDataReceive.callback,
            usrCtx = cOnDataReceive.usrObject](const std::shared_ptr<std::string> &data) -> size_t {
        if (data == nullptr || callback == nullptr) {
            return 0;
        }
        Rcp_Buffer buffer = {data->data(), static_cast<uint32_t>(data->size())};
        return callback(usrCtx, &buffer);
    };
}

static OnStatusCodeReceiveCallback RcpMakeOnStatusCodeReceiveCallback(
    const Rcp_OnStatusCodeReceiveCallback &cOnStatusCodeReceive)
{
    return [callback = cOnStatusCodeReceive.callback,
            usrCtx = cOnStatusCodeReceive.usrObject](const uint32_t statusCode) -> void {
        if (callback == nullptr) {
            return;
        }
        return callback(usrCtx, statusCode);
    };
}

static void RcpUpdateDataRecvCallback(Configuration &configuration, const Rcp_Request *cRequest)
{
    // binary data callback function
    if (cRequest->requestPrivate == nullptr) {
        return;
    }
    auto requestPrivate = static_cast<Rcp_RequestPrivate *>(cRequest->requestPrivate);
    if (requestPrivate->onBinaryReceiveCallback.callback == nullptr) {
        return;
    }
    configuration.tracingConfiguration.httpEventsHandler.onDataReceive =
        RcpMakeOnBinaryDataReceiveCallback(requestPrivate->onBinaryReceiveCallback);
}

static void RcpUpdateStatusCodeRecvCallback(Configuration &configuration, const Rcp_Request *cRequest)
{
    // status code callback function
    if (cRequest->requestPrivate == nullptr) {
        return;
    }
    auto requestPrivate = static_cast<Rcp_RequestPrivate *>(cRequest->requestPrivate);
    if (requestPrivate->onStatusCodeReceiveCallback.callback == nullptr) {
        return;
    }
    configuration.tracingConfiguration.httpEventsHandler.onStatusCodeReceive =
        RcpMakeOnStatusCodeReceiveCallback(requestPrivate->onStatusCodeReceiveCallback);
}

std::shared_ptr<Request> RcpToCppRequest(const Rcp_SessionConfiguration *cSessionConfiguration,
                                         const Rcp_Request *cRequest)
{
    if (cRequest == nullptr) {
        return nullptr;
    }
    std::shared_ptr<Request> request =
        std::make_shared<Request>(cRequest->id, RcpCombineRequestUrl(cSessionConfiguration, cRequest));
    request->SetMethod(cRequest->method);

    // construct headers
    std::shared_ptr<Headers> headers = RcpToCppHeaders(cRequest->headers);
    RcpMergeHeadersFromSession(headers, cSessionConfiguration);
    RcpSetContentTypeForRequest(cRequest, headers, cRequest->content);
    request->SetHeaders(headers);

    RequestCookies cookies;
    RcpToCppRequestCookies(cRequest->cookies, cookies);
    RcpMergeRequestCookiesFromSession(cookies, cSessionConfiguration);
    request->SetRequestCookies(cookies);

    // construct content
    if (strcmp(cRequest->method, RCP_METHOD_GET) != 0 && strcmp(cRequest->method, RCP_METHOD_HEAD) != 0) {
        request->SetContent(RcpToCppRequestContent(cRequest, cRequest->content));
    }

    TransferRange range;
    RcpToCppTransferRange(cRequest->transferRange, range);
    request->SetTransferRange(range);

    Configuration configuration;
    if (cRequest->configuration == nullptr && cSessionConfiguration != nullptr) {
        RcpToCppConfiguration(configuration, cSessionConfiguration->requestConfiguration);
    } else {
        RcpToCppConfiguration(configuration, cRequest->configuration);
    }
    RcpUpdateDataRecvCallback(configuration, cRequest);
    RcpUpdateStatusCodeRecvCallback(configuration, cRequest);
    request->SetConfiguration(configuration);
    if (cRequest->requestPrivate != nullptr) {
        auto requestPrivate = static_cast<Rcp_RequestPrivate *>(cRequest->requestPrivate);
        request->SetConnectOnly(requestPrivate->connectOnly);
    }
    return request;
}
} // namespace OHOS::NetStackExt::RcpC