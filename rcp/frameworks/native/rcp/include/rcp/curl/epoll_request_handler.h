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

#ifndef REMOTE_COMMUNICATION_EPOLL_REQUEST_HANDLER_H
#define REMOTE_COMMUNICATION_EPOLL_REQUEST_HANDLER_H

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <condition_variable>

#include "curl/curl.h"

#include "rcp/connection_configuration.h"
#include "rcp/response.h"
#include "thread_safe_storage.h"
#include "transfer_callbacks.h"

namespace OHOS::NetStackExt::Rcp {

class RequestTask;

class EpollRequestHandler {
public:
    explicit EpollRequestHandler(const ConnectionConfiguration &connectionConfig, int waitTimeoutMs = 5000);
    ~EpollRequestHandler();

    TransferId Process(CURL *easyHandle, const TransferStartedCallback &startedCallback,
                       const TransferDoneCallback &responseCallback, const TransferCanceledCallback &cancelledCallback,
                       const TransferAbortedCallback &abortedCallback,
                       const TransferReadWriteTimeoutCallback &timeoutCallback,
                       const std::shared_ptr<Response> &response, const TransferErrorCallback &errorCallback,
                       const std::shared_ptr<Response> &errorResponse, std::string &&cookieRepoIdent);

    /**
     * Use it to cancel a specific transfer
     */
    void Cancel(const TransferId &transferToCancel);
    void Close();
    void ReCreate();

    /**
     * Use it to cancel all transfers
     */
    void Cancel();

    void ResumeSending(const TransferId &transferToResume, ResumedCallback resumedCallback);
    void ResumeReceiving(const TransferId &transferToResume, ResumedCallback resumedCallback);

    void Abort(const TransferId &transferToAbort);
    void SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                    SetCookiesCallback &&setCookiesCallback);
    void GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback);
    void SetDefaultSessionFlag();
private:
    std::shared_ptr<Synchronization::ManualResetEvent> stop_;
    ConnectionConfiguration connectionConfig_;
    int waitTimeoutMs_;
    std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> incomingQueue_;

    // here for call_once
    std::mutex initFlagMutex_;
    std::shared_ptr<std::atomic_bool> initFlag_ = std::make_shared<std::atomic_bool>(false);
    std::atomic_bool isDefaultSession_ = false;
    void SendIoTask();
};
} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_EPOLL_REQUEST_HANDLER_H
