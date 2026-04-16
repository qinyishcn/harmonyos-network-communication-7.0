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

#ifndef REMOTE_COMMUNICATION_REQUEST_INFO_H
#define REMOTE_COMMUNICATION_REQUEST_INFO_H

#include <utility>
#include <optional>

#include "curl/curl.h"
#include "rcp/response.h"

#include "transfer_callbacks.h"

namespace OHOS::NetStackExt::Rcp {

class DoRequestTask {
public:
    DoRequestTask() = default;
    DoRequestTask(CURL *easyHandle, TransferStartedCallback startedCallback, TransferDoneCallback doneCallback,
                  TransferCanceledCallback cancelledCallback, TransferAbortedCallback abortedCallback,
                  TransferId transferId, TransferReadWriteTimeoutCallback timeoutCallback = nullptr,
                  std::shared_ptr<Response> response = nullptr, TransferErrorCallback errorCallback = nullptr,
                  std::shared_ptr<Response> errorResponse = nullptr,
                  std::string &&cookieRepoIdent = "")
        : transferId(std::move(transferId)),
          easyHandle(easyHandle),
          startedCallback(std::move(startedCallback)),
          doneCallback(std::move(doneCallback)),
          cancelledCallback(std::move(cancelledCallback)),
          abortedCallback(std::move(abortedCallback)),
          timeoutCallback(std::move(timeoutCallback)),
          response(std::move(response)),
          errorCallback(std::move(errorCallback)),
          errorResponse(std::move(errorResponse)),
          cookieRepoIdent(std::move(cookieRepoIdent))
    {
    }

    TransferId transferId;
    CURL *easyHandle = nullptr;
    TransferStartedCallback startedCallback = nullptr;
    TransferDoneCallback doneCallback = nullptr;
    TransferCanceledCallback cancelledCallback = nullptr;
    TransferAbortedCallback abortedCallback = nullptr;
    TransferReadWriteTimeoutCallback timeoutCallback = nullptr;
    std::shared_ptr<Response> response = nullptr;
    TransferErrorCallback errorCallback = nullptr;
    std::shared_ptr<Response> errorResponse = nullptr;
    std::string cookieRepoIdent;
};

class CancelRequestTask {
public:
    TransferId transferId;

    explicit CancelRequestTask(TransferId transferId) : transferId(std::move(transferId)) {}
};

class AbortRequestTask {
public:
    TransferId transferId;

    explicit AbortRequestTask(TransferId transferId) : transferId(std::move(transferId)) {}
};

class FlushRequestsTask {};
class ReCreateTask {};

class ResumeSendingRequestTask {
public:
    TransferId transferId;
    ResumedCallback resumedCallback;

    ResumeSendingRequestTask(TransferId transferId, ResumedCallback resumedCallback)
        : transferId(std::move(transferId)), resumedCallback(std::move(resumedCallback))
    {
    }
};

class ResumeReceivingRequestTask {
public:
    TransferId transferId;
    ResumedCallback resumedCallback;

    ResumeReceivingRequestTask(TransferId transferId, ResumedCallback resumedCallback)
        : transferId(std::move(transferId)), resumedCallback(std::move(resumedCallback))
    {
    }
};

class SetCookiesTask {
public:
    std::string identifier;
    std::list<ResponseCookies> responseCookies;
    SetCookiesCallback setCookiesCallback;

    SetCookiesTask(std::string &&identifier, std::list<ResponseCookies> &&responseCookies,
                   SetCookiesCallback &&setCookiesCallback)
        : identifier(std::move(identifier)), responseCookies(std::move(responseCookies)),
        setCookiesCallback(std::move(setCookiesCallback))
    {
    }
};

class GetCookiesTask {
public:
    std::string identifier;
    GetCookiesCallback getCookiesCallback;

    GetCookiesTask(std::string &&identifier, GetCookiesCallback &&getCookiesCallback)
        : identifier(std::move(identifier)), getCookiesCallback(std::move(getCookiesCallback))
    {
    }
};

class RequestTask {
public:
    std::optional<DoRequestTask> doRequest;
    std::optional<CancelRequestTask> cancelRequest;
    std::optional<AbortRequestTask> abortRequest;
    std::optional<FlushRequestsTask> flushRequest;
    std::optional<ResumeSendingRequestTask> resumeSendingRequest;
    std::optional<ResumeReceivingRequestTask> resumeReceivingRequest;
    std::optional<ReCreateTask> reCreateRequest;
    std::optional<SetCookiesTask> setCookiesRequest;
    std::optional<GetCookiesTask> getCookiesRequest;

    RequestTask() = delete;
    RequestTask(DoRequestTask request) : doRequest(request) {}                                       /* NOLINT */
    RequestTask(CancelRequestTask cancelRequest) : cancelRequest(cancelRequest) {}                   /* NOLINT */
    RequestTask(AbortRequestTask abortRequest) : abortRequest(abortRequest) {}                       /* NOLINT */
    RequestTask(FlushRequestsTask flushRequest) : flushRequest(flushRequest) {}                      /* NOLINT */
    RequestTask(ResumeSendingRequestTask resumeRequest) : resumeSendingRequest(resumeRequest) {}     /* NOLINT */
    RequestTask(ResumeReceivingRequestTask resumeRequest) : resumeReceivingRequest(resumeRequest) {} /* NOLINT */
    RequestTask(ReCreateTask reCreateRequest) : reCreateRequest(reCreateRequest) {}                  /* NOLINT */
    RequestTask(SetCookiesTask setCookiesRequest) : setCookiesRequest(setCookiesRequest) {}          /* NOLINT */
    RequestTask(GetCookiesTask GetCookiesRequest) : getCookiesRequest(GetCookiesRequest) {}          /* NOLINT */
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_REQUEST_INFO_H
