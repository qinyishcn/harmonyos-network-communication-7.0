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

#ifndef EAT_RANGE_H
#define EAT_RANGE_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_MAX_ALLOCATE_RANGE_COUNT 512

typedef struct EAT_SubRange {
    uint64_t start;  // Inclusive lower bound
    uint64_t end;    // Exclusive upper bound.
} EAT_SubRange;

typedef struct EAT_Range {
    EAT_SubRange *subRanges;
    uint32_t usedCount;
    uint32_t capacity;

    // max count of ranges
    uint32_t maxCount;
} EAT_Range;

bool EAT_RangeInit(EAT_Range *range, uint32_t maxCount);
void EAT_RangeUninit(EAT_Range *range);

// Adds the EAT_SubRange [start, end) to this EAT_Range. Adding the empty EAT_SubRange has no effect.
// Returns the subrange that contains [start, end) on success; return NULL on failed.
EAT_SubRange *EAT_RangeAdd(EAT_Range *range, uint64_t start, uint64_t end);

bool EAT_RangeDelOther(EAT_Range *range, EAT_Range *other);
// Mutates this EAT_Range so that it contains only those values that are currently in *this but not in the
// EAT_SubRange [start, end).
// return true on success; return false on failed and leave range not changed
bool EAT_RangeDel(EAT_Range *range, uint64_t start, uint64_t end);

static inline EAT_SubRange *EAT_RangeGetSubRange(EAT_Range *range, uint32_t index)
{
    return (index < range->usedCount) ? &range->subRanges[index] : NULL;
}

static inline EAT_SubRange *EAT_RangeBegin(EAT_Range *range)
{
    if (range->usedCount > 0U) {
        return &range->subRanges[0];
    }
    return NULL;
}

// point to next of the last SubRange, like the end() iterator of c++ Containers.
// The EAT_RangeEnd is only used for right boundary judgment.
// And can use that piont to access EAT_SubRange.start and EAT_SubRangeand.
// Traversal |range| start from |EAT_RangeBegin|, end before |EAT_RangeEnd|,
// when traversal-point meet EAT_RangeEnd, indicates traversal complete.
static inline EAT_SubRange *EAT_RangeEnd(EAT_Range *range)
{
    if (range->usedCount > 0U) {
        return &range->subRanges[range->usedCount];
    }
    return NULL;
}

// point to the last SubRange, like the rbegin() iterator of c++ Containers
static inline EAT_SubRange *EAT_RangeReverseBegin(EAT_Range *range)
{
    if (range->usedCount > 0U) {
        return &range->subRanges[range->usedCount - 1];
    }
    return NULL;
}

static inline void EAT_RangeSwap(EAT_Range *range, EAT_Range *other)
{
    EAT_Range temp = *range;
    *range = *other;
    *other = temp;
}

static inline void EAT_RangeAddValue(EAT_Range *range, uint64_t value)
{
    (void)EAT_RangeAdd(range, value, value + 1);
}

void EAT_RangeSetMin(EAT_Range *range, uint64_t value);

bool EAT_RangeHasValue(EAT_Range *range, uint64_t value);

static inline uint32_t EAT_RangeSize(EAT_Range *range)
{
    return range->usedCount;
}

static inline uint64_t EAT_SubRangeSize(EAT_SubRange *sub)
{
    return sub->end <= sub->start ? 0 : (sub->end - sub->start);
}

static inline uint64_t EAT_RangeGetMax(EAT_Range *range)
{
    if (range->usedCount == 0) {
        return UINT64_MAX;
    }

    return range->subRanges[range->usedCount - 1].end - 1;
}

static inline uint64_t EAT_RangeGetMin(EAT_Range *range)
{
    if (range->usedCount == 0) {
        return UINT64_MAX;
    }

    return range->subRanges[0].start;
}

static inline bool EAT_SubRangeIsValid(const EAT_SubRange *subRange)
{
    return subRange && (subRange->start != subRange->end);
}

#ifdef __cplusplus
}
#endif

#endif
