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

#ifndef EAT_HASH_MAP_H
#define EAT_HASH_MAP_H

#include <malloc.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include "log.h"
#include "hlist.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_HASH_MAP_BUCKET_SIZE 16
#define EAT_HASH_MAP_BUCKET_MASK (EAT_HASH_MAP_BUCKET_SIZE - 1)
#define EAT_HASH_MAP_BUCKET_OFFSET 4
#define EAT_HASH_MAP_BUCKET_INDEX_BIT_WIDTH 32
#define EAT_HASH_MAP_CONTROL_INDEX_BIT_WIDTH 7
#define EAT_HASH_MAP_HASH_CODE_BIT_WIDTH (EAT_HASH_MAP_BUCKET_INDEX_BIT_WIDTH + EAT_HASH_MAP_CONTROL_INDEX_BIT_WIDTH)
#define EAT_HASH_MAP_CTL_EMPTY_FLAG 0x80
#define EAT_HASH_MAP_CTL_EMPTY 0xFF
#define EAT_HASH_MAP_CTL_DELETE EAT_HASH_MAP_CTL_EMPTY_FLAG

typedef struct EAT_Vector {
    size_t length;
    void *buffer;
} EAT_Vector;

typedef struct EAT_HashMapHashValue {
    union {
        uint64_t hashCode : EAT_HASH_MAP_HASH_CODE_BIT_WIDTH;
        struct {
            uint32_t bucketIndex : EAT_HASH_MAP_BUCKET_INDEX_BIT_WIDTH;
            uint8_t controlIndex : EAT_HASH_MAP_CONTROL_INDEX_BIT_WIDTH;
        };
    };
    uint32_t bucketSlotIndex : EAT_HASH_MAP_BUCKET_OFFSET;
    bool isValid : 1;
} EAT_HashMapHashValue;

typedef struct EAT_HashMapEntry {
    HlistNode node;
    EAT_HashMapHashValue offsetHashValue;
    EAT_Vector key;
    void *value;
} EAT_HashMapEntry;

typedef struct EAT_HashMapBucket {
    EAT_HashMapEntry entries[EAT_HASH_MAP_BUCKET_SIZE];
} EAT_HashMapEntryBucket;
typedef struct EAT_HashMapControlBucket {
    uint8_t control[EAT_HASH_MAP_BUCKET_SIZE];
} EAT_HashMapControlBucket;

typedef struct EAT_HashMap {
    uint32_t bucketCount;
    void *bucketsMemory;
    EAT_HashMapControlBucket *controlBuckets;
    EAT_HashMapEntryBucket *entryBuckets;
    Hlist entryList;
    size_t upperLimit;
} EAT_HashMap;

typedef void (*EAT_HashMapValueDestructor)(void *value);

bool EAT_HashMapInitialize(EAT_HashMap *hashMap, size_t recommendSize, size_t upperLimit);
bool EAT_HashMapResize(EAT_HashMap *hashMap, size_t recommendSize);
void EAT_HashMapDestroy(EAT_HashMap *hashMap, EAT_HashMapValueDestructor destructor);
bool EAT_HashMapInsertOrReplace(EAT_HashMap *hashMap, EAT_Vector key, void *value);
bool EAT_HashMapInsert(EAT_HashMap *hashMap, EAT_Vector key, void *value, void **conflict);
void *EAT_HashMapFind(EAT_HashMap *hashMap, EAT_Vector key);
void *EAT_HashMapRemove(EAT_HashMap *hashMap, EAT_Vector key);
static inline const Hlist *EAT_HashMapEntrySet(const EAT_HashMap *hashMap)
{
    return &hashMap->entryList;
}
static inline bool EAT_HashMapEmpty(const EAT_HashMap *hashMap)
{
    return HLIST_EMPTY(&hashMap->entryList);
}

#ifdef __cplusplus
}
#endif

#endif  // EAT_HASH_MAP_H