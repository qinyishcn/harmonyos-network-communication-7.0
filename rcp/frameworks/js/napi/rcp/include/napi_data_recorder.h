/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_NAPI_DATA_RECORDER_H
#define REMOTE_COMMUNICATION_NAPI_DATA_RECORDER_H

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
class NapiDataRecorder : public std::enable_shared_from_this<NapiDataRecorder> {
public:
    explicit NapiDataRecorder(NapiUtils::CallJsFunctionAtNativeThreadContext context);
    void RecordData(const std::shared_ptr<std::string> &data,
                    DeferredDataReceiveCallbackResultCallback deferredResultCallback, uint64_t threadId);

    ~NapiDataRecorder();

private:
    struct DataRecordContext {
        NapiUtils::CallJsFunctionAtNativeThreadContext napiContext;
        std::shared_ptr<std::string> data;
        DeferredDataReceiveCallbackResultCallback deferredResultCallback;

        DataRecordContext(NapiUtils::CallJsFunctionAtNativeThreadContext napiContext, std::shared_ptr<std::string> data,
                          DeferredDataReceiveCallbackResultCallback deferredResultCallback)
            : napiContext(std::move(napiContext)),
              data(std::move(data)),
              deferredResultCallback(std::move(deferredResultCallback))
        {
        }
    };

    std::shared_ptr<DataRecordContext> currentReceiveContext_;
    NapiUtils::CallJsFunctionAtNativeThreadContext napiContext_;
    void NapiRecordData();

    static napi_value ThenCallback(napi_env env, napi_callback_info info);
    static napi_value CatchCallback(napi_env env, napi_callback_info info);
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_NAPI_DATA_RECORDER_H