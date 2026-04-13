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