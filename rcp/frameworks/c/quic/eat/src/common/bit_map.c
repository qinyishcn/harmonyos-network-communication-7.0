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

#include "bit_map.h"

#define EAT_BITMAP_ONE_WORD_BITS 64

bool EAT_BitMapInitialize(EAT_BitMap *bitMap, size_t bitSize)
{
    size_t wordCount = (bitSize + EAT_BITMAP_ONE_WORD_BITS - 1) / EAT_BITMAP_ONE_WORD_BITS;
    bitMap->words = calloc(wordCount, sizeof(uint64_t));
    if (bitMap->words == NULL) {
        return false;
    }
    bitMap->size = bitSize;
    return true;
}

void EAT_BitMapFinalize(EAT_BitMap *bitMap)
{
    if (bitMap->words == NULL) {
        return;
    }
    free(bitMap->words);
    bitMap->words = NULL;
    bitMap->size = 0;
}
