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

#ifndef EAT_UTILS_H
#define EAT_UTILS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EAT_MemoryTag {
    EAT_MEM_DEFAULT,

    // move memory tag to memory pool tag if it needs to enable memory pool
    EAT_MEM_NORMAL_BINDING,
    EAT_MEM_DATA_PATH_IO_WORKER,
    EAT_MEM_DATA_PATH,
    EAT_MEM_DATA_PATH_SOCKET,

    EAT_MEM_TAG_MAX,
} EAT_MemoryTag;
typedef enum EAT_ConcurrentMemoryPoolTag {
    EAT_MEM_DATA_PATH_BUFFER,
    EAT_MEM_DATA_PATH_RECV_MSG_BLOCK,
    EAT_MEM_DATA_PATH_SEND_DATA,

    EAT_CONCURRENT_MEM_POOL_MAX,
    EAT_CONCURRENT_MEM_POOL_MIN = EAT_MEM_DATA_PATH_BUFFER,
} EAT_ConcurrentMemoryPoolTag;
#define EAT_CONCURRENT_MEM_POOL_SIZE ((size_t)EAT_CONCURRENT_MEM_POOL_MAX)

#define EAT_STOUS(s_) ((s_) * (1000000))
#define EAT_USTOMS(us_) ((us_) / (1000))
#define EAT_MSTOUS(us_) ((us_) * (1000))

void *EAT_ALLOC(size_t size, EAT_MemoryTag tag);
void *EAT_ALLOC_WITH_ZERO(size_t size, EAT_MemoryTag tag);
void EAT_FREE(void *ptr, EAT_MemoryTag tag);

#define EAT_CONTAINER_OF(fieldAddr_, type_, fieldName_) \
    ((type_ *)(void *)((uint8_t *)(fieldAddr_) - (offsetof(type_, fieldName_))))

#define EAT_MAX(a_, b_) ((a_) > (b_) ? (a_) : (b_))
#define EAT_MIN(a_, b_) ((a_) < (b_) ? (a_) : (b_))

uint32_t EAT_GetNextPrimeU32(uint32_t val);
int EAT_CompareU32(const void *a, const void *b);

// find the first position to insert in a sorted array, namely the first position which base[i] >= key;
const void *EAT_LowerBound(
    const void *key, const void *base, size_t count, size_t size, int (*compare)(const void *, const void *));

static inline uint64_t EAT_BytesMinus(uint64_t a, uint64_t b)
{
    return a > b ? a - b : 0U;
}

static inline uint32_t EAT_Align32Pow2(uint32_t x)
{
    if (x <= 1) {
        return x;
    }
    const uint32_t base = 2;
    const uint32_t maxOffset = 31;
    return base << (uint32_t)(maxOffset - (uint32_t)(__builtin_clz(x - 1)));
}

/* aligns |x| to the next power of 2, e.g. x <= 2^n */
static inline uint64_t EAT_Align64Pow2(uint64_t x)
{
    if (x <= 1) {
        return x;
    }
    const uint64_t base = 2;
    int maxOffset = 63;
    int zeroCount = __builtin_clzll(x - 1);
    return base << (maxOffset > zeroCount ? maxOffset - zeroCount : 0);
}

static inline uint32_t EAT_Align32HighestBit(uint32_t val)
{
    if (val <= 1) {
        return val;
    }
    const uint32_t base = 1U << 31;
    return base >> (uint32_t)(__builtin_clz(val));
}

static inline bool EAT_Aligh32Less(uint32_t a, uint32_t b, uint32_t negativeFlag)
{
    return ((a - b) & negativeFlag) != 0;
}

#ifdef __OH__
#define EAT_INLINE inline
#else
#define EAT_INLINE __always_inline
#endif

#ifdef __cplusplus
}
#endif
#endif  // EAT_UTILS_H
