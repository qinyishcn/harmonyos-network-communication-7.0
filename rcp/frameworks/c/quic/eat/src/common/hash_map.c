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

#include "hash_map.h"

#include "securec.h"
#include "utils.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

static EAT_HashMapHashValue EAT_HashMapFindInternal(EAT_HashMap *hashMap, EAT_Vector key, bool needsReturnDelete);
static uint64_t Hash(EAT_Vector key);
static bool EAT_HashTableBucketFull(const EAT_HashMapControlBucket *controlBucket);

bool EAT_HashMapInitialize(EAT_HashMap *hashMap, size_t recommendSize, size_t upperLimit)
{
    if (hashMap == NULL || (upperLimit > 0 && recommendSize > upperLimit)) {
        EAT_LOG_ERR("invalid parameter, recommend size: %zu, upper limit: %zu", recommendSize, upperLimit);
        return false;
    }

    size_t bucketCount = (recommendSize + EAT_HASH_MAP_BUCKET_MASK) >> EAT_HASH_MAP_BUCKET_OFFSET;

    if (bucketCount > UINT32_MAX || (recommendSize + EAT_HASH_MAP_BUCKET_MASK) < recommendSize) {
        EAT_LOG_ERR("recommend size is too big, recommend size is %zu. ", recommendSize);
        return false;
    }

    if (bucketCount > (SIZE_MAX / (sizeof(EAT_HashMapControlBucket) + sizeof(EAT_HashMapEntryBucket)))) {
        EAT_LOG_ERR("bucketCount size is too big, bucketCount size is %zu. ", bucketCount);
        return false;
    }

    bucketCount = EAT_GetNextPrimeU32((uint32_t)bucketCount);
    if (bucketCount == 0) {
        EAT_LOG_ERR(
            "recommend size is bigger than the max prime number supported, recommend size is %zu. ", recommendSize);
        return false;
    }

    hashMap->bucketCount = (uint32_t)bucketCount;
    hashMap->upperLimit = upperLimit;

    size_t memSize = bucketCount * (sizeof(EAT_HashMapControlBucket) + sizeof(EAT_HashMapEntryBucket));
    hashMap->bucketsMemory = EAT_ALLOC(memSize, EAT_MEM_DEFAULT);
    if (hashMap->bucketsMemory == NULL) {
        EAT_LOG_ERR("hash map inner memory allocate failed");
        return false;
    }

    hashMap->controlBuckets = (EAT_HashMapControlBucket *)hashMap->bucketsMemory;
    const size_t controlBucketSize = bucketCount * sizeof(EAT_HashMapControlBucket);
    hashMap->entryBuckets = (EAT_HashMapEntryBucket *)(void *)((uint8_t *)hashMap->controlBuckets + controlBucketSize);

    if (memset_s(hashMap->controlBuckets, memSize, EAT_HASH_MAP_CTL_EMPTY, controlBucketSize) != EOK) {
        EAT_LOG_ERR("hash map control entryBuckets initialize failed");
        EAT_FREE(hashMap->bucketsMemory, EAT_MEM_DEFAULT);
        hashMap->bucketsMemory = NULL;
        return false;
    }
    HLIST_INIT(&hashMap->entryList);
    return true;
}

bool EAT_HashMapResize(EAT_HashMap *hashMap, size_t recommendSize)
{
    if (hashMap == NULL || hashMap->entryList.size > recommendSize) {
        EAT_LOG_ERR("invalid parameters, recommend size: %zu", recommendSize);
        return false;
    }

    EAT_HashMap tmpMap;
    if (!EAT_HashMapInitialize(&tmpMap, recommendSize, hashMap->upperLimit)) {
        return false;
    }

    while (!HLIST_EMPTY(&hashMap->entryList)) {
        EAT_HashMapEntry *entry = EAT_CONTAINER_OF(HlistPopHead(&hashMap->entryList), EAT_HashMapEntry, node);
        EAT_HashMapHashValue offsetHashValue = EAT_HashMapFindInternal(&tmpMap, entry->key, false);

        uint8_t *control = &tmpMap.controlBuckets[offsetHashValue.bucketIndex].control[offsetHashValue.bucketSlotIndex];
        *control = offsetHashValue.controlIndex;

        EAT_HashMapEntry *tmpEntry =
            &tmpMap.entryBuckets[offsetHashValue.bucketIndex].entries[offsetHashValue.bucketSlotIndex];
        tmpEntry->key = entry->key;
        tmpEntry->value = entry->value;
        tmpEntry->offsetHashValue = offsetHashValue;
        HlistAddTail(&tmpMap.entryList, &tmpEntry->node);
    }

    EAT_FREE(hashMap->bucketsMemory, EAT_MEM_DEFAULT);
    hashMap->bucketsMemory = tmpMap.bucketsMemory;
    hashMap->controlBuckets = tmpMap.controlBuckets;
    hashMap->entryBuckets = tmpMap.entryBuckets;
    hashMap->bucketCount = tmpMap.bucketCount;
    HlistCat(&hashMap->entryList, &tmpMap.entryList);

    return true;
}

static EAT_HashMapEntry *EAT_HashMapInsertCore(
    EAT_HashMap *hashMap, EAT_Vector key, EAT_HashMapHashValue *offsetHashValue, bool *flag)
{
    if (hashMap == NULL || key.buffer == NULL) {
        EAT_LOG_ERR("invalid parameters");
        return NULL;
    }
    if (hashMap->entryList.size >= ((size_t)hashMap->bucketCount << (EAT_HASH_MAP_BUCKET_OFFSET - 1))) {
        if (!EAT_HashMapResize(hashMap, (size_t)hashMap->bucketCount << (EAT_HASH_MAP_BUCKET_OFFSET + 1))) {
            EAT_LOG_ERR("hash map auto expand failed, bucket count: %d.", hashMap->bucketCount);
            return NULL;
        }
        EAT_LOG_DTL("hash map resize to %zu", (size_t)hashMap->bucketCount << EAT_HASH_MAP_BUCKET_OFFSET);
    }

    *offsetHashValue = EAT_HashMapFindInternal(hashMap, key, true);
    if (!offsetHashValue->isValid) {
        return NULL;
    }

    uint8_t *control = &hashMap->controlBuckets[offsetHashValue->bucketIndex].control[offsetHashValue->bucketSlotIndex];
    EAT_HashMapEntry *entry =
        &hashMap->entryBuckets[offsetHashValue->bucketIndex].entries[offsetHashValue->bucketSlotIndex];
    *flag = false;
    if (((*control) & EAT_HASH_MAP_CTL_EMPTY_FLAG) != 0U) {
        *flag = true;
        entry->key.length = key.length;
        entry->key.buffer = EAT_ALLOC(key.length, EAT_MEM_DEFAULT);
        if (entry->key.buffer == NULL) {
            return NULL;
        }
        if (memcpy_s(entry->key.buffer, entry->key.length, key.buffer, key.length) != EOK) {
            EAT_LOG_ERR("memory copy failed");
            EAT_FREE(entry->key.buffer, EAT_MEM_DEFAULT);
            return NULL;
        }
        HlistAddTail(&hashMap->entryList, &entry->node);
        *control = offsetHashValue->controlIndex;
    }
    return entry;
}

bool EAT_HashMapInsert(EAT_HashMap *hashMap, EAT_Vector key, void *value, void **conflict)
{
    EAT_HashMapEntry *entry = NULL;
    EAT_HashMapHashValue offsetHashValue;
    bool flag;
    if (value == NULL) {
        return false;
    }
    if ((entry = EAT_HashMapInsertCore(hashMap, key, &offsetHashValue, &flag)) == NULL) {
        return false;
    }
    if (!flag) {
        if (conflict != NULL) {
            *conflict = entry->value;
        }
        return false;
    }

    entry->value = value;
    entry->offsetHashValue = offsetHashValue;
    return true;
}

bool EAT_HashMapInsertOrReplace(EAT_HashMap *hashMap, EAT_Vector key, void *value)
{
    EAT_HashMapEntry *entry = NULL;
    EAT_HashMapHashValue offsetHashValue;
    bool flag;
    if (value == NULL) {
        return false;
    }
    if ((entry = EAT_HashMapInsertCore(hashMap, key, &offsetHashValue, &flag)) == NULL) {
        return false;
    }
    entry->offsetHashValue = offsetHashValue;
    entry->value = value;

    return true;
}

void *EAT_HashMapFind(EAT_HashMap *hashMap, EAT_Vector key)
{
    if (hashMap == NULL || key.buffer == NULL) {
        EAT_LOG_ERR("invalid parameters");
        return NULL;
    }
    if (hashMap->entryList.size == 0) {
        return NULL;
    }
    EAT_HashMapHashValue offsetHashValue = EAT_HashMapFindInternal(hashMap, key, false);
    if (!offsetHashValue.isValid) {
        return NULL;
    }
    const EAT_HashMapControlBucket *controlBucket = &hashMap->controlBuckets[offsetHashValue.bucketIndex];
    if ((controlBucket->control[offsetHashValue.bucketSlotIndex] & EAT_HASH_MAP_CTL_EMPTY_FLAG) != 0U) {
        return NULL;
    }
    return hashMap->entryBuckets[offsetHashValue.bucketIndex].entries[offsetHashValue.bucketSlotIndex].value;
}

static bool EAT_HashTableBucketFull(const EAT_HashMapControlBucket *controlBucket)
{
    for (unsigned i = 0; i < sizeof(controlBucket->control); ++i) {
        if (controlBucket->control[i] == EAT_HASH_MAP_CTL_EMPTY) {
            return false;
        }
    }
    return true;
}

void *EAT_HashMapRemove(EAT_HashMap *hashMap, EAT_Vector key)
{
    if (hashMap == NULL || key.buffer == NULL) {
        EAT_LOG_ERR("invalid parameters");
        return NULL;
    }
    if (hashMap->entryList.size == 0) {
        return NULL;
    }
    EAT_HashMapHashValue offsetHashValue = EAT_HashMapFindInternal(hashMap, key, false);
    if (!offsetHashValue.isValid) {
        return NULL;
    }
    EAT_HashMapControlBucket *controlBucket = &hashMap->controlBuckets[offsetHashValue.bucketIndex];
    if ((controlBucket->control[offsetHashValue.bucketSlotIndex] & EAT_HASH_MAP_CTL_EMPTY_FLAG) != 0U) {
        return NULL;
    }
    controlBucket->control[offsetHashValue.bucketSlotIndex] =
        EAT_HashTableBucketFull(controlBucket) ? EAT_HASH_MAP_CTL_DELETE : EAT_HASH_MAP_CTL_EMPTY;

    EAT_HashMapEntry *entry =
        &hashMap->entryBuckets[offsetHashValue.bucketIndex].entries[offsetHashValue.bucketSlotIndex];
    HlistDel(&hashMap->entryList, &entry->node);

    EAT_FREE(entry->key.buffer, EAT_MEM_DEFAULT);
    return entry->value;
}

static uint64_t Hash(EAT_Vector key)
{
    const uint64_t hashSeed = 0x7FED7FED;
    uint64_t hashCode = hashSeed;
    const uint8_t *keyBuf = key.buffer;
    const uint64_t hashDiscreteFactor = 31;
    const uint64_t mask = 7;
    const uint64_t offset = 7;
    for (unsigned i = 0; i < key.length; ++i) {
        hashCode = hashDiscreteFactor * hashCode + keyBuf[i];
        hashCode ^= (uint64_t)keyBuf[i] << (offset - (i & mask));
    }
    return hashCode;
}

static bool EAT_HashBucketSearch(const EAT_HashMapControlBucket *controlBucket, EAT_HashMapHashValue hashValue,
    EAT_HashMapHashValue *slotIndex, const EAT_HashMap *hashMap, EAT_Vector key)
{
    for (unsigned i = 0; i < EAT_HASH_MAP_BUCKET_SIZE; ++i) {
        if (controlBucket->control[i] != hashValue.controlIndex) {
            continue;
        }
        EAT_Vector mapKey = hashMap->entryBuckets[slotIndex->bucketIndex].entries[i].key;
        bool isFound = (key.length == mapKey.length) &&
                       (memcmp(mapKey.buffer, key.buffer, EAT_MAX(key.length, mapKey.length)) == 0);
        if (isFound) {
            slotIndex->bucketSlotIndex = i;
            return true;
        }
    }
    return false;
}

static EAT_HashMapHashValue EAT_HashMapFindInternal(EAT_HashMap *hashMap, EAT_Vector key, bool needsReturnDelete)
{
    EAT_HashMapHashValue hashValue;
    if (hashMap->controlBuckets == NULL || hashMap->entryBuckets == NULL) {
        EAT_LOG_ERR("invalid parameters");
        hashValue.isValid = false;
        return hashValue;
    }
    hashValue.hashCode = Hash(key) % ((uint64_t)hashMap->bucketCount);
    hashValue.bucketSlotIndex = 0;
    hashValue.isValid = true;

    EAT_HashMapHashValue slotIndex = hashValue;

    EAT_HashMapHashValue deleteSlotIndex;
    bool recordedDelete = false;

    do {
        EAT_HashMapControlBucket *controlBucket = &hashMap->controlBuckets[slotIndex.bucketIndex];

        if (EAT_HashBucketSearch(controlBucket, hashValue, &slotIndex, hashMap, key)) {
            return slotIndex;
        }
        for (unsigned i = 0; i < EAT_HASH_MAP_BUCKET_SIZE; ++i) {
            if ((controlBucket->control[i] & EAT_HASH_MAP_CTL_EMPTY) == 0) {
                continue;
            }
            if (needsReturnDelete && !recordedDelete && controlBucket->control[i] == EAT_HASH_MAP_CTL_DELETE) {
                deleteSlotIndex = slotIndex;
                recordedDelete = true;
            }
            bool canReturnDelete = needsReturnDelete && recordedDelete;
            if (canReturnDelete) {
                deleteSlotIndex.bucketSlotIndex = i;
                return deleteSlotIndex;
            }
            if (controlBucket->control[i] == EAT_HASH_MAP_CTL_EMPTY) {
                slotIndex.bucketSlotIndex = i;
                return slotIndex;
            }
        }
        if (++slotIndex.bucketIndex == hashMap->bucketCount) {
            slotIndex.bucketIndex = 0;
        }
    } while (slotIndex.bucketIndex != hashValue.bucketIndex);

    slotIndex.isValid = false;
    return slotIndex;
}

void EAT_HashMapDestroy(EAT_HashMap *hashMap, EAT_HashMapValueDestructor destructor)
{
    if (hashMap == NULL) {
        return;
    }
    if (hashMap->bucketsMemory != NULL) {
        while (!HLIST_EMPTY(&hashMap->entryList)) {
            EAT_HashMapEntry *entry = EAT_CONTAINER_OF(HlistPopHead(&hashMap->entryList), EAT_HashMapEntry, node);
            if (entry->key.buffer != NULL) {
                EAT_FREE(entry->key.buffer, EAT_MEM_DEFAULT);
            }
            if (destructor != NULL && entry->value != NULL) {
                destructor(entry->value);
            }
        }
        EAT_FREE(hashMap->bucketsMemory, EAT_MEM_DEFAULT);
    }
}