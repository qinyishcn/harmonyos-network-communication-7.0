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

#ifndef EAT_BIT_MAP_H
#define EAT_BIT_MAP_H

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BITS_SHIFT 6
#define BITS_MASK 0x3F
#define BIT_ONE 1ULL

typedef struct EAT_BitMap {
    uint64_t *words;
    size_t size;
} EAT_BitMap;

bool EAT_BitMapInitialize(EAT_BitMap *bitMap, size_t bitSize);

void EAT_BitMapFinalize(EAT_BitMap *bitMap);

static inline void EAT_BitMapSet(EAT_BitMap *bitMap, uint64_t value)
{
    if (value > bitMap->size) {
        return;
    }
    bitMap->words[value >> BITS_SHIFT] |= (BIT_ONE << (value & BITS_MASK));
}

static inline void EAT_BitMapClear(EAT_BitMap *bitMap, uint64_t value)
{
    if (value > bitMap->size) {
        return;
    }
    bitMap->words[value >> BITS_SHIFT] &= ~(BIT_ONE << (value & BITS_MASK));
}

static inline bool EAT_BitMapGet(const EAT_BitMap *bitMap, uint64_t value)
{
    if (value > bitMap->size) {
        return false;
    }
    return bitMap->words[value >> BITS_SHIFT] & (BIT_ONE << (value & BITS_MASK));
}

#ifdef __cplusplus
}
#endif

#endif
