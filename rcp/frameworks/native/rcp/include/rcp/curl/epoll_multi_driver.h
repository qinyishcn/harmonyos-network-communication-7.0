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

#ifndef REMOTE_COMMUNICATION_EPOLL_MULTI_DRIVER_H
#define REMOTE_COMMUNICATION_EPOLL_MULTI_DRIVER_H

#include <map>
#include <memory>

#include "curl/curl.h"

#include "epoller.h"
#include "thread_safe_storage.h"
#include "timeout_timer.h"
#include "rcp/connection_configuration.h"
#include "transfer_callbacks.h"
#include "cookie_repo_map.h"

namespace OHOS::NetStackExt::Rcp {

class RequestTask;
class DoRequestTask;
class AbortRequestTask;
class CancelRequestTask;
class ResumeSendingRequestTask;
class ResumeReceivingRequestTask;
class SetCookiesTask;
class GetCookiesTask;

class EpollMultiDriver {
public:
    EpollMultiDriver() = delete;
    explicit EpollMultiDriver(const std::shared_ptr<Synchronization::ManualResetEvent> &stop,
                              const std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> &incomingQueue,
                              const ConnectionConfiguration &connectionConfig, bool isDefaultSession = false);
    ~EpollMultiDriver();

    // Returns false if stop is requested
    bool Step(int waitEventsTimeoutMs);

private:
    class CurlSocketContext {
    public:
        CurlSocketContext(Synchronization::Epoller &poller, curl_socket_t socket, int action);
        void Reassign(curl_socket_t socket, int action);
        ~CurlSocketContext();

    private:
        Synchronization::Epoller &poller_;
        curl_socket_t sockDescriptor_;
    };

    void FlushCallback();
    void SetCookies(const SetCookiesTask &setCookiesTask);
    void GetCookies(const GetCookiesTask &getCookiesTask);
    void ClearUnStartedRequests();
    void AbortCallback(const AbortRequestTask &abortRequest);
    void CancelCallback(const CancelRequestTask &cancellationRequest);
    void ResumeRequestSending(const ResumeSendingRequestTask &toResume);
    void ResumeRequestReceiving(const ResumeReceivingRequestTask &toResume);
    void StartRequestCallback(const DoRequestTask &transferRequest);
    void TimeoutCallback(const std::shared_ptr<DoRequestTask> &transferRequest);
    void ReCreateCallback();
    void StopReadWriteTimer(const std::shared_ptr<DoRequestTask> &transferRequest);
    [[nodiscard]] std::shared_ptr<DoRequestTask> GetTimeoutRequest(Synchronization::FileDescriptor fd);

    std::shared_ptr<DoRequestTask> SearchForRequestTask(const TransferId &transferId);

    int MultiTimeoutCallback(long timeoutMs);
    int MultiSocketCallback(curl_socket_t s, int action, CurlSocketContext *socketContext);

    void EpollTimerCallback();
    void EpollSocketCallback(int fd, uint32_t revents);

    void CheckMultiInfo();

    void Initialize();
    void IncomingRequestCallback();

    std::shared_ptr<Synchronization::ManualResetEvent> stop_;
    std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> incomingQueue_;
    ConnectionConfiguration connectionConfig_;

    std::shared_ptr<Synchronization::Epoller> poller_ = std::make_shared<Synchronization::Epoller>();
    Synchronization::TimeoutTimer timeoutTimer_;

    CURLM *multi_ = nullptr;
    // Number of running handles
    int still_running = 0;
    std::unique_ptr<CookieRepoMap> cookieMap_;
    std::chrono::steady_clock::time_point cookieFlushTime_;
    static inline const auto cookieFlushInterval_ = std::chrono::seconds(30);
    std::unordered_map<TransferId, std::shared_ptr<DoRequestTask>> knownTransfers_;
    std::unordered_map<CURL *, std::shared_ptr<DoRequestTask>> ongoingRequests_;
    std::unordered_map<Synchronization::FileDescriptor, std::shared_ptr<DoRequestTask>> requestsWithTimer_;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_EPOLL_MULTI_DRIVER_H
