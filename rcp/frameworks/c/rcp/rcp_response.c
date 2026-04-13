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

#include <stdlib.h>

#include "rcp.h"
#include "rcp_hash_map.h"
#include "rcp_inner_types.h"

const char *HMS_Rcp_GetResponseCookieAttrValue(Rcp_CookieAttributes *cookieAttributes, const char *name)
{
    if (cookieAttributes == NULL || cookieAttributes->fields == NULL || name == NULL) {
        return NULL;
    }
    return (char *)HMS_Rcp_GetMapEntry(cookieAttributes->fields, name);
}

Rcp_CookieAttributeEntry *HMS_Rcp_GetResponseCookieAttrEntries(Rcp_CookieAttributes *cookieAttributes)
{
    if (cookieAttributes == NULL || cookieAttributes->fields == NULL) {
        return NULL;
    }

    Rcp_MapIterator *ite = HMS_Rcp_CreateMapIterator(cookieAttributes->fields);
    if (ite == NULL) {
        return NULL;
    }

    Rcp_CookieAttributeEntry *entry = (Rcp_CookieAttributeEntry *)calloc(1, sizeof(Rcp_CookieAttributeEntry));
    if (entry == NULL) {
        HMS_Rcp_DestroyMapIterator(ite);
        return NULL;
    }
    Rcp_CookieAttributeEntry *head = entry;

    while (ite->currentEntry != NULL) {
        entry->key = ite->currentEntry->key;
        entry->value = (char *)ite->currentEntry->value;

        HMS_Rcp_MapIterateNext(ite);
        if (ite->currentEntry != NULL) {
            entry->next = (Rcp_CookieAttributeEntry *)calloc(1, sizeof(Rcp_CookieAttributeEntry));
            if (entry->next == NULL) {
                HMS_Rcp_DestroyResponseCookieAttrEntries(head);
                head = NULL;
                break;
            }
            entry = entry->next;
        }
    }
    HMS_Rcp_DestroyMapIterator(ite);
    return head;
}

void HMS_Rcp_DestroyResponseCookieAttrEntries(Rcp_CookieAttributeEntry *entries)
{
    Rcp_CookieAttributeEntry *next;
    while (entries != NULL) {
        next = entries->next;
        free(entries);
        entries = next;
    }
}
