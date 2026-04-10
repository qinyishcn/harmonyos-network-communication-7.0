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

#include <cstring>

#include "curl/curl.h"
#include "rcp_native_common_utils.h"
#include "securec.h"

#include "rcp/request_content.h"
#include "rcp/curl/curl_request_content.h"

namespace OHOS::NetStackExt::Rcp {
void ContentOrPathOrGetDataCallback::SetPath(const Path &path)
{
    emplace<Path>(path);
}

void ContentOrPathOrGetDataCallback::SetFileContent(const std::shared_ptr<std::string> &data)
{
    emplace<std::shared_ptr<std::string>>(data);
}

Path ContentOrPathOrGetDataCallback::ToPath() const
{
    return std::any_cast<Path>(*this);
}

std::shared_ptr<std::string> ContentOrPathOrGetDataCallback::ToFileContent() const
{
    return std::any_cast<std::shared_ptr<std::string>>(*this);
}

bool ContentOrPathOrGetDataCallback::IsTypeValid() const
{
    return has_value() && (type() == typeid(Path) || type() == typeid(FileContent) ||
                           type() == typeid(GetDataCallback) || type() == typeid(GetDataExtCallback));
}

void ContentOrPathOrGetDataCallback::SetGetDataCallback(const GetDataCallback &callback)
{
    emplace<GetDataCallback>(callback);
}

void ContentOrPathOrGetDataCallback::SetGetDataExtCallback(const GetDataExtCallback &callback)
{
    emplace<GetDataExtCallback>(callback);
}

GetDataExtCallback ContentOrPathOrGetDataCallback::ToGetDataExtCallback() const
{
    return std::any_cast<GetDataExtCallback>(*this);
}

GetDataCallback ContentOrPathOrGetDataCallback::ToGetDataCallback() const
{
    return std::any_cast<GetDataCallback>(*this);
}

void FormFieldValue::SetBool(bool b)
{
    emplace<bool>(b);
}

void FormFieldValue::SetDouble(double number)
{
    emplace<double>(number);
}

void FormFieldValue::SetString(const std::string &string)
{
    emplace<std::string>(string);
}

void FormFieldValue::SetInt32(int32_t number)
{
    emplace<int32_t>(number);
}

void FormFieldValue::SetInt64(int64_t number)
{
    emplace<int64_t>(number);
}

bool FormFieldValue::ToBool() const
{
    return std::any_cast<bool>(*this);
}

double FormFieldValue::ToDouble() const
{
    return std::any_cast<double>(*this);
}

std::string FormFieldValue::ToString() const
{
    return std::any_cast<std::string>(*this);
}

std::string FormFieldValue::ToFinalString() const
{
    if (GetType() == typeid(std::string)) {
        return ToString();
    }
    if (GetType() == typeid(int32_t)) {
        return std::to_string(ToInt32());
    }
    if (GetType() == typeid(double)) {
        return std::to_string(ToDouble());
    }
    if (GetType() == typeid(bool)) {
        return ToBool() ? "true" : "false";
    }
    if (GetType() == typeid(int64_t)) {
        return std::to_string(ToInt64());
    }
    return {};
}

int32_t FormFieldValue::ToInt32() const
{
    return std::any_cast<int32_t>(*this);
}

int64_t FormFieldValue::ToInt64() const
{
    return std::any_cast<int64_t>(*this);
}

bool MultipartFormFieldValue::IsTypeValid() const
{
    return has_value() && (type() == typeid(FormFieldValue) || type() == typeid(FormFieldFileValue) ||
                           type() == typeid(MultipartForm));
}

void MultipartFormFieldValue::SetFormFieldSimpleValue(const FormFieldValue &val)
{
    emplace<FormFieldValue>(val);
}

void MultipartFormFieldValue::SetFormFieldFileValue(const FormFieldFileValue &val)
{
    emplace<FormFieldFileValue>(val);
}

FormFieldValue MultipartFormFieldValue::ToFormFieldSimpleValue() const
{
    return std::any_cast<FormFieldValue>(*this);
}

FormFieldFileValue MultipartFormFieldValue::ToFormFieldFileValue() const
{
    return std::any_cast<FormFieldFileValue>(*this);
}

void RequestContent::SetString(const std::shared_ptr<std::string> &data)
{
    emplace<std::shared_ptr<std::string>>(data);
}

void RequestContent::SetForm(const std::shared_ptr<Form> &form)
{
    emplace<std::shared_ptr<Form>>(form);
}

void RequestContent::SetMultipartForm(const std::shared_ptr<MultipartForm> &form)
{
    emplace<std::shared_ptr<MultipartForm>>(form);
}

void RequestContent::SetGetDataCallback(const GetDataCallback &callback)
{
    emplace<GetDataCallback>(callback);
}

void RequestContent::SetGetDataExtCallback(const GetDataExtCallback &callback)
{
    emplace<GetDataExtCallback>(callback);
}

GetDataExtCallback RequestContent::ToGetDataExtCallback() const
{
    return std::any_cast<GetDataExtCallback>(*this);
}

std::shared_ptr<std::string> RequestContent::ToString() const
{
    return std::any_cast<std::shared_ptr<std::string>>(*this);
}

std::shared_ptr<Form> RequestContent::ToForm() const
{
    return std::any_cast<std::shared_ptr<Form>>(*this);
}

std::shared_ptr<MultipartForm> RequestContent::ToMultipartForm() const
{
    return std::any_cast<std::shared_ptr<MultipartForm>>(*this);
}

GetDataCallback RequestContent::ToGetDataCallback() const
{
    return std::any_cast<GetDataCallback>(*this);
}

const std::type_info &ContentOrPathOrGetDataCallback::GetType() const
{
    return type();
}

const std::type_info &RequestContent::GetType() const
{
    return type();
}

const std::type_info &FormFieldValue::GetType() const
{
    return type();
}

const std::type_info &MultipartFormFieldValue::GetType() const
{
    return type();
}

/*
 * // Import the querystring module
 * const querystring = require("querystring");
 * // Specify the URL object
 * // to be serialized
 * let urlObject = {
 *     user: "sam",
 *     access: true,
 *     role: ["admin", "editor", "manager"],
 * };
 * // Use the stringify() method on the object
 * let parsedQuery = querystring.stringify(urlObject);
 * console.log("Parsed Query:", parsedQuery);
 * // Output: Parsed Query: user=sam&access=true&role=admin&role=editor&role=manager
 * */
void DealFormKeysByOrder(const std::vector<std::string> &formKeys, const FormFields &fields,
    std::shared_ptr<std::string> &formDataString)
{
    std::set<std::string> alreadySend;
    for (const auto &key: formKeys) {
        if (!alreadySend.insert(key).second) {
            continue;
        }
        auto it = fields.find(key);
        if (it == fields.end()) {
            continue;
        }
        for (const auto &f : it->second) {
            auto name = CommonUtils::EncodeUrlParam(it->first);
            auto value = CommonUtils::EncodeUrlParam(f.ToFinalString());
            if (!name.empty()) {
                formDataString->operator+=(name.append("=").append(value).append("&"));
            }
        }
    }
    if (!formDataString->empty()) {
        formDataString->pop_back(); // pop_back last '&'
    }
}

void Form::ToFinalString()
{
    formDataString = std::make_shared<std::string>();
    if (keys.has_value()) {
        DealFormKeysByOrder(keys.value(), fields, formDataString);
        return;
    }

    for (const auto &p : fields) {
        for (const auto &f : p.second) {
            auto name = CommonUtils::EncodeUrlParam(p.first);
            auto value = CommonUtils::EncodeUrlParam(f.ToFinalString());
            if (!name.empty()) {
                formDataString->operator+=(name.append("=").append(value).append("&"));
            }
        }
    }
    if (!formDataString->empty()) {
        formDataString->pop_back(); // pop_back last '&'
    }
}

uint32_t MultipartForm::BoundaryMaxLength()
{
    return CurlMultipartFormContent::CurlBoundaryMaxLength();
}
} // namespace OHOS::NetStackExt::Rcp
