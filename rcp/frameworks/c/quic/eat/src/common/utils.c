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

#include "utils.h"

#include <string.h>
#include <malloc.h>
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

void *EAT_ALLOC(size_t size, EAT_MemoryTag tag)
{
    if (tag >= EAT_MEM_TAG_MAX) {
        EAT_LOG_WARN("allocate with invalid tag");
        return NULL;
    }
    return malloc(size);
}

void *EAT_ALLOC_WITH_ZERO(size_t size, EAT_MemoryTag tag)
{
    if (tag >= EAT_MEM_TAG_MAX) {
        EAT_LOG_WARN("zero memory allocate with invalid tag");
        return NULL;
    }
    return calloc(size, 1);
}

void EAT_FREE(void *ptr, EAT_MemoryTag tag)
{
    if (tag >= EAT_MEM_TAG_MAX) {
        EAT_LOG_WARN("free with invalid tag");
    }
    free(ptr);
}

const void *EAT_LowerBound(
    const void *key, const void *base, size_t count, size_t size, int (*compare)(const void *, const void *))
{
    if (count == 0 || size == 0) {
        return NULL;
    }
    size_t lo = 0;
    size_t hi = count - 1;
    while (lo < hi) {
        size_t mid = (lo + hi) >> 1;
        if (compare(key, base + mid * size) > 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (compare(key, base + lo * size) > 0) {
        return NULL;
    } else {
        return base + lo * size;
    }
}

int EAT_CompareU32(const void *a, const void *b)
{
    if (*(uint32_t *)a < *(uint32_t *)b) {
        return -1;
    } else if (*(uint32_t *)a > *(uint32_t *)b) {
        return 1;
    } else {
        return 0;
    }
}

uint32_t EAT_GetNextPrimeU32(uint32_t val)
{
    static const uint32_t EAT_PRIME_TABLE_U32[] = {2U, 3U, 5U, 7U, 11U, 13U, 17U, 23U, 29U, 37U, 47U, 59U, 73U, 97U,
        127U, 151U, 197U, 251U, 313U, 397U, 499U, 631U, 797U, 1009U, 1259U, 1597U, 2011U, 2539U, 3203U, 4027U, 5087U,
        6421U, 8089U, 10193U, 12853U, 16193U, 20399U, 25717U, 32401U, 40823U, 51437U, 64811U, 81649U, 102877U, 129607U,
        163307U, 205759U, 259229U, 326617U, 411527U, 518509U, 653267U, 823117U, 1037059U, 1306601U, 1646237U, 2074129U,
        2613229U, 3292489U, 4148279U, 5226491U, 6584983U, 8296553U, 10453007U, 13169977U, 16593127U, 20906033U,
        26339969U, 33186281U, 41812097U, 52679969U, 66372617U, 83624237U, 105359939U, 132745199U, 167248483U,
        210719881U, 265490441U, 334496971U, 421439783U, 530980861U, 668993977U, 842879579U, 1061961721U, 1337987929U,
        1685759167U, 2123923447U, 2675975881U, 3371518343U, 4247846927U};

    const void *lowerBound = EAT_LowerBound(
        &val, EAT_PRIME_TABLE_U32, sizeof(EAT_PRIME_TABLE_U32) / sizeof(uint32_t), sizeof(uint32_t), EAT_CompareU32);
    return lowerBound == NULL ? 0 : *(uint32_t *)lowerBound;
}