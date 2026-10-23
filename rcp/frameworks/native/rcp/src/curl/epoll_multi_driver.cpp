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

#include "rcp/curl/epoll_multi_driver.h"
#include "rcp_native_common_utils.h"
#include "rcp_native_log.h"
#include "rcp/curl/request_info.h"
#include "rcp/curl/transfer_pause_state.h"
#include "rcp/curl/curl_easy_helper.h"
#include "rcp/default_network_listener.h"
#include "rcp/curl/cookie_repo_map.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr size_t MAX_EPOLL_EVENTS = 32;

EpollMultiDriver::EpollMultiDriver(
    const std::shared_ptr<Synchronization::ManualResetEvent> &stop,
    const std::shared_ptr<Synchronization::ThreadSafeStorage<RequestTask>> &incomingQueue,
    const ConnectionConfiguration &connectionConfig, bool isDefaultSession)
    : stop_(stop), incomingQueue_(incomingQueue), connectionConfig_(connectionConfig),
      cookieMap_(isDefaultSession ? std::make_unique<CookieRepoMap>() : nullptr),
      cookieFlushTime_(std::chrono::steady_clock::now())
{
    RCP_LOGD("EpollMultiDriver in");
    Initialize();
}

void EpollMultiDriver::Initialize()
{
    stop_->RegisterForPolling(poller_);
    timeoutTimer_.RegisterForPolling(poller_);
    incomingQueue_->GetSyncEvent().RegisterForPolling(poller_);
    multi_ = curl_multi_init();
    if (!multi_) {
        RCP_LOGE("Failed to initialize curl_multi handle");
        return;
    }

    RCP_LOGD("maxConnectionsPerHost = %{public}ld, maxTotalConnections = %{public}ld, maxConnects = %{public}ld",
             connectionConfig_.maxConnectionsPerHost, connectionConfig_.maxTotalConnections,
             connectionConfig_.maxConnects);
    curl_multi_setopt(multi_, CURLMOPT_MAX_HOST_CONNECTIONS, connectionConfig_.maxConnectionsPerHost);
    curl_multi_setopt(multi_, CURLMOPT_MAX_TOTAL_CONNECTIONS, connectionConfig_.maxTotalConnections);
    curl_multi_setopt(multi_, CURLMOPT_MAXCONNECTS, connectionConfig_.maxConnects);

    static auto socketCallback =
        +[](CURL * /* easy */, curl_socket_t s, int action, void *userp, void *socketp) -> int {
        auto instance = (EpollMultiDriver *)userp;
        return instance->MultiSocketCallback(s, action, (CurlSocketContext *)socketp);
    };
    curl_multi_setopt(multi_, CURLMOPT_SOCKETDATA, this);
    // https://curl.se/libcurl/c/CURLMOPT_SOCKETFUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // When the curl_multi_socket_action function is called, it uses this callback to inform the
    // application about updates in the socket (file descriptor) status by doing none, one,
    // or multiple calls to the socket_callback. The callback function gets status updates
    // with changes since the previous time the callback was called. If the given callback pointer is set to NULL,
    // no callback is called.
    // libcurl then expects the application to monitor the sockets for the specific activities and
    // tell libcurl again when something happens on one of them. Tell libcurl by calling curl_multi_socket_action.
    curl_multi_setopt(multi_, CURLMOPT_SOCKETFUNCTION, socketCallback);

    static auto timerCallback = +[](CURLM *, long timeout_ms, void *userp) -> int {
        auto instance = (EpollMultiDriver *)userp;
        return instance->MultiTimeoutCallback(timeout_ms);
    };
    curl_multi_setopt(multi_, CURLMOPT_TIMERDATA, this);
    // https://curl.se/libcurl/c/CURLMOPT_TIMERFUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // Certain features, such as timeouts and retries, require you to call libcurl even
    // when there is no activity on the file descriptors.
    // Your callback function timer_callback should install a single non-repeating timer
    // with an expire time of timeout_ms milliseconds. When that timer fires, call either
    // curl_multi_socket_action or curl_multi_perform, depending on which interface you use.
    // If this callback is called when a timer is already running, this new expire time replaces
    // the former timeout. The application should then effectively cancel the old timeout and set a new timeout
    // using this new expire time.
    // A timeout_ms value of -1 passed to this callback means you should delete the timer. All other values are
    // valid expire times in number of milliseconds.
    // The timer_callback is called when the timeout expire time is changed.
    // The clientp pointer is set with CURLMOPT_TIMERDATA.
    // The timer callback should return 0 on success, and -1 on error. If this callback returns error,
    // all transfers currently in progress in this multi handle are aborted and made to fail.
    // This callback can be used instead of, or in addition to, curl_multi_timeout.
    curl_multi_setopt(multi_, CURLMOPT_TIMERFUNCTION, timerCallback);
}

EpollMultiDriver::~EpollMultiDriver()
{
    RCP_LOGD("~EpollMultiDriver in");

    ClearUnStartedRequests();
    FlushCallback();
    if (multi_) {
        RCP_LOGD("Start curl_multi_cleanup");
        curl_multi_cleanup(multi_);
        RCP_LOGD("curl_multi_cleanup is done");
    }
}

std::shared_ptr<DoRequestTask> EpollMultiDriver::GetTimeoutRequest(Synchronization::FileDescriptor fd)
{
    auto it = requestsWithTimer_.find(fd);
    if (it != requestsWithTimer_.end()) {
        return it->second;
    }
    return nullptr;
}

void EpollMultiDriver::StopReadWriteTimer(const std::shared_ptr<DoRequestTask> &transferRequest)
{
    if (transferRequest && transferRequest->response && transferRequest->response->timeoutTimer_) {
        transferRequest->response->timeoutTimer_->Stop();
        transferRequest->response->timeoutTimer_->ResetEvent();
        transferRequest->response->timeoutTimer_->UnregisterFromPolling();
        requestsWithTimer_.erase(transferRequest->response->timeoutTimer_->underlying_);
    }
}

void EpollMultiDriver::TimeoutCallback(const std::shared_ptr<DoRequestTask> &transferRequest)
{
    curl_multi_remove_handle(multi_, transferRequest->easyHandle);
    StopReadWriteTimer(transferRequest);
    ongoingRequests_.erase(transferRequest->easyHandle);
    knownTransfers_.erase(transferRequest->transferId);

    if (transferRequest->timeoutCallback) {
        transferRequest->timeoutCallback(transferRequest->transferId, transferRequest->easyHandle);
    }
}

bool EpollMultiDriver::Step(int waitEventsTimeoutMs)
{
    epoll_event events[MAX_EPOLL_EVENTS];
    int eventsToHandle = poller_->Wait(events, MAX_EPOLL_EVENTS, waitEventsTimeoutMs);
    const auto now = std::chrono::steady_clock::now();
    if (cookieMap_ && now >= cookieFlushTime_ + cookieFlushInterval_) {
        cookieFlushTime_ = now;
        cookieMap_->FlushAll();
    }
    if (eventsToHandle == -1 && errno == EBADF) {
        FlushCallback();
        return false;
    }
    if (eventsToHandle == -1 || eventsToHandle == 0) {
        if (errno != 0 && errno != EINTR && errno != EAGAIN && errno != EINPROGRESS) {
            RCP_LOGE("epoll result: %{public}d, errno: %{public}d", eventsToHandle, errno);
        }
        return true;
    }

    for (int idx = 0; idx < eventsToHandle; ++idx) {
        if (stop_->IsItYours(events[idx].data.fd)) {
            RCP_LOGD("Exit is requested");
            stop_->Reset();
            FlushCallback();
            return false;
        }
    }

    for (int idx = 0; idx < eventsToHandle; ++idx) {
        if (incomingQueue_->GetSyncEvent().IsItYours(events[idx].data.fd)) {
            IncomingRequestCallback();
        } else if (timeoutTimer_.IsItYours(events[idx].data.fd)) {
            EpollTimerCallback();
        } else if (auto transferRequest = GetTimeoutRequest(events[idx].data.fd)) {
            TimeoutCallback(transferRequest);
        } else { // curl socket event
            EpollSocketCallback(events[idx].data.fd, events[idx].events);
        }
    }

    return true;
}

void EpollMultiDriver::ClearUnStartedRequests()
{
    auto requestTasksToHandle = incomingQueue_->PopAll();
    for (auto &task : requestTasksToHandle) {
        if (task.doRequest.has_value() && task.doRequest->cancelledCallback) {
            task.doRequest->cancelledCallback(task.doRequest->transferId, task.doRequest->easyHandle);
        }
    }
}

void EpollMultiDriver::FlushCallback()
{
    RCP_LOGD("Cancel all requests started before");

    for (const auto &[easyHandle, transferRequest] : ongoingRequests_) {
        RCP_LOGD("Remove curl_easy_handle");

        curl_multi_remove_handle(multi_, easyHandle);
        StopReadWriteTimer(transferRequest);
        if (transferRequest->cancelledCallback) {
            transferRequest->cancelledCallback(transferRequest->transferId, easyHandle);
        }
    }

    ongoingRequests_.clear();
    knownTransfers_.clear();
    RCP_LOGD("All requests were cancelled");
}

void EpollMultiDriver::CancelCallback(const CancelRequestTask &cancellationRequest)
{
    auto transferRequest = SearchForRequestTask(cancellationRequest.transferId);
    if (transferRequest.use_count() == 0) {
        return;
    }

    RCP_LOGD("Transfer %{public}s, Remove easy handle", transferRequest->transferId.c_str());

    curl_multi_remove_handle(multi_, transferRequest->easyHandle);

    ongoingRequests_.erase(transferRequest->easyHandle);
    knownTransfers_.erase(transferRequest->transferId);

    StopReadWriteTimer(transferRequest);
    if (transferRequest->cancelledCallback) {
        transferRequest->cancelledCallback(transferRequest->transferId, transferRequest->easyHandle);
    }
}

void EpollMultiDriver::AbortCallback(const AbortRequestTask &abortRequest)
{
    auto transferRequest = SearchForRequestTask(abortRequest.transferId);
    if (transferRequest.use_count() == 0) {
        return;
    }

    RCP_LOGD("Transfer %{public}s, Remove easy handle", transferRequest->transferId.c_str());

    curl_multi_remove_handle(multi_, transferRequest->easyHandle);

    ongoingRequests_.erase(transferRequest->easyHandle);
    knownTransfers_.erase(transferRequest->transferId);

    StopReadWriteTimer(transferRequest);
    if (transferRequest->abortedCallback) {
        transferRequest->abortedCallback(transferRequest->transferId, transferRequest->easyHandle);
    }
}

std::shared_ptr<DoRequestTask> EpollMultiDriver::SearchForRequestTask(const TransferId &transferId)
{
    auto searchResult = knownTransfers_.find(transferId);
    if (searchResult == knownTransfers_.end()) {
        RCP_LOGD("Transfer %{public}s is not presented in ongoing requests set", transferId.c_str());
        return {};
    }

    return searchResult->second;
}

void EpollMultiDriver::StartRequestCallback(const DoRequestTask &transferRequest)
{
    if (transferRequest.errorResponse && transferRequest.errorResponse->errCode_ != 0) {
        if (transferRequest.errorCallback) {
            transferRequest.errorCallback(transferRequest.easyHandle);
            return;
        }
    }

    auto searchResult = ongoingRequests_.find(transferRequest.easyHandle);
    if (searchResult != ongoingRequests_.end()) {
        const auto ongoingRequest = searchResult->second;
        RCP_LOGE(
            "Transfer %{public}s is not started due to the same easy handle is still used by another transfer, "
            "transferId %{public}s",
            transferRequest.transferId.c_str(), ongoingRequest->transferId.c_str());
        return;
    }

    static auto closeSocketCallback = +[](void *user, curl_socket_t fd) -> int {
        DefaultNetworkListener::DeleteDefaultNetworkInfoByFd(fd);
        auto driver = static_cast<EpollMultiDriver *>(user);
        if (driver) {
            driver->poller_->UnregisterMe(fd);
        }
        if (CommonUtils::FdsanCloseWithTag(fd) < 0) {
            RCP_LOGE("Failed to close socket: %{public}d, errno: %{public}d", fd, errno);
        }
        return 0;
    };

    curl_easy_setopt(transferRequest.easyHandle, CURLOPT_CLOSESOCKETDATA, this);
    // https://curl.se/libcurl/c/CURLOPT_CLOSESOCKETFUNCTION.html
    // Pass a pointer to your callback function, which should match the prototype shown above.
    // This callback function gets called by libcurl instead of the close(3) or closesocket(3) call
    // when sockets are closed (not for any other file descriptors). This is pretty much the reverse to the
    // CURLOPT_OPENSOCKETFUNCTION option. Return 0 to signal success and 1 if there was an error.
    // The clientp pointer is set with CURLOPT_CLOSESOCKETDATA. item is the socket libcurl wants to be closed.
    curl_easy_setopt(transferRequest.easyHandle, CURLOPT_CLOSESOCKETFUNCTION, closeSocketCallback);

    if (!transferRequest.cookieRepoIdent.empty() && cookieMap_) {
        cookieMap_->ShareWithCookieRepo(transferRequest.easyHandle,
                                        transferRequest.cookieRepoIdent);
    }

    auto ret = curl_multi_add_handle(multi_, transferRequest.easyHandle);
    if (ret != CURLM_OK) {
        RCP_LOGE("Transfer %{public}s, curl_multi_add_handle err, ret = %{public}d %{public}s",
                 transferRequest.transferId.c_str(), ret, curl_multi_strerror(ret));

        if (transferRequest.doneCallback) {
            transferRequest.doneCallback(transferRequest.transferId, CURLE_FAILED_INIT, transferRequest.easyHandle, {});
        }

        return;
    }

    const char *url;
    curl_easy_getinfo(transferRequest.easyHandle, CURLINFO_EFFECTIVE_URL, &url);
    RCP_LOGD("Transfer %{public}s, Added easy handle", transferRequest.transferId.c_str());

    auto requestToStore = std::make_shared<DoRequestTask>(transferRequest);
    ongoingRequests_[requestToStore->easyHandle] = requestToStore;
    knownTransfers_[requestToStore->transferId] = requestToStore;

    if (requestToStore->startedCallback) {
        requestToStore->startedCallback(requestToStore->transferId, requestToStore->easyHandle);
    }

    if (requestToStore->timeoutCallback && requestToStore->response && requestToStore->response->timeoutTimer_ &&
        requestToStore->response->request_ && requestToStore->response->request_->IsValidTimeout()) {
        requestToStore->response->timeoutTimer_->RegisterForPolling(poller_);
        requestsWithTimer_.emplace(requestToStore->response->timeoutTimer_->underlying_, requestToStore);
        requestToStore->response->timeoutTimer_->SetTimeoutMs(
            requestToStore->response->request_->configuration_.transferConfiguration.timeout.inactivityMs.value());
    }
}

void EpollMultiDriver::ResumeRequestSending(const ResumeSendingRequestTask &toResume)
{
    auto transferRequest = SearchForRequestTask(toResume.transferId);
    if (transferRequest.use_count() == 0) {
        return;
    }

    RCP_LOGD("Transfer %{public}s, Resume sending", transferRequest->transferId.c_str());

    auto pauseState = GetPauseState(transferRequest->easyHandle);
    auto pauseMask = 0u;
    TransferPauseState newState;
    if (pauseState != nullptr) {
        if (pauseState->receivingPaused) {
            pauseMask |= CURLPAUSE_RECV;
            newState.receivingPaused = true;
        }
    }
    if (pauseMask > static_cast<unsigned int>(INT_MAX)) {
        RCP_LOGE("Transfer %{public}s, recv pauseMask exceeds int range", transferRequest->transferId.c_str());
        return;
    }
    SetPauseState(transferRequest->easyHandle, newState);
    toResume.resumedCallback(transferRequest->transferId, transferRequest->easyHandle);
    curl_easy_pause(transferRequest->easyHandle, static_cast<int>(pauseMask));
}

void EpollMultiDriver::ResumeRequestReceiving(const ResumeReceivingRequestTask &toResume)
{
    auto transferRequest = SearchForRequestTask(toResume.transferId);
    if (transferRequest.use_count() == 0) {
        return;
    }

    RCP_LOGD("Transfer %{public}s, Resume receiving", transferRequest->transferId.c_str());

    auto pauseState = GetPauseState(transferRequest->easyHandle);
    auto pauseMask = 0u;
    TransferPauseState newState;
    if (pauseState != nullptr && pauseState->sendingPaused) {
        pauseMask |= CURLPAUSE_SEND;
        newState.sendingPaused = true;
    }
    if (pauseMask > static_cast<unsigned int>(INT_MAX)) {
        RCP_LOGE("Transfer %{public}s, send pauseMask exceeds int range", transferRequest->transferId.c_str());
        return;
    }
    SetPauseState(transferRequest->easyHandle, newState);
    toResume.resumedCallback(transferRequest->transferId, transferRequest->easyHandle);
    curl_easy_pause(transferRequest->easyHandle, static_cast<int>(pauseMask));
}

void EpollMultiDriver::SetCookies(const SetCookiesTask &setCookies)
{
    const std::list<ResponseCookies> &responseCookies = setCookies.responseCookies;
    const std::string &identifier = setCookies.identifier.empty() ? "default" : setCookies.identifier;
    if (cookieMap_ && cookieMap_->SetCookies(identifier, responseCookies)) {
        setCookies.setCookiesCallback(NoErr);
    } else {
        setCookies.setCookiesCallback(Internal);
    }
}

void EpollMultiDriver::GetCookies(const GetCookiesTask &getCookies)
{
    std::list<ResponseCookies> respCookies;
    const std::string &identifier = getCookies.identifier.empty() ? "default" : getCookies.identifier;
    if (cookieMap_ && cookieMap_->GetCookies(identifier, respCookies)) {
        getCookies.getCookiesCallback(std::move(respCookies), NoErr);
    } else {
        getCookies.getCookiesCallback(std::move(respCookies), Internal);
    }
}

void EpollMultiDriver::IncomingRequestCallback()
{
    auto requestTasksToHandle = incomingQueue_->Flush();
    for (auto &task : requestTasksToHandle) {
        if (task.flushRequest.has_value()) {
            FlushCallback();
        } else if (task.abortRequest.has_value()) {
            AbortCallback(task.abortRequest.value());
        } else if (task.cancelRequest.has_value()) {
            CancelCallback(task.cancelRequest.value());
        } else if (task.resumeReceivingRequest.has_value()) {
            ResumeRequestReceiving(task.resumeReceivingRequest.value());
        } else if (task.resumeSendingRequest.has_value()) {
            ResumeRequestSending(task.resumeSendingRequest.value());
        } else if (task.doRequest.has_value()) {
            StartRequestCallback(task.doRequest.value());
        } else if (task.reCreateRequest.has_value()) {
            ReCreateCallback();
        } else if (task.setCookiesRequest.has_value()) {
            SetCookies(task.setCookiesRequest.value());
        } else if (task.getCookiesRequest.has_value()) {
            GetCookies(task.getCookiesRequest.value());
        }
    }
}

// Update the timer after curl_multi library does its thing. Curl will
// inform us through this callback what it wants the new timeout to be,
// after it does some work.
int EpollMultiDriver::MultiTimeoutCallback(long timeoutMs)
{
    if (timeoutMs > 0) {
        timeoutTimer_.SetTimeoutMs(timeoutMs);
    } else if (timeoutMs == 0) {
        // libcurl wants us to timeout now, however setting both fields of
        // new_value.it_value to zero disarms the timer. The closest we can
        // do is to schedule the timer to fire in 1 ns.
        timeoutTimer_.SetTimeoutNs(1);
    } else if (timeoutMs == -1) {
        // A timeout_ms value of -1 passed to this callback means you should delete the timer. All other values are
        timeoutTimer_.Stop();
    }

    return 0;
}

// Called by main loop when our timeout expires
void EpollMultiDriver::EpollTimerCallback()
{
    timeoutTimer_.ResetEvent();
    auto rc = curl_multi_socket_action(multi_, CURL_SOCKET_TIMEOUT, 0, &still_running);
    if (rc != CURLM_OK) {
        RCP_LOGE("curl_multi returned error = %{public}d", rc);
    } else {
        CheckMultiInfo();
    }
}

void EpollMultiDriver::CheckMultiInfo()
{
    CURLMsg *message;
    int pending;

    while ((message = curl_multi_info_read(multi_, &pending))) {
        switch (message->msg) {
            case CURLMSG_DONE: {
                auto easyHandle = message->easy_handle;
                curl_socket_t sockfd = 0;
                // https://curl.se/libcurl/c/CURLINFO_ACTIVESOCKET.html
                // Pass a pointer to a curl_socket_t to receive the most recently active socket used for the transfer
                // connection by this curl session. If the socket is no longer valid, CURL_SOCKET_BAD is returned.
                // When you are finished working with the socket, you must call curl_easy_cleanup
                // as usual on the easy handle and let libcurl close the socket and cleanup other
                // resources associated with the handle. This option returns the active socket only
                // after the transfer is complete, and is typically used in combination with CURLOPT_CONNECT_ONLY,
                // which skips the transfer phase.
                // CURLINFO_ACTIVESOCKET was added as a replacement for CURLINFO_LASTSOCKET since that one is not
                // working on all platforms.
                curl_easy_getinfo(easyHandle, CURLINFO_ACTIVESOCKET, &sockfd);
                curl_multi_remove_handle(multi_, easyHandle);

                auto action = poller_->GetLastEpollAction(static_cast<int>(sockfd));
                TransferDoneInfo info;
                info.sock = static_cast<int>(sockfd);
                info.lastEpollAction = action;

                auto it = ongoingRequests_.find(easyHandle);
                if (it == ongoingRequests_.end()) {
                    RCP_LOGE("Logic error. Unknown easyHandle");
                    return;
                }
                auto transferRequest = it->second;
                if (transferRequest->easyHandle != easyHandle) {
                    RCP_LOGE("Logic error. Unknown request was attached to multi");
                    return;
                }

                FreePauseState(easyHandle);
                ongoingRequests_.erase(easyHandle);
                knownTransfers_.erase(transferRequest->transferId);

                StopReadWriteTimer(transferRequest);
                if (transferRequest->doneCallback) {
                    transferRequest->doneCallback(transferRequest->transferId, message->data.result, easyHandle, info);
                }
                break;
            }
            default:
                RCP_LOGE("Unexpected CURLMSG default");
                break;
        }
    }
}

int EpollMultiDriver::MultiSocketCallback(curl_socket_t socket, int action, CurlSocketContext *socketContext)
{
    switch (action) {
        case CURL_POLL_IN:
        case CURL_POLL_OUT:
        case CURL_POLL_INOUT:
            if (!socketContext) {
                auto context = new CurlSocketContext(*poller_, socket, action);
                if (curl_multi_assign(multi_, socket, context) != CURLM_OK) {
                    delete context;
                }
            } else {
                socketContext->Reassign(socket, action);
            }
            break;
        case CURL_POLL_REMOVE:
            delete socketContext;
            break;
        default:
            RCP_LOGE("Unexpected socket action = %{public}d", action);
    }

    return 0;
}

static int CurlPollToEpoll(unsigned int action)
{
    int kind = ((action & CURL_POLL_IN) ? EPOLLIN : (EPOLLIN & ~EPOLLIN)) |
               ((action & CURL_POLL_OUT) ? EPOLLOUT : (EPOLLOUT & ~EPOLLOUT));
    return kind;
}

EpollMultiDriver::CurlSocketContext::CurlSocketContext(Synchronization::Epoller &poller, curl_socket_t sockDescriptor,
                                                       int action)
    : poller_(poller), sockDescriptor_(sockDescriptor)
{
    int kind = CurlPollToEpoll(action);
    poller_.RegisterMe(sockDescriptor_, kind);
}

void EpollMultiDriver::CurlSocketContext::Reassign(curl_socket_t sockDescriptor, int action)
{
    poller_.UnregisterMe(sockDescriptor_);
    sockDescriptor_ = sockDescriptor;
    int kind = CurlPollToEpoll(action);
    poller_.RegisterMe(sockDescriptor_, kind);
}

EpollMultiDriver::CurlSocketContext::~CurlSocketContext()
{
    poller_.UnregisterMe(sockDescriptor_);
}

// Called by main loop when we get action on a multi socket file descriptor
void EpollMultiDriver::EpollSocketCallback(int fd, uint32_t revents)
{
    uint32_t action = (revents & EPOLLOUT) ? CURL_CSELECT_OUT : 0;
    action |= CURL_CSELECT_IN;
    if (revents & EPOLLIN) {
        action |= CURL_CSELECT_OS_EPOLLIN;
    }
    if (revents & EPOLLOUT) {
        action |= CURL_CSELECT_OS_EPOLLOUT;
    }
    auto rc = curl_multi_socket_action(multi_, fd, static_cast<int>(action), &still_running);
    if (rc != CURLM_OK) {
        RCP_LOGE("curl_multi returned error = %{public}d", rc);
    } else {
        CheckMultiInfo();
    }

    if (still_running <= 0) {
        timeoutTimer_.Stop();
    }
}

void EpollMultiDriver::ReCreateCallback()
{
    RCP_LOGI("default network change clear dns cache");
    // tcp connection will be cleared via TCP_USER_TIMEOUT, so we only need clear dns cache here.
    // why not clear TCP connections but clear DNS cache?
    // 1 app maybe use set AppNet, this session does not bind to default network.
    // 2 Onestep login, definitely the app does not use default network.
    // 3 even if the app does not use default network, anyway netsysnative has dns cache,
    //   and the 1 and 2 situation does not happen frequently,
    //   so clearing curl DNS cache when default network changing does not bring negative effects.
    curl_multi_clear_dns_cache(multi_);
}
} // namespace OHOS::NetStackExt::Rcp
