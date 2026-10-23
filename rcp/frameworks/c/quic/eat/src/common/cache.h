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

#ifndef EAT_CACHE_H
#define EAT_CACHE_H

#include <stdint.h>
#include <stdlib.h>
#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_CACHE_MAX_SIZE (32 * 1024)

typedef struct CacheEntry {
    struct CacheEntry *next;
} CacheEntry;

static inline void CacheEntryPush(CacheEntry *head, CacheEntry *element)
{
    if (head == NULL || element == NULL) {
        return;
    }

    element->next = head->next;
    head->next = element;
}

static inline CacheEntry *CacheEntryPop(CacheEntry *head)
{
    if (head == NULL) {
        return NULL;
    }
    CacheEntry *nextEntry = head->next;
    if (nextEntry != NULL) {
        head->next = nextEntry->next;
    }
    return nextEntry;
}

typedef struct EAT_Cache {
    CacheEntry head;
    uint64_t size;
    uint64_t inUseSize;
    size_t elementSize;
} EAT_Cache;

static inline void EAT_CacheInit(EAT_Cache *cache, size_t elementSize)
{
    if (cache == NULL) {
        return;
    }

    cache->elementSize = EAT_MAX(sizeof(CacheEntry), elementSize);
    cache->size = 0;
    cache->inUseSize = 0;
    cache->head.next = NULL;
}

static inline void EAT_CacheUninit(EAT_Cache *cache)
{
    if (cache == NULL) {
        return;
    }

    void *element = (void *)CacheEntryPop(&cache->head);
    while (element != NULL) {
        free(element);
        cache->size--;
        element = (void *)CacheEntryPop(&cache->head);
    }
}

static inline void *EAT_CacheAlloc(EAT_Cache *cache)
{
    if (cache == NULL) {
        return NULL;
    }

    void *element = (void *)CacheEntryPop(&cache->head);
    if (element == NULL) {
        element = malloc(cache->elementSize);
    } else if (cache->size > 0) {
        --cache->size;
    }

    if (element != NULL) {
        ++cache->inUseSize;
    }

    return element;
}

void EAT_CacheCleanUpExcessEntry(EAT_Cache *cache);

static inline void EAT_CacheFree(EAT_Cache *cache, void *entry)
{
    if (cache == NULL || entry == NULL) {
        return;
    }

    CacheEntryPush(&cache->head, (CacheEntry *)entry);
    cache->size++;

    if (--cache->inUseSize == 0) {
        EAT_CacheCleanUpExcessEntry(cache);
    }
}

#ifdef __cplusplus
}
#endif
#endif /* EAT_CACHE_H */
