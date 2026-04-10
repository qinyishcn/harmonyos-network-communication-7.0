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

#include "napi_data_recorder.h"

#include <utility>

#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {
NapiDataRecorder::NapiDataRecorder(NapiUtils::CallJsFunctionAtNativeThreadContext context)
    : napiContext_(std::move(context))
{
}

void NapiDataRecorder::RecordData(const std::shared_ptr<std::string> &data,
                                  DeferredDataReceiveCallbackResultCallback deferredResultCallback, uint64_t threadId)
{
    RCP_LOGD("NapiDataRecorder called at native. Data length is: %{public}zu", data->size());
    currentReceiveContext_ = std::make_shared<DataRecordContext>(napiContext_, data, std::move(deferredResultCallback));
    if (CommonUtils::GetCurrentThreadId() == threadId) {
        NapiRecordData();
        return;
    }
    auto sharedDataRecorder = shared_from_this();
    auto handler = [sharedDataRecorder, data]() {
        if (sharedDataRecorder) {
            sharedDataRecorder->NapiRecordData();
        }
    };
    NapiUtils::NapiCallThreadsafeFunction(napiContext_.env, napiContext_.func, handler, napiContext_.moduleId);
}

NapiDataRecorder::~NapiDataRecorder()
{
    RCP_LOGD("~NapiDataRecorder");
}

napi_value NapiDataRecorder::ThenCallback(napi_env env, napi_callback_info info)
{
    RCP_LOGD("Get positive result");

    napi_value thisVal = nullptr;
    size_t paramsCount = 1;
    napi_value params[1] = {};
    void *data = nullptr;
    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        RCP_LOGE("then napi get callback info failed");
        return NapiUtils::GetUndefined(env);
    }
    if (data == nullptr) {
        RCP_LOGE("then callback data is nullptr");
        return NapiUtils::GetUndefined(env);
    }
    auto dataRecordContext = reinterpret_cast<DataRecordContext *>(data);
    if (dataRecordContext == nullptr) {
        RCP_LOGE("then callback data record context is nullptr");
        return NapiUtils::GetUndefined(env);
    }
    dataRecordContext->deferredResultCallback(DataReceiveCallbackResult::CreatePositive());
    delete dataRecordContext;
    return NapiUtils::GetUndefined(env);
}

napi_value NapiDataRecorder::CatchCallback(napi_env env, napi_callback_info info)
{
    RCP_LOGE("Get error result");

    napi_value thisVal = nullptr;
    size_t paramsCount = 1;
    napi_value params[1] = {};
    void *data = nullptr;
    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        RCP_LOGE("catch napi get callback info failed");
        return NapiUtils::GetUndefined(env);
    }
    if (data == nullptr) {
        RCP_LOGE("catch callback data is nullptr");
        return NapiUtils::GetUndefined(env);
    }
    auto dataRecordContext = reinterpret_cast<DataRecordContext *>(data);
    if (dataRecordContext == nullptr) {
        RCP_LOGE("catch callback data record context is nullptr");
        return NapiUtils::GetUndefined(env);
    }
    if (!dataRecordContext->napiContext.valid()) {
        RCP_LOGE("catch callback napi context invalid");
        delete dataRecordContext;
        return NapiUtils::GetUndefined(env);
    }

    if (paramsCount == 1) {
        auto errorInfo = NapiUtils::GetErrorMessage(env, params[0]);
        dataRecordContext->deferredResultCallback(DataReceiveCallbackResult::CreateNegative(errorInfo));
    } else {
        dataRecordContext->deferredResultCallback(DataReceiveCallbackResult::CreateNegative(""));
    }
    delete dataRecordContext;
    return NapiUtils::GetUndefined(env);
}

void NapiDataRecorder::NapiRecordData()
{
    RCP_LOGD("NapiDataRecorder called at JS");

    if (!napiContext_.ref || !napiContext_.valid || !napiContext_.valid()) {
        RCP_LOGD("Invalid context");
        return;
    }

    auto function = NapiUtils::GetReference(napiContext_.env, napiContext_.ref);
    if (NapiUtils::GetValueType(napiContext_.env, function) != napi_function || !currentReceiveContext_->data ||
        currentReceiveContext_->data->empty()) {
        currentReceiveContext_->deferredResultCallback(
            DataReceiveCallbackResult::CreateNegative("Invalid napi callback"));
        return;
    }

    void *dataNapi = nullptr;
    auto arrayBuffer = NapiUtils::CreateArrayBuffer(napiContext_.env, currentReceiveContext_->data->size(), &dataNapi);
    if (!NapiUtils::ValueIsArrayBuffer(napiContext_.env, arrayBuffer) || !dataNapi) {
        return;
    }
    errno_t ret = memcpy_s(dataNapi, currentReceiveContext_->data->size(), currentReceiveContext_->data->data(),
                           currentReceiveContext_->data->size());
    if (ret != EOK) {
        RCP_LOGE("dataNapi memcpy_s fail, errno = %{public}d", ret);
    }

    auto napiCallResult = NapiUtils::CallFunctionExt(napiContext_.env, NapiUtils::GetUndefined(napiContext_.env),
                                                     function, 1, &arrayBuffer);
    if (napiCallResult.IsError()) {
        RCP_LOGE("Get error result synchronously");
        currentReceiveContext_->deferredResultCallback(
            DataReceiveCallbackResult::CreateNegative(napiCallResult.AsError()));
        return;
    }

    auto napiPromise = napiCallResult.AsValue();
    if (!NapiUtils::ValueIsPromise(napiContext_.env, napiPromise)) {
        RCP_LOGD("Get positive result synchronously");
        currentReceiveContext_->deferredResultCallback(DataReceiveCallbackResult::CreatePositive());
        return;
    }

    RCP_LOGD("Get a promise. Attach to it");
    auto dataRecordContext =
        new (std::nothrow) DataRecordContext(currentReceiveContext_->napiContext, currentReceiveContext_->data,
                                             currentReceiveContext_->deferredResultCallback);
    if (!dataRecordContext) {
        RCP_LOGE("new data record context is nullptr");
        return;
    }
    NapiUtils::AttachToPromise(napiContext_.env, napiPromise, ThenCallback, CatchCallback, dataRecordContext);
}
} // namespace OHOS::NetStackExt::Rcp