/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_NAPI_DATA_REQUESTER_H
#define REMOTE_COMMUNICATION_NAPI_DATA_REQUESTER_H

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <memory>
#include <string>
#include <utility>

#include "napi_utils.h"

#include "rcp/configuration.h"
#include "spinlock_mutex.h"

namespace OHOS::NetStackExt::Rcp {

class NapiDataRequester : public std::enable_shared_from_this<NapiDataRequester> {
public:
    explicit NapiDataRequester(NapiUtils::CallJsFunctionAtNativeThreadContext context);
    DataRequestResult RequestData(size_t bytesRequested, long timeoutMs,
                                  DeferredDataRequestResultCallback doneCallback);
    ~NapiDataRequester();

private:
    struct DataRequestContext {
        DataRequestContext(NapiUtils::CallJsFunctionAtNativeThreadContext napiContext, size_t bytesRequested,
                           DeferredDataRequestResultCallback deferredResultCallback)
            : napiContext(std::move(napiContext)),
              bytesRequested(bytesRequested),
              deferredResultCallback(std::move(deferredResultCallback))
        {
        }
        ~DataRequestContext();

        NapiUtils::CallJsFunctionAtNativeThreadContext napiContext;
        size_t bytesRequested;
        std::mutex mutex;
        std::condition_variable cv;
        std::mutex pauseAccessMutex;
        DeferredDataRequestResultCallback deferredResultCallback;
        DataRequestResult result = DataRequestResult::CreateNegative("");
        bool ready = false;
        bool reportResultViaCallback = false;
        void CallBack(const DataRequestResult &result);
    };

    std::shared_ptr<DataRequestContext> currentRequestContext_;
    NapiUtils::CallJsFunctionAtNativeThreadContext napiContext_;
    void NapiRequestData();

    static napi_value ThenCallback(napi_env env, napi_callback_info info);
    static napi_value CatchCallback(napi_env env, napi_callback_info info);
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_NAPI_DATA_REQUESTER_H