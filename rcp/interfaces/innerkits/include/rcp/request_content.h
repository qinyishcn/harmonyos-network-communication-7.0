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

#ifndef REMOTE_COMMUNICATION_REQUEST_CONTENT_H
#define REMOTE_COMMUNICATION_REQUEST_CONTENT_H

#include <any>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

namespace OHOS::NetStackExt::Rcp {
/*
 * export type GetDataCallback = (offset: number, size: number) => ArrayBuffer;
 * export type RequestContent = string | ArrayBuffer | object | SimpleForm | MultipartForm | GetDataCallback;
 * export class SimpleForm {
 *   constructor(fields: SimpleFormFields) {
 *     this.fields = fields;
 *   }
 *   fields: SimpleFormFields;
 * }
 * export class MultipartForm {
 *   constructor(fields: FormFields) {
 *     this.fields = fields;
 *   }
 *   fields: FormFields;
 * }
 * export type SimpleFormFields = { [k: string]: FormFieldSimpleValue | FormFieldSimpleValue[] };
 * export type FormFields = { [k: string]: MultipartFormFieldValue | MultipartFormFieldValue[] };
 * export type MultipartFormFieldValue = FormFieldSimpleValue | FormFieldFileValue;
 * export type FormFieldSimpleValue = string | number | boolean | bigint;
 * export type Path = string;
 * export type FormFieldFileValue = {
 *   contentType?: ContentType;
 *   remoteFileName?: string;
 *   contentOrPath: Path | FileContent | GetDataCallback;
 * };
 * export type FileContent = {
 *   content: string | ArrayBuffer;
 * };
 * */

struct DataRequestResult {
    std::shared_ptr<std::string> data;
    bool abort;
    bool pause;

    DataRequestResult() : data(nullptr), abort(false), pause(false) {}

    static DataRequestResult CreateEmptyPositive()
    {
        return {std::make_shared<std::string>(), false, false};
    }

    static DataRequestResult CreatePositive(const std::shared_ptr<std::string> &data)
    {
        return {data, false, false};
    }

    static DataRequestResult CreateNegative(const std::string &error)
    {
        return {std::make_shared<std::string>(error), true, false};
    }

    static DataRequestResult CreatePaused()
    {
        return {{}, false, true};
    }

private:
    DataRequestResult(std::shared_ptr<std::string> data, bool abort, bool pause)
        : data(std::move(data)), abort(abort), pause(pause)
    {
    }
};

using DeferredDataRequestResultCallback = std::function<void(DataRequestResult)>;
using GetDataExtCallback = std::function<DataRequestResult(
    size_t maxSize, long timeoutMs, const DeferredDataRequestResultCallback &deferredResultCallback)>;
using GetDataCallback = std::function<std::shared_ptr<std::string>(size_t maxSize)>;
using FileContent = std::shared_ptr<std::string>;
using Path = std::string;
using ContentType = std::string;

struct ContentOrPathOrGetDataCallback : public std::any {
    /*
     * Typescript: Path | FileContent | GetDataCallback;
     * Cpp: Path | std::shared_ptr<std::string> | GetDataCallback;
     * */
    friend struct CurlMultipartFormContent;
    friend struct FormFieldFileValueNapiParser;
    friend class HttpSession;
    [[nodiscard]] bool IsTypeValid() const;
    void SetPath(const Path &path);
    void SetFileContent(const FileContent &data); // This is the real data, so use ptr
    void SetGetDataCallback(const GetDataCallback &callback);
    [[nodiscard]] Path ToPath() const;
    [[nodiscard]] FileContent ToFileContent() const;
    [[nodiscard]] GetDataCallback ToGetDataCallback() const;
    [[nodiscard]] const std::type_info &GetType() const;

private:
    void SetGetDataExtCallback(const GetDataExtCallback &callback);
    [[nodiscard]] GetDataExtCallback ToGetDataExtCallback() const;
};

struct FormFieldValue : public std::any {
    /*
     * Typescript: string | number | boolean | bigint;
     * Cpp: std::shared_ptr<std::string> | uint32_t | double | bool | uint64_t;
     * */
    void SetString(const std::string &string);
    void SetInt32(int32_t number);
    void SetDouble(double number);
    void SetBool(bool b);
    void SetInt64(int64_t number);
    [[nodiscard]] std::string ToFinalString() const;

private:
    [[nodiscard]] std::string ToString() const;
    [[nodiscard]] int32_t ToInt32() const;
    [[nodiscard]] double ToDouble() const;
    [[nodiscard]] bool ToBool() const;
    [[nodiscard]] int64_t ToInt64() const;
    [[nodiscard]] const std::type_info &GetType() const;
};

struct FormFieldFileValue {
    ContentType contentType;                                       // curl_mime_type
    std::string remoteFileName;                                    // curl_mime_filename
    std::shared_ptr<ContentOrPathOrGetDataCallback> contentOrPath; // curl_mime_data or curl_mime_filedata
};

struct MultipartFormFieldValue : private std::any {
    /*
     * Typescript: FormFieldSimpleValue | FormFieldFileValue | MultipartForm;
     * Cpp: FormFieldSimpleValue | FormFieldFileValue | MultipartForm;
     * */
    [[nodiscard]] bool IsTypeValid() const;
    void SetFormFieldSimpleValue(const FormFieldValue &val);
    void SetFormFieldFileValue(const FormFieldFileValue &val);
    [[nodiscard]] FormFieldValue ToFormFieldSimpleValue() const;
    [[nodiscard]] FormFieldFileValue ToFormFieldFileValue() const;
    [[nodiscard]] const std::type_info &GetType() const;
};

struct MultipartForm;
using MultipartFormFieldsItem = std::vector<MultipartFormFieldValue>;

using FormFields = std::unordered_map<std::string, std::vector<FormFieldValue>>;
using MultipartFormFields = std::unordered_map<std::string, MultipartFormFieldsItem>;

struct Form {
    FormFields fields;
    void ToFinalString();
    std::optional<std::vector<std::string>> keys;
    std::shared_ptr<std::string> formDataString;
};

struct MultipartForm {
    MultipartFormFields fields;
    std::string boundary;
    std::optional<std::vector<std::string>> keys;
    static uint32_t BoundaryMaxLength();
    virtual ~MultipartForm() = default;
};

struct RequestContent : private std::any {
    /*
     * Typescript: string | ArrayBuffer | object | SimpleForm | MultipartForm | GetDataCallback;
     * Cpp: std::shared_ptr<std::string> | std::shared_ptr<SimpleForm>
     * | std::shared_ptr<MultipartForm> | GetDataCallback
     * Use std::shared_ptr because that we want need to keep the reference
     * */
    friend struct CurlGetDataCallbackContent;
    friend struct RequestContentNapiParser;
    friend class HttpSession;
    void SetString(const std::shared_ptr<std::string> &data);
    void SetForm(const std::shared_ptr<Form> &form);
    void SetMultipartForm(const std::shared_ptr<MultipartForm> &form);
    void SetGetDataCallback(const GetDataCallback &callback);
    [[nodiscard]] std::shared_ptr<std::string> ToString() const;
    [[nodiscard]] std::shared_ptr<Form> ToForm() const;
    [[nodiscard]] std::shared_ptr<MultipartForm> ToMultipartForm() const;
    [[nodiscard]] GetDataCallback ToGetDataCallback() const;
    [[nodiscard]] const std::type_info &GetType() const;

private:
    void SetGetDataExtCallback(const GetDataExtCallback &callback);
    [[nodiscard]] GetDataExtCallback ToGetDataExtCallback() const;
};

} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_REQUEST_CONTENT_H