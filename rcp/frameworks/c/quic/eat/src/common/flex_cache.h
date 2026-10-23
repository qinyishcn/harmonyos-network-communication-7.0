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

#ifndef EAT_FLEX_CACHE_H
#define EAT_FLEX_CACHE_H

#include <stdint.h>
#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_FLEX_CACHE_MAX_SIZE (1024)

typedef struct FlexCacheList {
    struct FlexCacheList *next;
} FlexCacheList;

typedef struct FlexCacheEntry {
    size_t elementSize;
    union {
        FlexCacheList listNode;
        uint8_t buffer[0];
    };
} FlexCacheEntry;

/**
 * Cache for growable memory, which only alloc the longest filled zero memory ever requested.
 * The buffer will keep zero if user filled before releasing.
 */
typedef struct EAT_FlexCache {
    FlexCacheList head;
    uint32_t size;
    uint32_t inUseSize;
    uint32_t defaultEntrySize;
    bool clean;
} EAT_FlexCache;

void EAT_FlexCacheInit(EAT_FlexCache *cache);
void EAT_FlexCacheUninit(EAT_FlexCache *cache);
void *EAT_FlexCacheAlloc(EAT_FlexCache *cache, uint32_t requiredSize);
void EAT_FlexCacheFree(EAT_FlexCache *cache, void *element);

typedef enum EAT_WorkerCacheType {
    EAT_CACHE_TYPE_NODE_ARRAY = 0,
    EAT_CACHE_TYPE_SUBMIT_ARRAY = 1,
    EAT_CACHE_TYPE_MAX = 2,
} EAT_WorkerCacheType;
#define EAT_CACHE_TYPE_MAX_COUNT ((uint32_t)EAT_CACHE_TYPE_MAX)

typedef struct EAT_FlexCachePool {
    EAT_FlexCache caches[EAT_CACHE_TYPE_MAX_COUNT];
} EAT_FlexCachePool;

static inline void EAT_FlexCachePoolInit(EAT_FlexCachePool *pool)
{
    for (uint32_t i = 0; i < EAT_CACHE_TYPE_MAX_COUNT; ++i) {
        EAT_FlexCacheInit(&pool->caches[i]);
    }
}
static inline void EAT_FlexCachePoolUninit(EAT_FlexCachePool *pool)
{
    for (uint32_t i = 0; i < EAT_CACHE_TYPE_MAX_COUNT; ++i) {
        EAT_FlexCacheUninit(&pool->caches[i]);
    }
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_FLEX_CACHE_H
