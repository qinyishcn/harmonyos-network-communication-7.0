/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
