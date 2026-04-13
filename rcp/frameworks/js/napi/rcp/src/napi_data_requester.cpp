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

#include "napi_data_requester.h"

#include <chrono>
#include <utility>

#include "rcp_native_log.h"

namespace OHOS::NetStackExt::Rcp {

NapiDataRequester::NapiDataRequester(NapiUtils::CallJsFunctionAtNativeThreadContext context)
    : napiContext_(std::move(context))
{
}

DataRequestResult NapiDataRequester::RequestData(size_t bytesRequested, long timeoutMs,
                                                 DeferredDataRequestResultCallback doneCallback)
{
    RCP_LOGD("NapiDataRequester called at native thread. Timeout set to %{public}ld ms", timeoutMs);
    currentRequestContext_ =
        std::make_shared<DataRequestContext>(napiContext_, bytesRequested, std::move(doneCallback));

    if (timeoutMs == 0) {
        currentRequestContext_->reportResultViaCallback = true;
    }

    auto weak = weak_from_this();
    auto handler = [weak]() {
        auto strong = weak.lock();
        if (strong) {
            strong->NapiRequestData();
        }
    };
    NapiUtils::NapiCallThreadsafeFunction(napiContext_.env, napiContext_.func, handler, napiContext_.moduleId);

    if (currentRequestContext_->reportResultViaCallback) {
        return DataRequestResult::CreatePaused();
    }
    DataRequestResult result;
    {
        // Wait until JS thread sends data
        std::unique_lock lk(currentRequestContext_->mutex);
        if (!currentRequestContext_->cv.wait_for(lk, std::chrono::milliseconds(timeoutMs), [weak] {
                auto strong = weak.lock();
                if (strong) {
                    return strong->currentRequestContext_->ready;
                }
                return false;
            })) {
            std::lock_guard lock(currentRequestContext_->pauseAccessMutex);
            if (!currentRequestContext_->ready) {
                currentRequestContext_->reportResultViaCallback = true;
                return DataRequestResult::CreatePaused();
            }
        }

        if (currentRequestContext_->result.data.use_count() > 0) {
            RCP_LOGD("Get %{public}zu bytes to transfer. Abort flag set to %{public}d",
                     currentRequestContext_->result.data->size(), currentRequestContext_->result.abort);
        } else {
            RCP_LOGD("Get no bytes to transfer. Abort flag set to %{public}d", currentRequestContext_->result.abort);
        }

        result = std::move(currentRequestContext_->result);
    }

    currentRequestContext_ = nullptr;
    return result;
}

void NapiDataRequester::DataRequestContext::CallBack(const DataRequestResult &requestResult)
{
    std::lock_guard lock(mutex);
    std::lock_guard lock2(pauseAccessMutex);

    if (reportResultViaCallback) {
        RCP_LOGD("Callback with result");
        deferredResultCallback(requestResult);
    } else {
        RCP_LOGD("Unblock native");
        this->result = requestResult;
        ready = true;
        cv.notify_one();
    }
}

NapiDataRequester::DataRequestContext::~DataRequestContext()
{
    RCP_LOGD("~DataRequestContext");
}

napi_value NapiDataRequester::ThenCallback(napi_env env, napi_callback_info info)
{
    RCP_LOGD("Get positive result");
    napi_value thisVal = nullptr;
    size_t paramsCount = 1;
    napi_value params[1] = {};
    void *data = nullptr;

    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        return NapiUtils::GetUndefined(env);
    }
    if (data == nullptr) {
        return NapiUtils::GetUndefined(env);
    }

    auto weak = reinterpret_cast<std::weak_ptr<DataRequestContext> *>(data);
    auto dataRequestContext = weak->lock();
    delete weak;
    if (!dataRequestContext) {
        return NapiUtils::GetUndefined(env);
    }
    if (!dataRequestContext->napiContext.valid()) {
        RCP_LOGD("Invalid context. Don't callback");
        return NapiUtils::GetUndefined(env);
    }

    if (paramsCount == 0 || !NapiUtils::ValueIsArrayBuffer(env, params[0])) {
        dataRequestContext->CallBack(DataRequestResult::CreateEmptyPositive());
        return NapiUtils::GetUndefined(env);
    }

    auto value = params[0];
    size_t length = 0;
    auto buffer = NapiUtils::GetInfoFromArrayBufferValue(env, value, length);
    if (!buffer || length <= 0) {
        dataRequestContext->CallBack(DataRequestResult::CreateEmptyPositive());
        return NapiUtils::GetUndefined(env);
    }

    RCP_LOGD("Get %{public}zu bytes from user", length);
    auto s = std::make_shared<std::string>();
    s->append(reinterpret_cast<char *>(buffer), length);
    dataRequestContext->CallBack(DataRequestResult::CreatePositive(s));
    return NapiUtils::GetUndefined(env);
}

napi_value NapiDataRequester::CatchCallback(napi_env env, napi_callback_info info)
{
    RCP_LOGE("Get error result");

    napi_value thisVal = nullptr;
    size_t paramsCount = 1;
    napi_value params[1] = {};
    void *data = nullptr;
    if (napi_get_cb_info(env, info, &paramsCount, params, &thisVal, &data) != napi_ok) {
        return NapiUtils::GetUndefined(env);
    }
    if (data == nullptr) {
        return NapiUtils::GetUndefined(env);
    }

    auto weak = reinterpret_cast<std::weak_ptr<DataRequestContext> *>(data);
    auto dataRequestContext = weak->lock();
    delete weak;
    if (!dataRequestContext) {
        return NapiUtils::GetUndefined(env);
    }
    if (!dataRequestContext->napiContext.valid()) {
        RCP_LOGD("Invalid context. Don't callback");
        return NapiUtils::GetUndefined(env);
    }

    if (paramsCount == 1) {
        auto errorInfo = NapiUtils::GetErrorMessage(env, params[0]);
        dataRequestContext->CallBack(DataRequestResult::CreateNegative(errorInfo));
    } else {
        dataRequestContext->CallBack(DataRequestResult::CreateNegative(""));
    }

    return NapiUtils::GetUndefined(env);
}

void NapiDataRequester::NapiRequestData()
{
    RCP_LOGD("NapiDataRequester called at JS");

    if (!napiContext_.ref || !napiContext_.valid || !napiContext_.valid()) {
        currentRequestContext_->CallBack(DataRequestResult::CreateNegative("Invalid context"));
        return;
    }

    auto function = NapiUtils::GetReference(napiContext_.env, napiContext_.ref);
    if (napi_function != NapiUtils::GetValueType(napiContext_.env, function)) {
        currentRequestContext_->CallBack(DataRequestResult::CreateNegative("Invalid napi callback"));
        return;
    }

    auto napiBytesRequested = NapiUtils::CreateUint32(napiContext_.env, currentRequestContext_->bytesRequested);

    auto napiPromise = NapiUtils::CallFunction(napiContext_.env, NapiUtils::GetUndefined(napiContext_.env), function, 1,
                                               &napiBytesRequested);
    if (!NapiUtils::ValueIsPromise(napiContext_.env, napiPromise)) {
        RCP_LOGE("Unexpected synchronously result was obtained");
        return;
    }

    RCP_LOGD("Get a promise. Attach to it");
    auto s = new (std::nothrow) std::weak_ptr<DataRequestContext>(currentRequestContext_);
    if (!s) {
        return;
    }
    NapiUtils::AttachToPromise(napiContext_.env, napiPromise, ThenCallback, CatchCallback, s);
}

NapiDataRequester::~NapiDataRequester()
{
    RCP_LOGD("~NapiDataRequester");
}

} // namespace OHOS::NetStackExt::Rcp