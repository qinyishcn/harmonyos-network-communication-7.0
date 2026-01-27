/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
                       const std::shared_ptr<Response> &response, TransferErrorCallback errorCallback,
                       const std::shared_ptr<Response> &errorResponse);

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

private:
    std::shared_ptr<Synchronization::ManualResetEvent> stop_;
    ConnectionConfiguration connectionConfig_;
    int waitTimeoutMs_;
    std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> incomingQueue_;

    // here for call_once
    std::mutex initFlagMutex_;
    std::shared_ptr<std::atomic_bool> initFlag_ = std::make_shared<std::atomic_bool>(false);
};
} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_EPOLL_REQUEST_HANDLER_H
