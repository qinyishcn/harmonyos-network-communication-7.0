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

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "rcp.h"
#include "rcp_hash_map.h"
#include "rcp_inner_types.h"
#include "rcp_log.h"

Rcp_Headers *HMS_Rcp_CreateHeaders(void)
{
    Rcp_Headers *headers = (Rcp_Headers *)malloc(sizeof(Rcp_Headers));
    if (headers == NULL) {
        RCP_C_LOGE("failed to alloc for headers");
        return NULL;
    }
    headers->fields = HMS_Rcp_CreateMap();
    if (headers->fields == NULL) {
        RCP_C_LOGE("failed to alloc memory for headerMap");
        free(headers);
        headers = NULL;
    }

    return headers;
}

static void HMS_Rcp_DestroyHeaderValue(void *value)
{
    Rcp_HeaderValue *headerValue = (Rcp_HeaderValue *)value;
    Rcp_HeaderValue *next;
    while (headerValue != NULL) {
        next = headerValue->next;
        free(headerValue->value);
        headerValue->value = NULL;
        free(headerValue);
        headerValue = next;
    }
}

void HMS_Rcp_DestroyHeaders(Rcp_Headers *headers)
{
    if (headers == NULL) {
        return;
    }
    if (headers->fields != NULL) {
        HMS_Rcp_DestroyMapWithValue(headers->fields, HMS_Rcp_DestroyHeaderValue);
        headers->fields = NULL;
    }
    free(headers);
}

static char *HMS_Rcp_ToLowerCase(const char *str)
{
    if (str == NULL) {
        return NULL;
    }
    char *lowerStr = strdup(str);
    if (lowerStr == NULL) {
        RCP_C_LOGE("failed to alloc memory for string");
        return NULL;
    }
    for (size_t i = 0; i < strlen(lowerStr); i++) {
        lowerStr[i] = (char)tolower((int)lowerStr[i]);
    }
    return lowerStr;
}

// copy both name and value
uint32_t HMS_Rcp_SetHeaderValue(Rcp_Headers *headers, const char *name, const char *value)
{
    if (headers == NULL || headers->fields == NULL || name == NULL || value == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }

    char *lowerName = HMS_Rcp_ToLowerCase(name);
    if (lowerName == NULL) {
        return RCP_CODE_NO_MEMORY;
    }
    Rcp_HeaderValue *existValue = (Rcp_HeaderValue *)HMS_Rcp_GetMapEntry(headers->fields, lowerName);
    Rcp_HeaderValue *previous = existValue;
    while (existValue != NULL) {
        if (strcmp(existValue->value, value) == 0) {
            free(lowerName);
            return RCP_CODE_SUCCESS;
        }
        previous = existValue;
        existValue = existValue->next;
    }

    Rcp_HeaderValue *headerValue = (Rcp_HeaderValue *)calloc(1, sizeof(Rcp_HeaderValue));
    if (headerValue == NULL) {
        RCP_C_LOGE("failed to alloc memory for header value");
        free(lowerName);
        return RCP_CODE_NO_MEMORY;
    }
    headerValue->value = strdup(value);
    if (headerValue->value == NULL) {
        free(headerValue);
        free(lowerName);
        return RCP_CODE_NO_MEMORY;
    }

    if (previous == NULL) {
        uint32_t res = HMS_Rcp_PutMapEntry(headers->fields, lowerName, headerValue);
        if (res != RCP_CODE_SUCCESS) {
            free(headerValue->value);
            free(headerValue);
        }
        free(lowerName);
        return res;
    }
    previous->next = headerValue;
    free(lowerName);
    return RCP_CODE_SUCCESS;
}

Rcp_HeaderValue *HMS_Rcp_GetHeaderValue(Rcp_Headers *headers, const char *name)
{
    if (headers == NULL || headers->fields == NULL || name == NULL) {
        return NULL;
    }
    char *lowerName = HMS_Rcp_ToLowerCase(name);
    if (lowerName == NULL) {
        return NULL;
    }
    Rcp_HeaderValue *value = (Rcp_HeaderValue *)HMS_Rcp_GetMapEntry(headers->fields, lowerName);
    free(lowerName);
    return value;
}

Rcp_HeaderEntry *HMS_Rcp_GetHeaderEntries(Rcp_Headers *headers)
{
    if (headers == NULL || headers->fields == NULL) {
        return NULL;
    }

    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(headers->fields);
    if (ite == NULL) {
        return NULL;
    }

    Rcp_HeaderEntry *entry = (Rcp_HeaderEntry *)calloc(1, sizeof(Rcp_HeaderEntry));
    if (entry == NULL) {
        HMS_Rcp_DestroyMapIterator(ite);
        return NULL;
    }
    Rcp_HeaderEntry *head = entry;

    while (ite->currentEntry != NULL) {
        entry->key = ite->currentEntry->key;
        entry->value = (Rcp_HeaderValue *)ite->currentEntry->value;

        HMS_Rcp_MapIterateNext(ite);
        if (ite->currentEntry != NULL) {
            entry->next = (Rcp_HeaderEntry *)calloc(1, sizeof(Rcp_HeaderEntry));
            if (entry->next == NULL) {
                HMS_Rcp_DestroyHeaderEntries(head);
                head = NULL;
                break;
            }
            entry = entry->next;
        }
    }
    HMS_Rcp_DestroyMapIterator(ite);
    return head;
}

void HMS_Rcp_DestroyHeaderEntries(Rcp_HeaderEntry *entry)
{
    Rcp_HeaderEntry *next;
    while (entry != NULL) {
        next = entry->next;
        free(entry);
        entry = next;
    }
}