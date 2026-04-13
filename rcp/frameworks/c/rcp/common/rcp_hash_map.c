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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "rcp_inner_types.h"
#include "rcp_log.h"
#include "rcp_hash_map.h"

#define RCP_HASH_FACTOR 31

static uint32_t HMS_Rcp_Hash(const char *key, uint32_t capacity)
{
    uint32_t hash = 0;
    for (uint32_t i = 0; i < strlen(key); i++) {
        hash = RCP_HASH_FACTOR * hash + key[i];
    }
    return hash % capacity;
}

Rcp_HashMap *HMS_Rcp_CreateMap(void)
{
    Rcp_HashMap *map = (Rcp_HashMap *)malloc(sizeof(Rcp_HashMap));
    if (map == NULL) {
        RCP_C_LOGE("failed to alloc memory for map");
        return NULL;
    }
    map->capacity = DEFAULT_MAP_CAPACITY;
    map->size = 0;
    map->entries = (Rcp_HashMapEntry **)calloc(map->capacity, sizeof(Rcp_HashMapEntry *));
    if (map->entries == NULL) {
        RCP_C_LOGE("failed to alloc memory for map entries");
        free(map);
        return NULL;
    }

    return map;
}

static uint32_t HMS_Rcp_RehashEntry(Rcp_HashMapEntry *currentPtr, uint32_t newCapacity, Rcp_HashMapEntry **newEntries)
{
    uint32_t size = 0;
    Rcp_HashMapEntry *nextPtr;
    do {
        nextPtr = currentPtr->next;
        uint32_t newHash = HMS_Rcp_Hash(currentPtr->key, newCapacity);
        if (newEntries[newHash] == NULL) {
            newEntries[newHash] = currentPtr;
            newEntries[newHash]->next = NULL;
            size++;
        } else {
            currentPtr->next = newEntries[newHash]->next;
            newEntries[newHash]->next = currentPtr;
        }
        currentPtr = nextPtr;
    } while (currentPtr != NULL);
    return size;
}

static bool RcpInvalidMap(Rcp_HashMap *map)
{
    return map == NULL || map->entries == NULL || map->capacity < DEFAULT_MAP_CAPACITY ||
           map->capacity > MAX_MAP_CAPACITY;
}

static uint32_t HMS_Rcp_ResizeMap(Rcp_HashMap *map)
{
    if (map->capacity >= MAX_MAP_CAPACITY) {
        RCP_C_LOGE("map capacity reaches max, skip resize");
        return RCP_CODE_INVALID_PARAM;
    }
    uint32_t newCapacity = map->capacity * 2;
    Rcp_HashMapEntry **newEntries = (Rcp_HashMapEntry **)calloc(newCapacity, sizeof(Rcp_HashMapEntry *));
    if (newEntries == NULL) {
        RCP_C_LOGE("failed to insert map: no memory for resize");
        return RCP_CODE_NO_MEMORY;
    }

    map->size = 0;
    for (uint32_t i = 0; i < map->capacity; i++) {
        if (map->entries[i] != NULL && map->entries[i]->key != NULL) {
            map->size += HMS_Rcp_RehashEntry(map->entries[i], newCapacity, newEntries);
        }
    }

    RCP_C_LOGI("success to resize map from %{public}u to %{public}u", map->capacity, newCapacity);
    free(map->entries);
    map->entries = newEntries;
    map->capacity = newCapacity;

    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_PutMapEntry(Rcp_HashMap *map, const char *key, void *value)
{
    if (RcpInvalidMap(map) || key == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }

    if (map->size >= map->capacity) {
        (void)HMS_Rcp_ResizeMap(map);
    }

    uint32_t idx = HMS_Rcp_Hash(key, map->capacity);
    // set first entry
    if (map->entries[idx] == NULL) {
        Rcp_HashMapEntry *entry = (Rcp_HashMapEntry *)malloc(sizeof(Rcp_HashMapEntry));
        if (entry == NULL) {
            RCP_C_LOGE("failed to alloc map entry");
            return RCP_CODE_NO_MEMORY;
        }
        entry->key = strdup(key);
        if (entry->key == NULL) {
            free(entry);
            return RCP_CODE_NO_MEMORY;
        }
        entry->value = value;
        entry->next = NULL;
        map->entries[idx] = entry;
        map->size++;
        return RCP_CODE_SUCCESS;
    }

    Rcp_HashMapEntry *ptr = map->entries[idx];
    while (ptr != NULL) {
        // replace exist entry
        if (strcmp(ptr->key, key) == 0) {
            ptr->value = value;
            return RCP_CODE_SUCCESS;
        }
        ptr = ptr->next;
    }

    // insert after first entry
    Rcp_HashMapEntry *entry = (Rcp_HashMapEntry *)malloc(sizeof(Rcp_HashMapEntry));
    if (entry == NULL) {
        return RCP_CODE_NO_MEMORY;
    }
    entry->value = value;
    entry->key = strdup(key);
    if (entry->key == NULL) {
        free(entry);
        return RCP_CODE_NO_MEMORY;
    }
    entry->next = map->entries[idx]->next;
    map->entries[idx]->next = entry;

    return RCP_CODE_SUCCESS;
}

void *HMS_Rcp_GetMapEntry(Rcp_HashMap *map, const char *key)
{
    if (RcpInvalidMap(map) || key == NULL) {
        return NULL;
    }

    uint32_t idx = HMS_Rcp_Hash(key, map->capacity);
    Rcp_HashMapEntry *entry = map->entries[idx];
    while (entry != NULL) {
        if (strcmp(entry->key, key) == 0) {
            return entry->value;
        }
        entry = entry->next;
    }
    return NULL;
}

uint32_t HMS_Rcp_DeleteMapEntry(Rcp_HashMap *map, const char *key)
{
    if (RcpInvalidMap(map) || key == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }

    uint32_t idx = HMS_Rcp_Hash(key, map->capacity);
    if (map->entries[idx] == NULL) {
        return RCP_CODE_SUCCESS;
    }

    if (strcmp(map->entries[idx]->key, key) == 0) {
        Rcp_HashMapEntry *entry = map->entries[idx];
        map->entries[idx] = map->entries[idx]->next;
        free(entry->key);
        free(entry);
        if (map->entries[idx] == NULL) {
            map->size--;
        }
        return RCP_CODE_SUCCESS;
    }

    Rcp_HashMapEntry *prev = map->entries[idx];
    Rcp_HashMapEntry *entry = map->entries[idx]->next;
    while (entry != NULL) {
        if (strcmp(entry->key, key) == 0) {
            prev->next = entry->next;
            free(entry->key);
            free(entry);
            return RCP_CODE_SUCCESS;
        }
        prev = entry;
        entry = entry->next;
    }
    return RCP_CODE_SUCCESS;
}

void HMS_Rcp_DestroyMapWithValue(Rcp_HashMap *map, HMS_Rcp_DestroyValueFunction destroyFunction)
{
    if (RcpInvalidMap(map)) {
        return;
    }
    Rcp_HashMapEntry *entry;
    Rcp_HashMapEntry *next;
    for (uint32_t i = 0; i < map->capacity; i++) {
        entry = map->entries[i];
        while (entry != NULL) {
            next = entry->next;
            entry->next = NULL;
            free(entry->key);
            entry->key = NULL;
            if (destroyFunction != NULL) {
                destroyFunction(entry->value);
                entry->value = NULL;
            }
            free(entry);
            map->entries[i] = NULL;
            entry = next;
        }
    }
    free(map->entries);
    map->entries = NULL;
    free(map);
}

void HMS_Rcp_DestroyMap(Rcp_HashMap *map)
{
    HMS_Rcp_DestroyMapWithValue(map, NULL);
}

Rcp_MapIterator *HMS_Rcp_CreateMapIterator(Rcp_HashMap *map)
{
    if (RcpInvalidMap(map)) {
        RCP_C_LOGE("create map iterator failed: invalid map");
        return NULL;
    }
    Rcp_MapIterator *iterator = (Rcp_MapIterator *)malloc(sizeof(Rcp_MapIterator));
    if (iterator == NULL) {
        RCP_C_LOGE("failed to alloc memory for map iterator");
        return NULL;
    }
    iterator->map = map;
    for (uint32_t i = 0; i < map->capacity; i++) {
        if (map->entries[i] != NULL) {
            iterator->currentIdx = i;
            iterator->currentEntry = map->entries[i];
            return iterator;
        }
    }
    RCP_C_LOGI("map is empty, skip create map iterator");
    free(iterator);
    return NULL;
}

void HMS_Rcp_MapIterateNext(Rcp_MapIterator *iterator)
{
    if (iterator == NULL || iterator->currentEntry == NULL || RcpInvalidMap(iterator->map) ||
        iterator->currentIdx >= iterator->map->capacity) {
        return;
    }

    if (iterator->currentEntry->next != NULL) {
        iterator->currentEntry = iterator->currentEntry->next;
        return;
    }

    for (uint32_t i = iterator->currentIdx + 1; i < iterator->map->capacity; i++) {
        if (iterator->map->entries[i] != NULL) {
            iterator->currentEntry = iterator->map->entries[i];
            iterator->currentIdx = i;
            return;
        }
    }

    iterator->currentEntry = NULL;
    iterator->currentIdx = iterator->map->capacity;
}

void HMS_Rcp_DestroyMapIterator(Rcp_MapIterator *iterator)
{
    free(iterator);
}