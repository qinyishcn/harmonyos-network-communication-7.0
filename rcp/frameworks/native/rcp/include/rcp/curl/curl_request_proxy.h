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

#ifndef REMOTE_COMMUNICATION_CURL_REQUEST_PROXY_H
#define REMOTE_COMMUNICATION_CURL_REQUEST_PROXY_H

#include <atomic>
#include <condition_variable>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_set>

#include "curl/curl.h"

#include "rcp/connection_configuration.h"
#include "rcp/curl/epoll_request_handler.h"
#include "rcp/request_proxy.h"
#include "transfer_callbacks.h"

namespace OHOS::NetStackExt::Rcp {
class CurlRequestParser;
class CurlResponseParser;

class CurlRequestProxy : public RequestProxy, public std::enable_shared_from_this<CurlRequestProxy> {
public:
    explicit CurlRequestProxy(const CallbackRunner &runner, const std::shared_ptr<CurlRequestParser> &requestParser,
                              const std::shared_ptr<CurlResponseParser> &responseParser,
                              const ConnectionConfiguration &connectionConfig);
    CurlRequestProxy() = delete;
    ~CurlRequestProxy() override;

    void RunRequest(const std::shared_ptr<Request> &request, const ResponseCallback &responseCallback) override;
    std::shared_ptr<Response> SyncRunRequest(const std::shared_ptr<Request> &request, uint32_t &errCode) override;
    std::shared_ptr<Response> SyncRunRequest(const std::shared_ptr<Request> &request, uint32_t &errCode,
                                             std::optional<ExtendResponseInfo> &info) override;
    void Cancel(const std::shared_ptr<Request> &request) override;
    void Cancel(const std::list<std::shared_ptr<Request>> &requests) override;
    void Cancel() override;
    void Close() override;
    void ReCreate() override;
    void SetAsyncRunnerFlag() override;
    void SetCookies(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                    SetCookiesCallback &&setCookiesCallback) override;
    void GetCookies(std::string &&identifier, GetCookiesCallback &&getCookiesCallback) override;

private:
    [[nodiscard]] static TransferStartedCallback MakeStartedCallback(const std::shared_ptr<Response> &resp);
    [[nodiscard]] static CURLcode SetOptions(CURL *curl, const std::shared_ptr<Response> &resp);
    [[nodiscard]] static int OnDebug(CURL *handle, curl_infotype type, char *data, size_t size, void *userdata);
    [[nodiscard]] static int OnProgress(void *userdata, curl_off_t downloadTotal, curl_off_t downloadNow,
                                        curl_off_t uploadTotal, curl_off_t uploadNow);
    [[nodiscard]] static size_t OnDataReceive(const void *data, size_t size, size_t memBytes, void *userdata);
    [[nodiscard]] static size_t OnHeaderReceive(const void *data, size_t size, size_t memBytes, void *userdata);
    [[nodiscard]] static std::function<void()> MakeJsSafeCallback(const std::shared_ptr<Response> &response);
    static void HandleCurlMsg(CURLcode resultCode, CURL *handle, const std::shared_ptr<Response> &resp,
                              const std::shared_ptr<ResponseParser> &responseParser);
    static void ProcessHeaderOut(Response *resp, const char *data, size_t size, bool outgoingHeader);
    static void TimeInfoCallback(const std::shared_ptr<Response> &response);
    static void RegisterNetworkListenerOnce();

    void SetDefaultSessionFlag() override;

    [[nodiscard]] TransferDoneCallback MakeDoneCallback(const std::shared_ptr<Response> &response);
    [[nodiscard]] TransferCanceledCallback MakeCanceledCallback(const std::shared_ptr<Response> &response);
    [[nodiscard]] TransferAbortedCallback MakeAbortedCallback(const std::shared_ptr<Response> &response);
    [[nodiscard]] TransferReadWriteTimeoutCallback MakeTimeoutCallback(const std::shared_ptr<Response> &response);
    [[nodiscard]] TransferErrorCallback MakeErrorCallback(const std::shared_ptr<Response> &response);
    [[nodiscard]] CURL *GetCurlPointer(const std::shared_ptr<Response> &resp);
    [[nodiscard]] CURL *GetCurlPointer(const std::shared_ptr<Response> &response, uint32_t &errCode);
    [[nodiscard]] std::shared_ptr<EpollRequestHandler> LoadHandler();

    CallbackRunner runner_;
    std::shared_ptr<EpollRequestHandler> epollHandler_;
    std::atomic_bool asyncRunner_ = false;
    std::atomic_bool isDefaultSession_ = false;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_CURL_REQUEST_PROXY_H
