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

#ifndef REMOTE_COMMUNICATION_NAPI_UTILS_H
#define REMOTE_COMMUNICATION_NAPI_UTILS_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <iosfwd>
#include <memory>
#include <queue>
#include <vector>

#include "initializer_list"
#include "napi/native_api.h"
#include "rcp_native_common_utils.h"

#undef NAPI_CALL_BASE
#undef NAPI_CALL
#undef NAPI_CALL_RETURN_VOID

#define RCP_NAPI_RETVAL_NOTHING
#define RCP_NAPI_CALL_BASE(env, theCall, retVal) \
    do {                                         \
        if ((theCall) != napi_ok) {              \
            return retVal;                       \
        }                                        \
    } while (0)
#define RCP_NAPI_CALL(env, theCall) RCP_NAPI_CALL_BASE(env, theCall, nullptr)
#define RCP_NAPI_CALL_RETURN_VOID(env, theCall) RCP_NAPI_CALL_BASE(env, theCall, RCP_NAPI_RETVAL_NOTHING)

namespace OHOS::NetStackExt::NapiUtils {
napi_valuetype GetValueType(napi_env env, napi_value value);

/* named property */
bool HasNamedProperty(napi_env env, napi_value object, const std::string &propertyName);

napi_value GetNamedProperty(napi_env env, napi_value object, const std::string &propertyName);

void SetNamedProperty(napi_env env, napi_value object, const std::string &name, napi_value value);

std::vector<std::string> GetPropertyNames(napi_env env, napi_value object);

/* UINT32 */
napi_value CreateUint32(napi_env env, uint32_t code);

napi_value CreateInt64(napi_env env, int64_t code);

uint32_t GetUint32FromValue(napi_env env, napi_value value);

uint32_t GetUint32Property(napi_env env, napi_value object, const std::string &propertyName);

void SetUint32Property(napi_env env, napi_value object, const std::string &name, uint32_t value);

void SetInt64Property(napi_env env, napi_value object, const std::string &name, int64_t value);

/* INT32 */
napi_value CreateInt32(napi_env env, int32_t code);

int32_t GetInt32FromValue(napi_env env, napi_value value);

int32_t GetInt32Property(napi_env env, napi_value object, const std::string &propertyName);

void SetInt32Property(napi_env env, napi_value object, const std::string &name, int32_t value);

/* DOUBLE */
napi_value CreateDouble(napi_env env, double code);

double GetDoubleFromValue(napi_env env, napi_value value);

double GetDoubleProperty(napi_env env, napi_value object, const std::string &propertyName);

void SetDoubleProperty(napi_env env, napi_value object, const std::string &name, double value);

/* String UTF8 */
napi_value CreateStringUtf8(napi_env env, const std::string &str);

std::string GetStringFromValueUtf8(napi_env env, napi_value value);

std::string GetStringPropertyUtf8(napi_env env, napi_value object, const std::string &propertyName);

void SetStringPropertyUtf8(napi_env env, napi_value object, const std::string &name, const std::string &value);

/* array buffer */
bool ValueIsArrayBuffer(napi_env env, napi_value value);

void *GetInfoFromArrayBufferValue(napi_env env, napi_value value, size_t &length);

napi_value CreateArrayBuffer(napi_env env, size_t length, void **data);

napi_value CreateSendableArrayBuffer(napi_env env, napi_value dataNapi, size_t length);

/* object */
napi_value CreateObject(napi_env env);

napi_value CreateSendableObjectWithProperties(napi_env env, const std::vector<napi_property_descriptor> &desc);

/* undefined */
napi_value GetUndefined(napi_env env);

/* function */
napi_value CallFunction(napi_env env, napi_value recv, napi_value func, size_t argc, const napi_value *argv);

class NapiCallResult {
public:
    explicit NapiCallResult(napi_value value) : value_(value), isError_(false) {}
    explicit NapiCallResult(std::string error) : error_(std::move(error)) {}

    [[nodiscard]] bool IsError() const
    {
        return isError_;
    }

    [[nodiscard]] const std::string &AsError() const
    {
        return error_;
    }

    [[nodiscard]] napi_value AsValue() const
    {
        return value_;
    }

private:
    napi_value value_ = nullptr;
    const std::string error_;
    bool isError_ = true;
};

NapiCallResult CallFunctionExt(napi_env env, napi_value recv, napi_value func, size_t argc, const napi_value *argv);

napi_value CreateFunction(napi_env env, const std::string &name, napi_callback func, void *arg);

/* reference */
napi_ref CreateReference(napi_env env, napi_value callback);

napi_value GetReference(napi_env env, napi_ref ref);

/* boolean */
bool GetBooleanProperty(napi_env env, napi_value object, const std::string &propertyName);

void SetBooleanProperty(napi_env env, napi_value object, const std::string &name, bool value);

napi_value GetBoolean(napi_env env, bool value);

bool GetBooleanFromValue(napi_env env, napi_value value);

/* define properties */
void DefineProperties(napi_env env, napi_value object,
                      const std::initializer_list<napi_property_descriptor> &properties);

/* array */
napi_value CreateArray(napi_env env, size_t length);
napi_value CreateSendableArrayWithLength(napi_env env, size_t length);
void SetArrayElement(napi_env env, napi_value array, uint32_t index, napi_value value);
bool IsArray(napi_env env, napi_value value);
uint32_t GetArrayLength(napi_env env, napi_value arr);
napi_value GetArrayElement(napi_env env, napi_value arr, uint32_t index);

/* JSON */
napi_value JsonStringify(napi_env env, napi_value object);

napi_value JsonParse(napi_env env, const std::string &inStr);

// everything else should bind to UvHandler
using AsyncCallback = std::function<void()>;

static constexpr int DefaultCallbackPriority = 0;

class AsyncCallbackQueue {
public:
    AsyncCallback Pop();
    void Push(const AsyncCallback &handler, int priority = DefaultCallbackPriority);
    bool Empty();

private:
    std::mutex mutex;

    struct QueueItem {
        AsyncCallback handler;
        int priority;
        QueueItem(AsyncCallback handler, int priority) : handler(std::move(handler)), priority(priority) {}

        friend bool operator<(const QueueItem &a, const QueueItem &b)
        {
            return a.priority < b.priority;
        }
    };
    std::priority_queue<QueueItem> queue_;
};

void NapiCallThreadsafeFunction(napi_env env, napi_threadsafe_function func, const AsyncCallback &handler,
                                uint64_t moduleId, int workPriority = DefaultCallbackPriority);

/* scope */
napi_handle_scope OpenScope(napi_env env);

void CloseScope(napi_env env, napi_handle_scope scope);

/* error */
std::string GetErrorMessage(napi_env env, napi_value arg);

std::shared_ptr<std::string> GetStringSharedPtrFromValueUtf8(napi_env env, napi_value value);

std::shared_ptr<std::string> GetStringSharedPtrPropertyUtf8(napi_env env, napi_value object,
                                                            const std::string &propertyName);

bool InstanceOf(napi_env env, napi_value value, napi_value constructor);

uint64_t GetUint64FromValue(napi_env env, napi_value value);

std::shared_ptr<std::string> JsonStringifyToSharedPtrString(napi_env env, napi_value object);

napi_value NewInstance(napi_env env, napi_value constructor, size_t argc, const napi_value *argv);

napi_value GetGlobal(napi_env env);

bool InstanceOfFromName(napi_env env, napi_value value, const std::string &className);

napi_value GetValueFromGlobal(napi_env env, const std::string &className);

void DeleteReference(napi_env env, napi_ref &ref);

template <typename ReturnType>
ReturnType CallJsFunctionAtNativeThread(napi_env env, napi_ref ref, napi_threadsafe_function func,
                                        const std::function<bool()> &valid,
                                        const std::function<std::vector<napi_value>()> &argMaker,
                                        const std::function<ReturnType(napi_value)> &parser, uint64_t id)
{
    std::shared_ptr<std::promise<ReturnType>> promise = std::make_shared<std::promise<ReturnType>>();
    auto future = promise->get_future();
    auto handler = [env, promise, ref, argMaker, parser, valid]() {
        if (!ref || !valid || !valid()) {
            promise->set_value({});
            return;
        }
        napi_value function = GetReference(env, ref);
        if (GetValueType(env, function) == napi_function) {
            auto argv = argMaker();
            auto returnValue = CallFunction(env, GetUndefined(env), function, argv.size(), argv.data());
            promise->set_value(parser(returnValue));
        } else {
            promise->set_value({});
        }
    };
    NapiCallThreadsafeFunction(env, func, handler, id);
    future.wait();
    return future.get();
}

napi_value CreateArrayBufferFromString(napi_env env, const std::string &str);

napi_value CreateArrayBufferFromStringPtr(napi_env env, const std::shared_ptr<std::string> &str);

uint64_t CreateAsyncCallbackQueue(napi_env env);

int64_t GetInt64FromValue(napi_env env, napi_value value);

int64_t GetInt64FromNumberValue(napi_env env, napi_value value);

void ThreadSafeJsCallback(napi_env env, napi_value, void *, void *);

napi_threadsafe_function CreateThreadSafeFunc(napi_env env);

bool ValueIsPromise(napi_env env, napi_value value);
void AttachToPromise(napi_env env, napi_value promise, napi_callback nativeThenCallback,
                     napi_callback nativeCatchCallback, void *arg);

struct CallJsFunctionAtNativeThreadContext {
    napi_env env = nullptr;
    napi_ref ref = nullptr;
    napi_threadsafe_function func = nullptr;
    std::function<bool()> valid = nullptr;
    uint64_t moduleId = 0;
};

struct CallJsFunctionAtNativeThreadAsyncContext : CallJsFunctionAtNativeThreadContext {
    std::function<std::vector<napi_value>()> argMaker;
    napi_callback then = nullptr;
    napi_callback caught = nullptr;
};

template <typename ReturnType>
ReturnType CallJsFunctionAtNativeThreadAsync(const CallJsFunctionAtNativeThreadAsyncContext &context,
                                             ReturnType defaultValue)
{
    std::shared_ptr<std::promise<ReturnType>> promise = std::make_shared<std::promise<ReturnType>>();
    auto future = promise->get_future();
    auto handler = [defaultValue, context, promise]() {
        if (!context.ref || !context.valid || !context.valid()) {
            promise->set_value(defaultValue);
            return;
        }
        napi_value function = GetReference(context.env, context.ref);
        if (GetValueType(context.env, function) == napi_function) {
            auto argv = context.argMaker();
            auto napiPromise = CallFunction(context.env, GetUndefined(context.env), function, argv.size(), argv.data());
            if (!ValueIsPromise(context.env, napiPromise)) {
                promise->set_value(defaultValue);
                return;
            }
            NapiUtils::AttachToPromise(context.env, napiPromise, context.then, context.caught, promise.get());
        } else {
            promise->set_value(defaultValue);
        }
    };
    NapiCallThreadsafeFunction(context.env, context.func, handler, context.moduleId);
    future.wait();
    return future.get();
}

void GetSecureDataPropertyUtf8(napi_env env, napi_value object, const std::string &propertyName,
                               CommonUtils::SecureData &data);

void GetSecureDataFromValueUtf8(napi_env env, napi_value value, CommonUtils::SecureData &data);
} // namespace OHOS::NetStackExt::NapiUtils
#endif /* REMOTE_COMMUNICATION_NAPI_UTILS_H */
