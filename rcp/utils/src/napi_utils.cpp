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

#include <cassert>

#include "napi_utils.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <new>
#include <vector>

#include "napi/native_common.h"
#include "node_api.h"
#include "securec.h"
#include "rcp_native_log.h"

namespace OHOS::NetStackExt::NapiUtils {
class NapiScope {
public:
    explicit NapiScope(napi_env env) : env_(env)
    {
        scope_ = OpenScope(env_);
    }
    ~NapiScope()
    {
        CloseScope(env_, scope_);
    }

private:
    napi_env env_ = nullptr;
    napi_handle_scope scope_ = nullptr;
};

static constexpr const char *GLOBAL_JSON = "JSON";
static constexpr const char *GLOBAL_JSON_STRINGIFY = "stringify";

napi_valuetype GetValueType(napi_env env, napi_value value)
{
    if (value == nullptr) {
        return napi_undefined;
    }

    napi_valuetype valueType = napi_undefined;
    RCP_NAPI_CALL_BASE(env, napi_typeof(env, value, &valueType), napi_undefined);
    return valueType;
}

/* named property */
bool HasNamedProperty(napi_env env, napi_value object, const std::string &propertyName)
{
    if (GetValueType(env, object) != napi_object) {
        return false;
    }

    bool hasProperty = false;
    RCP_NAPI_CALL_BASE(env, napi_has_named_property(env, object, propertyName.c_str(), &hasProperty), false);
    return hasProperty;
}

napi_value GetNamedProperty(napi_env env, napi_value object, const std::string &propertyName)
{
    if (GetValueType(env, object) != napi_object) {
        return GetUndefined(env);
    }

    napi_value value = nullptr;
    RCP_NAPI_CALL(env, napi_get_named_property(env, object, propertyName.c_str(), &value));
    return value;
}

void SetNamedProperty(napi_env env, napi_value object, const std::string &name, napi_value value)
{
    if (GetValueType(env, object) != napi_object) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), value);
}

std::vector<std::string> GetPropertyNames(napi_env env, napi_value object)
{
    if (GetValueType(env, object) != napi_object) {
        return {};
    }

    std::vector<std::string> ret;
    napi_value names = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_property_names(env, object, &names), ret);
    uint32_t length = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_array_length(env, names, &length), ret);
    for (uint32_t index = 0; index < length; ++index) {
        napi_value name = nullptr;
        if (napi_get_element(env, names, index, &name) != napi_ok) {
            continue;
        }
        if (GetValueType(env, name) != napi_string) {
            continue;
        }
        ret.emplace_back(GetStringFromValueUtf8(env, name));
    }
    return ret;
}

/* UINT32 */
napi_value CreateUint32(napi_env env, uint32_t code)
{
    napi_value value = nullptr;
    if (napi_create_uint32(env, code, &value) != napi_ok) {
        return nullptr;
    }
    return value;
}

/* UINT64 */
napi_value CreateInt64(napi_env env, int64_t code)
{
    napi_value value = nullptr;
    if (napi_create_int64(env, code, &value) != napi_ok) {
        return nullptr;
    }
    return value;
}

uint32_t GetUint32FromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_number) {
        return 0;
    }

    uint32_t ret = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_value_uint32(env, value, &ret), 0);
    return ret;
}

int64_t GetInt64FromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_bigint) {
        return 0;
    }

    int64_t ret = 0;
    bool loss = false;
    RCP_NAPI_CALL_BASE(env, napi_get_value_bigint_int64(env, value, &ret, &loss), 0);
    return ret;
}

int64_t GetInt64FromNumberValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_number) {
        return 0;
    }

    int64_t ret = 0;
    if ((napi_get_value_int64(env, value, &ret)) != napi_ok) {
        RCP_LOGE("napi get int64 value from number fail");
        return 0;
    }
    return ret;
}

uint64_t GetUint64FromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_bigint) {
        return 0;
    }

    uint64_t ret = 0;
    bool loss = false;
    RCP_NAPI_CALL_BASE(env, napi_get_value_bigint_uint64(env, value, &ret, &loss), 0);
    return ret;
}

uint32_t GetUint32Property(napi_env env, napi_value object, const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return 0;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    return GetUint32FromValue(env, value);
}

void SetUint32Property(napi_env env, napi_value object, const std::string &name, uint32_t value)
{
    napi_value jsValue = CreateUint32(env, value);
    if (GetValueType(env, jsValue) != napi_number) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), jsValue);
}

void SetInt64Property(napi_env env, napi_value object, const std::string &name, int64_t value)
{
    napi_value jsValue = CreateInt64(env, value);
    if (GetValueType(env, jsValue) != napi_number) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), jsValue);
}

/* INT32 */
napi_value CreateInt32(napi_env env, int32_t code)
{
    napi_value value = nullptr;
    if (napi_create_int32(env, code, &value) != napi_ok) {
        return nullptr;
    }
    return value;
}

int32_t GetInt32FromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_number) {
        return 0;
    }

    int32_t ret = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_value_int32(env, value, &ret), 0);
    return ret;
}

int32_t GetInt32Property(napi_env env, napi_value object, const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return 0;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    return GetInt32FromValue(env, value);
}

void SetInt32Property(napi_env env, napi_value object, const std::string &name, int32_t value)
{
    napi_value jsValue = CreateInt32(env, value);
    if (GetValueType(env, jsValue) != napi_number) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), jsValue);
}

/* DOUBLE */
napi_value CreateDouble(napi_env env, double code)
{
    napi_value value = nullptr;
    if (napi_create_double(env, code, &value) != napi_ok) {
        return nullptr;
    }
    return value;
}

double GetDoubleFromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_number) {
        return 0;
    }

    double ret = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_value_double(env, value, &ret), 0);
    return ret;
}

double GetDoubleProperty(napi_env env, napi_value object, const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return 0;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    return GetDoubleFromValue(env, value);
}

void SetDoubleProperty(napi_env env, napi_value object, const std::string &name, double value)
{
    napi_value jsValue = CreateDouble(env, value);
    if (GetValueType(env, jsValue) != napi_number) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), jsValue);
}

/* String UTF8 */
napi_value CreateStringUtf8(napi_env env, const std::string &str)
{
    napi_value value = nullptr;
    if (napi_create_string_utf8(env, str.c_str(), str.length(), &value) != napi_ok) {
        return nullptr;
    }
    return value;
}

std::shared_ptr<std::string> GetStringSharedPtrFromValueUtf8(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_string) {
        return {};
    }

    size_t stringLength = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, nullptr, 0, &stringLength),
                       std::make_shared<std::string>());
    if (stringLength == 0) {
        return std::make_shared<std::string>();
    }

    size_t length = 0;
    auto realResult = std::make_shared<std::string>(stringLength + 1, 0);
    RCP_NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, realResult->data(), stringLength + 1, &length),
                       std::make_shared<std::string>());
    if (length > 0) {
        realResult->resize(length);
        return realResult;
    }
    return std::make_shared<std::string>();
}

struct SecureDataWrapper {
    static void GetSecureDataFromValueUtf8(napi_env env, napi_value value, CommonUtils::SecureData &data);
};

void SecureDataWrapper::GetSecureDataFromValueUtf8(napi_env env, napi_value value, CommonUtils::SecureData &data)
{
    if (NapiUtils::GetValueType(env, value) != napi_string) {
        return;
    }

    size_t stringLength = 0;
    RCP_NAPI_CALL_RETURN_VOID(env, napi_get_value_string_utf8(env, value, nullptr, 0, &stringLength));
    if (stringLength == 0) {
        return;
    }

    size_t length = 0;
    CommonUtils::SecureData realResult(stringLength + 1, 0);
    RCP_NAPI_CALL_RETURN_VOID(
        env, napi_get_value_string_utf8(env, value, realResult.data.data(), stringLength + 1, &length));
    if (length > 0) {
        realResult.data.resize(length);
        data.Swap(realResult);
    }
}

void GetSecureDataFromValueUtf8(napi_env env, napi_value value, CommonUtils::SecureData &data)
{
    SecureDataWrapper::GetSecureDataFromValueUtf8(env, value, data);
}

std::string GetStringFromValueUtf8(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_string) {
        return {};
    }
    size_t stringLength = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, nullptr, 0, &stringLength), {});
    if (stringLength == 0) {
        return {};
    }

    size_t length = 0;
    std::string realResult(stringLength + 1, 0);
    RCP_NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, realResult.data(), stringLength + 1, &length), {});
    if (length > 0) {
        realResult.resize(length);
        return realResult;
    }
    return {};
}

void GetSecureDataPropertyUtf8(napi_env env, napi_value object, const std::string &propertyName,
                               CommonUtils::SecureData &data)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    GetSecureDataFromValueUtf8(env, value, data);
}

std::string GetStringPropertyUtf8(napi_env env, napi_value object, const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return "";
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    return GetStringFromValueUtf8(env, value);
}

std::shared_ptr<std::string> GetStringSharedPtrPropertyUtf8(napi_env env, napi_value object,
                                                            const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return nullptr;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    return GetStringSharedPtrFromValueUtf8(env, value);
}

void SetStringPropertyUtf8(napi_env env, napi_value object, const std::string &name, const std::string &value)
{
    napi_value jsValue = CreateStringUtf8(env, value);
    if (GetValueType(env, jsValue) != napi_string) {
        return;
    }
    napi_set_named_property(env, object, name.c_str(), jsValue);
}

/* array buffer */
bool ValueIsArrayBuffer(napi_env env, napi_value value)
{
    if (value == nullptr) {
        return false;
    }
    bool isArrayBuffer = false;
    RCP_NAPI_CALL_BASE(env, napi_is_arraybuffer(env, value, &isArrayBuffer), false);
    return isArrayBuffer;
}

void *GetInfoFromArrayBufferValue(napi_env env, napi_value value, size_t &length)
{
    if (value == nullptr) {
        length = 0;
        return nullptr;
    }
    void *data = nullptr;
    RCP_NAPI_CALL(env, napi_get_arraybuffer_info(env, value, &data, &length));
    return data;
}

napi_value CreateArrayBuffer(napi_env env, size_t length, void **data)
{
    if (length == 0) {
        return nullptr;
    }
    napi_value result = nullptr;
    RCP_NAPI_CALL(env, napi_create_arraybuffer(env, length, data, &result));
    return result;
}

napi_value CreateSendableArrayBuffer(napi_env env, napi_value dataNapi, size_t length)
{
    auto undefined = GetUndefined(env);
    if (length <= 0) {
        return undefined;
    }
    napi_value result = nullptr;
    void *native;
    RCP_NAPI_CALL_BASE(env, napi_create_sendable_arraybuffer(env, length, &native, &result), undefined);
    void *data = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_arraybuffer_info(env, dataNapi, &data, &length), undefined);
    errno_t ret = memcpy_s(native, length, data, length);
    if (ret != EOK) {
        return GetUndefined(env);
    }
    return result;
}

/* object */
napi_value CreateObject(napi_env env)
{
    napi_value object = nullptr;
    RCP_NAPI_CALL(env, napi_create_object(env, &object));
    return object;
}

napi_value CreateSendableObjectWithProperties(napi_env env, const std::vector<napi_property_descriptor> &desc)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t len = desc.size();
    if (len == 0) {
        return undefined;
    }

    napi_value result = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_create_sendable_object_with_properties(env, len,
        desc.data(), &result), NapiUtils::GetUndefined(env));
    return result;
}

/* undefined */
napi_value GetUndefined(napi_env env)
{
    napi_value undefined = nullptr;
    RCP_NAPI_CALL(env, napi_get_undefined(env, &undefined));
    return undefined;
}

/* function */
napi_value CallFunction(napi_env env, napi_value recv, napi_value func, size_t argc, const napi_value *argv)
{
    if (func == nullptr) {
        return nullptr;
    }
    napi_value res = nullptr;
    RCP_NAPI_CALL(env, napi_call_function(env, recv, func, argc, argv, &res));
    return res;
}

NapiCallResult CallFunctionExt(napi_env env, napi_value recv, napi_value func, size_t argc, const napi_value *argv)
{
    if (func == nullptr) {
        return NapiCallResult("no function");
    }

    napi_value result = nullptr;
    auto status = napi_call_function(env, recv, func, argc, argv, &result);
    if (status == napi_ok) {
        return NapiCallResult(result);
    }

    if (status == napi_pending_exception) {
        napi_value exception = nullptr;
        napi_get_and_clear_last_exception(env, &exception);
        if (exception) {
            auto errorInfo = GetErrorMessage(env, exception);
            return NapiCallResult(errorInfo);
        }
    }

    return NapiCallResult("unknown error");
}

napi_value CreateFunction(napi_env env, const std::string &name, napi_callback func, void *arg)
{
    napi_value res = nullptr;
    RCP_NAPI_CALL(env, napi_create_function(env, name.c_str(), strlen(name.c_str()), func, arg, &res));
    return res;
}

/* reference */
napi_ref CreateReference(napi_env env, napi_value callback)
{
    if (callback == nullptr) {
        return nullptr;
    }
    napi_ref callbackRef = nullptr;
    RCP_NAPI_CALL(env, napi_create_reference(env, callback, 1, &callbackRef));
    return callbackRef;
}

napi_value GetReference(napi_env env, napi_ref ref)
{
    if (ref == nullptr) {
        return nullptr;
    }
    napi_value value = nullptr;
    RCP_NAPI_CALL(env, napi_get_reference_value(env, ref, &value));
    return value;
}

/* boolean */
bool GetBooleanProperty(napi_env env, napi_value object, const std::string &propertyName)
{
    if (!HasNamedProperty(env, object, propertyName)) {
        return false;
    }
    napi_value value = GetNamedProperty(env, object, propertyName);
    bool ret = false;
    RCP_NAPI_CALL_BASE(env, napi_get_value_bool(env, value, &ret), false);
    return ret;
}

void SetBooleanProperty(napi_env env, napi_value object, const std::string &name, bool value)
{
    napi_value jsValue = nullptr;
    RCP_NAPI_CALL_RETURN_VOID(env, napi_get_boolean(env, value, &jsValue));
    if (GetValueType(env, jsValue) != napi_boolean) {
        return;
    }

    napi_set_named_property(env, object, name.c_str(), jsValue);
}

napi_value GetBoolean(napi_env env, bool value)
{
    napi_value jsValue = nullptr;
    RCP_NAPI_CALL(env, napi_get_boolean(env, value, &jsValue));
    return jsValue;
}

bool GetBooleanFromValue(napi_env env, napi_value value)
{
    if (GetValueType(env, value) != napi_boolean) {
        return false;
    }

    bool ret = false;
    RCP_NAPI_CALL_BASE(env, napi_get_value_bool(env, value, &ret), false);
    return ret;
}

/* define properties */
void DefineProperties(napi_env env, napi_value object,
                      const std::initializer_list<napi_property_descriptor> &properties)
{
    napi_property_descriptor descriptors[properties.size()];
    std::copy(properties.begin(), properties.end(), descriptors);

    (void)napi_define_properties(env, object, properties.size(), descriptors);
}

/* array */
napi_value CreateArray(napi_env env, size_t length)
{
    if (length == 0) {
        napi_value res = nullptr;
        RCP_NAPI_CALL(env, napi_create_array(env, &res));
        return res;
    }
    napi_value res = nullptr;
    RCP_NAPI_CALL(env, napi_create_array_with_length(env, length, &res));
    return res;
}

napi_value CreateSendableArrayWithLength(napi_env env, size_t length)
{
    auto undefined = GetUndefined(env);
    if (length <= 0) {
        return undefined;
    }
    napi_value result = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_create_sendable_array_with_length(env, length, &result), undefined);
    return result;
}

void SetArrayElement(napi_env env, napi_value array, uint32_t index, napi_value value)
{
    (void)napi_set_element(env, array, index, value);
}

bool IsArray(napi_env env, napi_value value)
{
    if (GetValueType(env, value) == napi_undefined) {
        return false;
    }
    bool result = false;
    RCP_NAPI_CALL_BASE(env, napi_is_array(env, value, &result), false);
    return result;
}

uint32_t GetArrayLength(napi_env env, napi_value arr)
{
    uint32_t arrayLength = 0;
    RCP_NAPI_CALL_BASE(env, napi_get_array_length(env, arr, &arrayLength), 0);
    return arrayLength;
}

napi_value GetArrayElement(napi_env env, napi_value arr, uint32_t index)
{
    napi_value elementValue = nullptr;
    RCP_NAPI_CALL(env, napi_get_element(env, arr, index, &elementValue));
    return elementValue;
}

/* JSON */
napi_value JsonStringify(napi_env env, napi_value object)
{
    napi_value undefined = GetUndefined(env);

    // any data can JsonStringify

    napi_value global = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_global(env, &global), undefined);
    napi_value json = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_named_property(env, global, GLOBAL_JSON, &json), undefined);
    napi_value stringify = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_named_property(env, json, GLOBAL_JSON_STRINGIFY, &stringify), undefined);
    if (GetValueType(env, stringify) != napi_function) {
        return undefined;
    }

    napi_value res = nullptr;
    napi_value argv[1] = {object};
    RCP_NAPI_CALL_BASE(env, napi_call_function(env, json, stringify, 1, argv, &res), undefined);
    return res;
}

std::shared_ptr<std::string> JsonStringifyToSharedPtrString(napi_env env, napi_value object)
{
    // any data can JsonStringify

    napi_value global = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_global(env, &global), nullptr);
    napi_value json = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_named_property(env, global, GLOBAL_JSON, &json), nullptr);
    napi_value stringify = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_named_property(env, json, GLOBAL_JSON_STRINGIFY, &stringify), nullptr);
    if (GetValueType(env, stringify) != napi_function) {
        return nullptr;
    }

    napi_value res = nullptr;
    napi_value argv[1] = {object};
    RCP_NAPI_CALL_BASE(env, napi_call_function(env, json, stringify, 1, argv, &res), nullptr);
    if (GetValueType(env, res) == napi_string) {
        return GetStringSharedPtrFromValueUtf8(env, res);
    }
    return nullptr;
}

napi_value GetGlobal(napi_env env)
{
    napi_value undefined = GetUndefined(env);
    napi_value global = nullptr;
    RCP_NAPI_CALL_BASE(env, napi_get_global(env, &global), undefined);
    return global;
}

/* scope */
napi_handle_scope OpenScope(napi_env env)
{
    napi_handle_scope scope = nullptr;
    RCP_NAPI_CALL(env, napi_open_handle_scope(env, &scope));
    return scope;
}

void CloseScope(napi_env env, napi_handle_scope scope)
{
    (void)napi_close_handle_scope(env, scope);
}

static constexpr const char *RCP_UV_SYNC_QUEUE_NAME = "RCP_UV_SYNC_QUEUE_NAME";

static std::map<uint64_t, std::shared_ptr<AsyncCallbackQueue>>& GetHandlerQueueMapInstance()
{
    static std::map<uint64_t, std::shared_ptr<AsyncCallbackQueue>> g_handlerQueueMap;
    return g_handlerQueueMap;
}

static std::mutex& GetMutexInstance()
{
    static std::mutex g_mutex;
    return g_mutex;
}

uint64_t CreateAsyncCallbackQueue(napi_env env)
{
    static std::atomic<uint64_t> id = 1; // start from 1
    uint64_t newId = id++;
    RCP_LOGD("CreateAsyncCallbackQueue newId = %{public}s, id = %{public}s", std::to_string(newId).c_str(),
             std::to_string(id).c_str());

    auto global = GetGlobal(env);
    auto queueWrapper = CreateObject(env);
    SetNamedProperty(env, global, RCP_UV_SYNC_QUEUE_NAME, queueWrapper);
    std::lock_guard lock(GetMutexInstance());
    GetHandlerQueueMapInstance().emplace(newId, std::make_shared<AsyncCallbackQueue>());
    napi_wrap(
        env, queueWrapper, reinterpret_cast<void *>(newId),
        [](napi_env env, void *data, void *) {
            auto id = reinterpret_cast<uint64_t>(data);
            std::lock_guard lock(GetMutexInstance());
            GetHandlerQueueMapInstance().erase(id);
        },
        nullptr, nullptr);
    return newId;
}

void ThreadSafeJsCallback(napi_env env, napi_value, void *, void *)
{
    NapiScope scope(env);
    (void)scope;
    auto queueWrapper = GetValueFromGlobal(env, RCP_UV_SYNC_QUEUE_NAME);
    if (!queueWrapper) {
        return;
    }
    void *moduleId = nullptr;
    napi_unwrap(env, queueWrapper, &moduleId);
    if (!moduleId) { // that is why moduleId is started from 1
        return;
    }
#ifdef NODE_RCP
    std::shared_ptr<AsyncCallbackQueue> queue;
#else
    AsyncCallback handler;
#endif
    {
        std::lock_guard lock(GetMutexInstance());
        auto it = GetHandlerQueueMapInstance().find(reinterpret_cast<uint64_t>(moduleId));
        if (it == GetHandlerQueueMapInstance().end() || !it->second) {
            return;
        }
#ifdef NODE_RCP
        queue = it->second;
#else
        handler = it->second->Pop();
#endif
    }
#ifdef NODE_RCP
    while (!queue->Empty()) {
        auto handler = queue->Pop();
        if (handler) {
            handler();
        }
    }
#else
    if (handler) {
        handler();
    }
#endif
}

void NapiCallThreadsafeFunction(napi_env env, napi_threadsafe_function func, const AsyncCallback &handler,
                                uint64_t moduleId, int workPriority)
{
    bool find = false;
    {
        std::lock_guard lock(GetMutexInstance());
        auto it = GetHandlerQueueMapInstance().find(moduleId);
        if (it == GetHandlerQueueMapInstance().end()) {
            return;
        }
        it->second->Push(handler, workPriority);
        find = true;
    }

    if (find) {
        napi_call_threadsafe_function(func, func, napi_tsfn_nonblocking);
    }
}

bool InstanceOf(napi_env env, napi_value value, napi_value constructor)
{
    if (GetValueType(env, value) != napi_object) {
        return false;
    }

    bool is = false;
    RCP_NAPI_CALL_BASE(env, napi_instanceof(env, value, constructor, &is), false);
    return is;
}

napi_value NewInstance(napi_env env, napi_value constructor, size_t argc, const napi_value *argv)
{
    napi_value value = nullptr;
    RCP_NAPI_CALL(env, napi_new_instance(env, constructor, argc, argv, &value));
    return value;
}

bool InstanceOfFromName(napi_env env, napi_value value, const std::string &className)
{
    auto global = GetGlobal(env);
    if (GetValueType(env, global) == napi_undefined) {
        return false;
    }
    auto constructor = GetNamedProperty(env, global, className);
    if (GetValueType(env, constructor) != napi_function) {
        return false;
    }
    return InstanceOf(env, value, constructor);
}

napi_value GetValueFromGlobal(napi_env env, const std::string &className)
{
    auto global = GetGlobal(env);
    if (GetValueType(env, global) == napi_undefined) {
        return GetUndefined(env);
    }
    return GetNamedProperty(env, global, className);
}

void DeleteReference(napi_env env, napi_ref &ref)
{
    if (ref) {
        (void)napi_delete_reference(env, ref);
        ref = nullptr;
    }
}

napi_value CreateArrayBufferFromString(napi_env env, const std::string &str)
{
    if (str.empty()) {
        return GetUndefined(env);
    }
    void *dataNapi = nullptr;
    napi_value arrayBuffer = CreateArrayBuffer(env, str.size(), &dataNapi);
    if (!ValueIsArrayBuffer(env, arrayBuffer) || !dataNapi) {
        return GetUndefined(env);
    }
    errno_t ret = memcpy_s(dataNapi, str.size(), str.data(), str.size());
    if (ret != EOK) {
        return GetUndefined(env);
    }
    return arrayBuffer;
}

napi_value CreateArrayBufferFromStringPtr(napi_env env, const std::shared_ptr<std::string> &str)
{
    if (str->empty()) {
        return GetUndefined(env);
    }
    void *dataNapi = nullptr;
    napi_value arrayBuffer = CreateArrayBuffer(env, str->size(), &dataNapi);
    if (!ValueIsArrayBuffer(env, arrayBuffer) || !dataNapi) {
        return GetUndefined(env);
    }
    errno_t ret = memcpy_s(dataNapi, str->size(), str->data(), str->size());
    if (ret != EOK) {
        return GetUndefined(env);
    }
    return arrayBuffer;
}

AsyncCallback AsyncCallbackQueue::Pop()
{
    std::lock_guard lock(mutex);
    if (queue_.empty()) {
        return {};
    }
    auto s = queue_.top();
    queue_.pop();
    return s.handler;
}

bool AsyncCallbackQueue::Empty()
{
    std::lock_guard lock(mutex);
    return queue_.empty();
}

void AsyncCallbackQueue::Push(const AsyncCallback &handler, int priority)
{
    std::lock_guard lock(mutex);
    queue_.emplace(handler, priority);
    RCP_LOGD("Push to napi handlers queue. Queue size is %{public}zu. Top priority is %{public}d", queue_.size(),
             queue_.top().priority);
}

napi_threadsafe_function CreateThreadSafeFunc(napi_env env)
{
    napi_threadsafe_function func = nullptr;
    static std::atomic<uint64_t> id = 0;
    auto name = std::string("ThreadSafe") + std::to_string(id++);
    napi_create_threadsafe_function(env, nullptr, nullptr, CreateStringUtf8(env, name), 0, 1, nullptr, nullptr, nullptr,
                                    ThreadSafeJsCallback, &func);
    return func;
}

/* promise  */
bool ValueIsPromise(napi_env env, napi_value value)
{
    bool is = false;
    if (napi_is_promise(env, value, &is) != napi_ok) {
        return false;
    }
    return is;
}

void AttachToPromise(napi_env env, napi_value promise, napi_callback nativeThenCallback,
                     napi_callback nativeCatchCallback, void *arg)
{
    auto thenFunc = GetNamedProperty(env, promise, "then");
    auto thenCallback = CreateFunction(env, "thenCallback", nativeThenCallback, arg);
    auto thenPromise = CallFunction(env, promise, thenFunc, 1, &thenCallback);

    auto catchFunc = GetNamedProperty(env, thenPromise, "catch");
    auto catchFuncCallback = CreateFunction(env, "catchFuncCallback", nativeCatchCallback, arg);
    CallFunction(env, thenPromise, catchFunc, 1, &catchFuncCallback);
}

std::string GetErrorMessage(napi_env env, napi_value arg)
{
    auto type = GetValueType(env, arg);
    if (type == napi_string) {
        return GetStringFromValueUtf8(env, arg);
    }
    if (type == napi_object) {
        const char *messageProperty = "message";
        if (HasNamedProperty(env, arg, messageProperty)) {
            return GetStringPropertyUtf8(env, arg, messageProperty);
        }
    }

    return {};
}

} // namespace OHOS::NetStackExt::NapiUtils
