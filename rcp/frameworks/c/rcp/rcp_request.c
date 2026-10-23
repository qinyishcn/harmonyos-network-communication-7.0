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

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "rcp.h"
#include "rcp_hash_map.h"
#include "rcp_inner_types.h"
#include "rcp_log.h"
#include "securec.h"

static volatile atomic_ulong g_Rcp_atomicRequestId;

static uint64_t HMS_Rcp_GenerateRequestId()
{
    return atomic_fetch_add(&g_Rcp_atomicRequestId, 1);
}

Rcp_Request *HMS_Rcp_CreateRequest(const char *url)
{
    if (url == NULL) {
        RCP_C_LOGE("create request failed: invalid url");
        return NULL;
    }
    Rcp_Request *request = (Rcp_Request *)calloc(1, sizeof(Rcp_Request));
    if (request == NULL) {
        RCP_C_LOGE("failed to alloc memory for request");
        return NULL;
    }
    request->requestPrivate = (void *)calloc(1, sizeof(Rcp_RequestPrivate));
    if (request->requestPrivate == NULL) {
        free(request);
        return NULL;
    }

    request->url = strdup(url);
    if (request->url == NULL) {
        free(request->requestPrivate);
        free(request);
        return NULL;
    }
    request->method = RCP_METHOD_GET;
    if (sprintf_s(request->id, RCP_MAX_REQUEST_ID_LEN, "%lu", HMS_Rcp_GenerateRequestId()) < 0) {
        RCP_C_LOGE("failed to assign request id");
        free(request->requestPrivate);
        free(request->url);
        free(request);
        return NULL;
    }
    RCP_C_LOGD("create reqeust %{public}s", request->id);

    return request;
}

void HMS_Rcp_DestroyRequest(Rcp_Request *request)
{
    if (request == NULL) {
        return;
    }
    RCP_C_LOGD("destroy request %{public}s", request->id);
    if (request->url != NULL) {
        free(request->url);
        request->url = NULL;
    }
    if (request->requestPrivate != NULL) {
        free(request->requestPrivate);
        request->requestPrivate = NULL;
    }
    free(request);
}

Rcp_RequestCookies *HMS_Rcp_CreateRequestCookies(void)
{
    Rcp_RequestCookies *cookies = (Rcp_RequestCookies *)malloc(sizeof(Rcp_RequestCookies));
    if (cookies == NULL) {
        RCP_C_LOGE("failed to alloc memory for cookies");
        return NULL;
    }
    cookies->fields = HMS_Rcp_CreateMap();
    if (cookies->fields == NULL) {
        RCP_C_LOGE("failed to alloc memory for cookiesMap");
        free(cookies);
        return NULL;
    }
    return cookies;
}

void HMS_Rcp_DestroyRequestCookies(Rcp_RequestCookies *cookies)
{
    if (cookies == NULL) {
        return;
    }
    if (cookies->fields != NULL) {
        HMS_Rcp_DestroyMapWithValue(cookies->fields, free);
        cookies->fields = NULL;
    }
    free(cookies);
}

uint32_t HMS_Rcp_SetRequestCookieValue(Rcp_RequestCookies *cookies, const char *name, const char *value)
{
    if (cookies == NULL || cookies->fields == NULL || name == NULL || value == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    char *exists = (char *)HMS_Rcp_GetMapEntry(cookies->fields, name);
    // be careful to overwrite directly
    if (exists != NULL) {
        free(exists);
    }
    char *copyValue = strdup(value);
    if (copyValue == NULL) {
        return RCP_CODE_NO_MEMORY;
    }
    uint32_t res = HMS_Rcp_PutMapEntry(cookies->fields, name, (void *)copyValue);
    if (res != RCP_CODE_SUCCESS) {
        free(copyValue);
    }
    return res;
}

char *HMS_Rcp_GetRequestCookieValue(Rcp_RequestCookies *cookies, const char *name)
{
    if (cookies == NULL || cookies->fields == NULL || name == NULL) {
        return NULL;
    }
    return (char *)HMS_Rcp_GetMapEntry(cookies->fields, name);
}

Rcp_RequestCookieEntry *HMS_Rcp_GetRequestCookieEntries(Rcp_RequestCookies *cookies)
{
    if (cookies == NULL || cookies->fields == NULL) {
        return NULL;
    }

    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(cookies->fields);
    if (ite == NULL) {
        return NULL;
    }

    Rcp_RequestCookieEntry *entry = (Rcp_RequestCookieEntry *)calloc(1, sizeof(Rcp_RequestCookieEntry));
    if (entry == NULL) {
        HMS_Rcp_DestroyMapIterator(ite);
        return NULL;
    }
    Rcp_RequestCookieEntry *head = entry;

    while (ite->currentEntry != NULL) {
        entry->key = ite->currentEntry->key;
        entry->value = ite->currentEntry->value;

        HMS_Rcp_MapIterateNext(ite);
        if (ite->currentEntry != NULL) {
            entry->next = (Rcp_RequestCookieEntry *)calloc(1, sizeof(Rcp_RequestCookieEntry));
            if (entry->next == NULL) {
                break;
            }
            entry = entry->next;
        }
    }
    HMS_Rcp_DestroyMapIterator(ite);
    return head;
}

void HMS_Rcp_DestroyRequestCookieEntries(Rcp_RequestCookieEntry *entry)
{
    Rcp_RequestCookieEntry *next;
    while (entry != NULL) {
        next = entry->next;
        free(entry);
        entry = next;
    }
}

static void __attribute__((constructor)) HMS_Rcp_RequestConstructor(void)
{
    atomic_init(&g_Rcp_atomicRequestId, 0);
}

uint32_t HMS_Rcp_SetRequestOnBinaryDataRecvCallback(Rcp_Request *request,
                                                    Rcp_OnBinaryReceiveCallback onBinaryReceiveCallback)
{
    if (request == NULL || request->requestPrivate == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    Rcp_RequestPrivate *requestPrivate = (Rcp_RequestPrivate *)request->requestPrivate;
    if (onBinaryReceiveCallback.callback != NULL) {
        requestPrivate->onBinaryReceiveCallback.callback = onBinaryReceiveCallback.callback;
        requestPrivate->onBinaryReceiveCallback.usrObject = onBinaryReceiveCallback.usrObject;
    }
    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_SetRequestOnStatusCodeReceiveCallback(Rcp_Request *request,
                                                       Rcp_OnStatusCodeReceiveCallback onStatusCodeReceiveCallback)
{
    if (request == NULL || request->requestPrivate == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    Rcp_RequestPrivate *requestPrivate = (Rcp_RequestPrivate *)request->requestPrivate;
    if (onStatusCodeReceiveCallback.callback != NULL) {
        requestPrivate->onStatusCodeReceiveCallback.callback = onStatusCodeReceiveCallback.callback;
        requestPrivate->onStatusCodeReceiveCallback.usrObject = onStatusCodeReceiveCallback.usrObject;
    }
    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_SetRequestConnectOnly(Rcp_Request *request, bool connectOnly)
{
    if (request == NULL || request->requestPrivate == NULL) {
        return RCP_CODE_PARAM_ERR;
    }
    Rcp_RequestPrivate *requestPrivate = (Rcp_RequestPrivate *)request->requestPrivate;
    requestPrivate->connectOnly = connectOnly;
    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_SetRequestGetDataCallback(Rcp_Request *request, Rcp_OnGetDataCallback getDataCallback)
{
    if (request == NULL || request->requestPrivate == NULL) {
        return RCP_CODE_PARAM_ERR;
    }

    if (getDataCallback.callback != NULL) {
        Rcp_RequestPrivate *requestPrivate = (Rcp_RequestPrivate *)request->requestPrivate;
        requestPrivate->getDataCallback.callback = getDataCallback.callback;
        requestPrivate->getDataCallback.userObject = getDataCallback.userObject;
    }
    return RCP_CODE_SUCCESS;
}