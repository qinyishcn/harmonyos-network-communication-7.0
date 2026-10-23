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

#include "cache.h"
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

void EAT_CacheCleanUpExcessEntry(EAT_Cache *cache)
{
    if (cache->size >= EAT_CACHE_MAX_SIZE) {
        EAT_LOG_WARN("cache exceeds preset limit count, element size %zu, current count %lu, expect not less than %d",
            cache->elementSize, cache->size, EAT_CACHE_MAX_SIZE);
    }
    while (cache->size >= EAT_CACHE_MAX_SIZE) {
        CacheEntry *entry = CacheEntryPop(&cache->head);
        if (entry != NULL) {
            free(entry);
        }
        --cache->size;
    }
}