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

#include <cstring>
#include "securec.h"

#include "rcp/response.h"
#include "rcp_log.h"
#include "rcp_hash_map.h"
#include "rcp_inner_types.h"
#include "rcp_http_configuration.h"
#include "rcp_http_response.h"

using namespace OHOS::NetStackExt::Rcp;

namespace OHOS::NetStackExt::RcpC {
static Rcp_DebugInfo *RcpToCDebugInfo(const std::vector<DebugInfo> &debugInfos)
{
    Rcp_DebugInfo *head = nullptr;
    Rcp_DebugInfo *current;
    for (const auto &element : debugInfos) {
        auto *ptr = static_cast<Rcp_DebugInfo *>(malloc(sizeof(Rcp_DebugInfo)));
        if (ptr == nullptr) {
            RCP_C_LOGE("failed to alloc memory for Rcp_DebugInfo");
            return head;
        }
        ptr->type = (Rcp_DebugEvent)element.type;
        ptr->data.length = element.data.size();
        ptr->data.buffer = static_cast<const char *>(malloc(ptr->data.length + 1));
        if (ptr->data.buffer == nullptr) {
            free(ptr);
            return head;
        }
        if (memcpy_s(const_cast<char *>(ptr->data.buffer), ptr->data.length + 1,
                      element.data.c_str(), ptr->data.length + 1) != EOK) {
            free(const_cast<char *>(ptr->data.buffer));
            free(ptr);
            return head;
        }
        ptr->next = nullptr;
        if (head == nullptr) {
            head = ptr;
            current = head;
        } else {
            current->next = ptr;
            current = current->next;
        }
    }
    return head;
}

static Rcp_TimeInfo *RcpToCTimeInfo(const std::optional<TimeInfo> &timeInfo)
{
    if (!timeInfo.has_value()) {
        return nullptr;
    }
    auto info = static_cast<Rcp_TimeInfo *>(malloc(sizeof(Rcp_TimeInfo)));
    if (info == nullptr) {
        return nullptr;
    }
    const TimeInfo t = timeInfo.value();

    info->totalTime = t.totalTime;
    info->nameLookUpTime = t.nameLookUpTime;
    info->connectTime = t.connectTime;
    info->preTransferTime = t.preTransferTime;
    info->fileTime = t.fileTime;
    info->startTransferTime = t.startTransferTime;
    info->redirectTime = t.redirectTime;
    info->tlsHandshakeTime = t.tlsHandshakeTime;
    return info;
}

static Rcp_CookieAttributes *RcpToCCookieAttributes(
    const std::unordered_map<std::string, std::string> &cookieAttributes)
{
    auto attr = static_cast<Rcp_CookieAttributes *>(malloc(sizeof(Rcp_CookieAttributes)));
    if (attr == nullptr) {
        RCP_C_LOGE("failed to alloc memory for Rcp_CookieAttributes");
        return nullptr;
    }
    attr->fields = HMS_Rcp_CreateMap();
    if (attr->fields == nullptr) {
        RCP_C_LOGE("failed to create map for Rcp_CookieAttributes");
        free(attr);
        return nullptr;
    }
    for (const auto &it : cookieAttributes) {
        char *exists = static_cast<char *>(HMS_Rcp_GetMapEntry(attr->fields, it.first.c_str()));
        if (exists != nullptr) {
            free(exists);
        }
        char *value = strdup(it.second.c_str());
        if (value == NULL) {
            break;
        }
        if (HMS_Rcp_PutMapEntry(attr->fields, it.first.c_str(), static_cast<void *>(value)) != RCP_CODE_SUCCESS) {
            free(value);
            break;
        }
    }
    return attr;
}

static void RcpDestroyCookieAttributes(Rcp_CookieAttributes *attr)
{
    if (attr == nullptr) {
        return;
    }
    if (attr->fields != nullptr) {
        HMS_Rcp_DestroyMapWithValue(attr->fields, free);
        attr->fields = nullptr;
    }
    free(attr);
}

static char *RcpCopyString(const std::string &strValue)
{
    if (strValue.empty()) {
        return nullptr;
    }
    char *value = strdup(strValue.c_str());
    if (value == nullptr) {
        RCP_C_LOGE("failed to alloc memory for strValue %s", strValue.c_str());
    }
    return value;
}

static void RcpFreeString(char *value)
{
    if (value) {
        free(value);
    }
}

static void RcpDestroyDebugInfo(Rcp_DebugInfo *debugInfo)
{
    Rcp_DebugInfo *current = debugInfo;
    while (current != nullptr) {
        auto next = current->next;
        if (current->data.buffer != nullptr) {
            free(const_cast<char *>(current->data.buffer));
            current->data.buffer = nullptr;
        }
        free(current);
        current = next;
    }
}

static void RcpDestroyResponseCookie(Rcp_ResponseCookies *cookie)
{
    RcpDestroyCookieAttributes(cookie->cookieAttributes);
    cookie->cookieAttributes = nullptr;
    RcpFreeString(cookie->name);
    cookie->name = nullptr;
    RcpFreeString(cookie->value);
    cookie->value = nullptr;
    RcpFreeString(cookie->domain);
    cookie->domain = nullptr;
    RcpFreeString(cookie->path);
    cookie->path = nullptr;
    RcpFreeString(cookie->expires);
    cookie->expires = nullptr;
    RcpFreeString(cookie->sameSite);
    cookie->sameSite = nullptr;
    RcpFreeString(cookie->originString);
    cookie->originString = nullptr;
    free(cookie);
}

static void RcpDestroyResponseCookies(Rcp_ResponseCookies *cookies)
{
    Rcp_ResponseCookies *current = cookies;
    while (current != nullptr) {
        auto next = current->next;
        current->next = nullptr;
        RcpDestroyResponseCookie(current);
        current = next;
    }
}

static Rcp_ResponseCookies *RcpToCResponseCookies(const std::list<ResponseCookies> &cookies)
{
    Rcp_ResponseCookies *head = nullptr;
    Rcp_ResponseCookies *current = nullptr;
    for (const auto &cookie : cookies) {
        if (cookie.name.empty()) {
            continue;
        }
        auto ptr = static_cast<Rcp_ResponseCookies *>(calloc(1, sizeof(Rcp_ResponseCookies)));
        if (ptr == nullptr) {
            RCP_C_LOGE("failed to alloc memory for Rcp_ResponseCookies");
            RcpDestroyResponseCookies(head);
            head = nullptr;
            break;
        }

        ptr->name = RcpCopyString(cookie.name);
        if (ptr->name == nullptr) {
            free(ptr);
            RcpDestroyResponseCookies(head);
            return nullptr;
        }
        ptr->value = RcpCopyString(cookie.value);
        ptr->domain = RcpCopyString(cookie.domain);
        ptr->path = RcpCopyString(cookie.path);
        ptr->expires = RcpCopyString(cookie.expires);
        if (cookie.maxAge.has_value()) {
            ptr->maxAge = *cookie.maxAge;
        }
        if (cookie.secure.has_value()) {
            ptr->secure = *cookie.secure;
        }
        if (cookie.httpOnly.has_value()) {
            ptr->httpOnly = *cookie.httpOnly;
        }
        ptr->sameSite = RcpCopyString(cookie.sameSite);
        ptr->rawSize = cookie.rawSize;
        ptr->originString = RcpCopyString(cookie.originString);
        ptr->cookieAttributes = RcpToCCookieAttributes(cookie.cookieAttributes);
        if (ptr->cookieAttributes == nullptr) {
            ptr->cookieAttributes = RcpToCCookieAttributes({});
        }

        if (head == nullptr) {
            head = ptr;
            current = head;
        } else {
            current->next = ptr;
            current = current->next;
        }
    }
    return head;
}

static void RcpDestroyResponse(Rcp_Response *response)
{
    if (response == nullptr) {
        return;
    }
    delete response->responseCallback;
    response->responseCallback = nullptr;
    if (response->effectiveUrl != nullptr) {
        free(response->effectiveUrl);
        response->effectiveUrl = nullptr;
    }

    HMS_Rcp_DestroyHeaders(response->headers);
    response->headers = nullptr;
    RcpDestroyDebugInfo(response->debugInfo);
    response->debugInfo = nullptr;
    if (response->timeInfo != nullptr) {
        free(response->timeInfo);
        response->timeInfo = nullptr;
    }
    RcpDestroyResponseCookies(response->cookies);
    response->cookies = nullptr;

    // dereference cpp response
    if (response->responsePrivate != nullptr) {
        auto httpResponse = static_cast<Rcp_HttpResponse *>(response->responsePrivate);
        httpResponse->cppResponse = nullptr;
        delete (httpResponse);
        response->responsePrivate = nullptr;
    }

    free(response);
}

Rcp_Response *RcpToCResponse(const std::shared_ptr<Response> &response, const Rcp_Request *cRequest,
                             Rcp_ResponseCallback callback, void *usrCtx)
{
    if (response == nullptr) {
        return nullptr;
    }
    auto rsp = static_cast<Rcp_Response *>(calloc(1, sizeof(Rcp_Response)));
    if (rsp == nullptr) {
        RCP_C_LOGE("failed to alloc memory for rcp response");
        return nullptr;
    }
    auto httpResponse = new Rcp_HttpResponse();
    rsp->request = cRequest;
    // free all strdup things when destroy response
    rsp->effectiveUrl = strdup(response->GetEffectiveUrl().c_str());
    if (rsp->effectiveUrl == nullptr) {
        RCP_C_LOGI("failed to alloc memory for effectiveUrl");
    }
    rsp->statusCode = (Rcp_StatusCode)response->GetStatusCode();
    rsp->headers = RcpToCHeaders(response->GetHeaders());
    // reuse buffer in cpp response, release cpp response when destroy c response
    rsp->body.buffer = response->GetBody().data.data();
    rsp->body.length = response->GetBody().data.size();
    rsp->debugInfo = RcpToCDebugInfo(response->GetDebugInfo());
    rsp->timeInfo = RcpToCTimeInfo(response->GetTimeInfo());
    rsp->cookies = RcpToCResponseCookies(response->GetCookie());
    Rcp_ResponseCallbackObject *responseCallback = new Rcp_ResponseCallbackObject;
    responseCallback->callback = callback;
    responseCallback->usrCtx = usrCtx;
    rsp->responseCallback = responseCallback;
    rsp->destroyResponse = RcpDestroyResponse;

    httpResponse->cppResponse = response;
    rsp->responsePrivate = static_cast<void *>(httpResponse);
    return rsp;
}
} // namespace OHOS::NetStackExt::RcpC