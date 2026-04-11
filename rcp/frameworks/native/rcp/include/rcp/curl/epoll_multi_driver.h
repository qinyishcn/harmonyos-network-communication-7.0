/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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

namespace OHOS::NetStackExt::Rcp {

class RequestTask;
class DoRequestTask;
class AbortRequestTask;
class CancelRequestTask;
class ResumeSendingRequestTask;
class ResumeReceivingRequestTask;

class EpollMultiDriver {
public:
    EpollMultiDriver() = delete;
    explicit EpollMultiDriver(const std::shared_ptr<Synchronization::ManualResetEvent> &stop,
                              const std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> &incomingQueue,
                              const ConnectionConfiguration &connectionConfig);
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

    std::unordered_map<TransferId, std::shared_ptr<DoRequestTask>> knownTransfers_;
    std::unordered_map<CURL *, std::shared_ptr<DoRequestTask>> ongoingRequests_;
    std::unordered_map<Synchronization::FileDescriptor, std::shared_ptr<DoRequestTask>> requestsWithTimer_;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_EPOLL_MULTI_DRIVER_H
