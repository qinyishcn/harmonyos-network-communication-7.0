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

#include <sstream>

#include "rcp/curl/epoll_request_handler.h"
#include "rcp/curl/epoll_multi_driver.h"
#include "rcp/curl/request_info.h"

#include <thread>
#include <utility>

namespace OHOS::NetStackExt::Rcp {

static TransferId GenerateTransferId()
{
    static std::atomic<uint64_t> id = 0;
    return "T#" + std::to_string(id++);
}

static void WorkingThreadBody(const std::shared_ptr<Synchronization::ManualResetEvent> &stop,
                              const std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> &incomingQueue,
                              ConnectionConfiguration connectionConfig, int waitTimeoutMs,
                              const std::shared_ptr<std::atomic_bool> &initFlag,
                              std::atomic_bool &notifyFlag, bool isDefaultSession)
{
    auto tempStop = CommonUtils::AtomicLoadShared(stop);
    auto tempIncomingQueue = CommonUtils::AtomicLoadShared(incomingQueue);
    auto tempInitFlag = CommonUtils::AtomicLoadShared(initFlag);
    tempInitFlag->store(true);
    notifyFlag.store(true, std::memory_order_release);
    notifyFlag.notify_all();
    std::stringstream ss;
    ss << std::this_thread::get_id();
    RCP_LOGD("WorkingThreadBody: %{public}s", ss.str().c_str());
    EpollMultiDriver driver(tempStop, tempIncomingQueue, connectionConfig, isDefaultSession);
    while (driver.Step(waitTimeoutMs)) {
    }
    tempInitFlag->store(false);
}

EpollRequestHandler::EpollRequestHandler(const ConnectionConfiguration &connectionConfig, int waitTimeoutMs)
    : stop_(std::make_shared<Synchronization::ManualResetEvent>()),
      connectionConfig_(connectionConfig),
      waitTimeoutMs_(waitTimeoutMs),
      incomingQueue_(std::make_shared<Synchronization::ThreadSafeStorage<RequestTask>>())
{
}

EpollRequestHandler::~EpollRequestHandler()
{
    RCP_LOGD("~EpollRequestHandler in");
    Close();
}

TransferId EpollRequestHandler::Process(CURL *easyHandle, const TransferStartedCallback &startedCallback,
                                        const TransferDoneCallback &responseCallback,
                                        const TransferCanceledCallback &cancelledCallback,
                                        const TransferAbortedCallback &abortedCallback,
                                        const TransferReadWriteTimeoutCallback &timeoutCallback,
                                        const std::shared_ptr<Response> &response,
                                        const TransferErrorCallback &errorCallback,
                                        const std::shared_ptr<Response> &errorResponse, std::string &&cookieRepoIdent)
{
    const auto transferId = GenerateTransferId();
    incomingQueue_->Push(DoRequestTask(easyHandle, startedCallback, responseCallback, cancelledCallback,
        abortedCallback, transferId, timeoutCallback, response, errorCallback, errorResponse,
                                       std::move(cookieRepoIdent)));
    SendIoTask();
    return transferId;
}

void EpollRequestHandler::SendIoTask()
{
    std::shared_ptr<Synchronization::ManualResetEvent> stop;
    CommonUtils::AtomicStoreShare(stop, stop_);
    std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> incomingQueue;
    CommonUtils::AtomicStoreShare(incomingQueue, incomingQueue_);
    std::shared_ptr<std::atomic_bool> initFlag;
    CommonUtils::AtomicStoreShare(initFlag, initFlag_);

    // here create a temp flag to notify
    std::atomic_bool notifyFlag = false;
    std::lock_guard lockGuard(initFlagMutex_);
    if (!initFlag_->load()) {
        CommonUtils::SafeAsyncTaskHolder::GetInstance().RunInNewThread(
            [&stop, &incomingQueue, connectionConfig = connectionConfig_,
             waitTimeoutMs = waitTimeoutMs_,  &initFlag, &notifyFlag,
             isDefaultSession = isDefaultSession_.load()]() -> void {
            WorkingThreadBody(stop, incomingQueue, connectionConfig, waitTimeoutMs, initFlag,
                                  notifyFlag, isDefaultSession);
            }, "OS_NET_RcpWork");
        notifyFlag.wait(false, std::memory_order_acquire);
    }
}

void EpollRequestHandler::SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                                     SetCookiesCallback &&setCookiesCallback)
{
    incomingQueue_->Push(SetCookiesTask(std::move(identifier),
                                        std::move(responseCookies), std::move(setCookiesCallback)));
    SendIoTask();
}

void EpollRequestHandler::GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback)
{
    incomingQueue_->Push(GetCookiesTask(std::move(identifier), std::move(getCookiesCallback)));
    SendIoTask();
}

void EpollRequestHandler::Cancel(const TransferId &transferToCancel)
{
    incomingQueue_->Push(CancelRequestTask(transferToCancel));
}

void EpollRequestHandler::Cancel()
{
    incomingQueue_->Push(FlushRequestsTask());
}

void EpollRequestHandler::Close()
{
    stop_->Set();
}

void EpollRequestHandler::ReCreate()
{
    incomingQueue_->Push(ReCreateTask());
}

void EpollRequestHandler::ResumeReceiving(const TransferId &transferToResume, ResumedCallback resumedCallback)
{
    incomingQueue_->Push(ResumeReceivingRequestTask(transferToResume, std::move(resumedCallback)));
}

void EpollRequestHandler::ResumeSending(const TransferId &transferToResume, ResumedCallback resumedCallback)
{
    incomingQueue_->Push(ResumeSendingRequestTask(transferToResume, std::move(resumedCallback)));
}

void EpollRequestHandler::Abort(const TransferId &transferToAbort)
{
    incomingQueue_->Push(AbortRequestTask(transferToAbort));
}

void EpollRequestHandler::SetDefaultSessionFlag()
{
    isDefaultSession_ = true;
}
} // namespace OHOS::NetStackExt::Rcp
