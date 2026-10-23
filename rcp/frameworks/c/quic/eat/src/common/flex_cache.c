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

#include "flex_cache.h"
#include <stdlib.h>

static inline void FlexCacheEntryPush(EAT_FlexCache *cache, FlexCacheEntry *entry)
{
    if (cache == NULL || entry == NULL) {
        return;
    }

    ++cache->size;
    entry->listNode.next = cache->head.next;
    cache->head.next = &entry->listNode;
}

static inline FlexCacheEntry *FlexCacheEntryPop(EAT_FlexCache *cache)
{
    if (cache == NULL || cache->size == 0) {
        return NULL;
    }

    --cache->size;
    FlexCacheList *listNode = cache->head.next;
    cache->head.next = listNode->next;
    // here assign NULL to keep memory zero
    listNode->next = NULL;
    return EAT_CONTAINER_OF(listNode, FlexCacheEntry, listNode);
}

void EAT_FlexCacheInit(EAT_FlexCache *cache)
{
    if (cache == NULL) {
        return;
    }

    cache->head.next = NULL;
    cache->size = 0;
    cache->inUseSize = 0;
    cache->defaultEntrySize = sizeof(FlexCacheList);
}

void EAT_FlexCacheUninit(EAT_FlexCache *cache)
{
    if (cache == NULL) {
        return;
    }
    FlexCacheEntry *entry;
    while ((entry = FlexCacheEntryPop(cache)) != NULL) {
        free(entry);
    }
}

static inline FlexCacheEntry *EAT_FlexCacheAllocEntry(uint32_t size)
{
    FlexCacheEntry *entry = (FlexCacheEntry *)calloc(1, size);
    if (entry != NULL) {
        entry->elementSize = size;
    }
    return entry;
}

void *EAT_FlexCacheAlloc(EAT_FlexCache *cache, uint32_t requiredSize)
{
    if (cache == NULL) {
        return NULL;
    }

    FlexCacheEntry *entry = NULL;
    uint32_t entrySize = offsetof(FlexCacheEntry, buffer) + requiredSize;
    if (entrySize < sizeof(FlexCacheEntry)) {
        entrySize = sizeof(FlexCacheEntry);
    }
    if (cache->defaultEntrySize < entrySize) {
        cache->defaultEntrySize = EAT_Align32Pow2(entrySize);
        cache->clean = true;
        entry = EAT_FlexCacheAllocEntry(cache->defaultEntrySize);
    } else {
        while ((entry = FlexCacheEntryPop(cache)) != NULL) {
            if (entry->elementSize < requiredSize) {
                free(entry);
                entry = NULL;
            } else {
                break;
            }
        }
        if (entry == NULL) {
            entry = EAT_FlexCacheAllocEntry(cache->defaultEntrySize);
        }
    }

    if (entry == NULL) {
        return NULL;
    }

    ++cache->inUseSize;
    return entry->buffer;
}

void EAT_FlexCacheFree(EAT_FlexCache *cache, void *element)
{
    if (cache == NULL || element == NULL) {
        return;
    }

    FlexCacheEntry *entry = EAT_CONTAINER_OF(element, FlexCacheEntry, buffer);
    if (entry->elementSize != cache->defaultEntrySize) {
        free(entry);
    } else {
        FlexCacheEntryPush(cache, (FlexCacheEntry *)entry);
    }

    if (--cache->inUseSize == 0 && cache->size > EAT_FLEX_CACHE_MAX_SIZE) {
        while (cache->clean || cache->size > EAT_FLEX_CACHE_MAX_SIZE) {
            entry = FlexCacheEntryPop(cache);
            free(entry);
            if (cache->size == 0) {
                cache->clean = false;
            }
        }
    }
}