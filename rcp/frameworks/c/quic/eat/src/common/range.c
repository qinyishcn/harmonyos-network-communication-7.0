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

#include "range.h"

#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#include "log.h"
#include "securec.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

#define EAT_INITIAL_RANGE_COUNT 64

bool EAT_RangeInit(EAT_Range *range, uint32_t maxCount)
{
    EAT_LOG_DTL("initializing range with initialCount %u and maxCount %u", EAT_INITIAL_RANGE_COUNT, maxCount);
    range->subRanges = (EAT_SubRange *)calloc(EAT_INITIAL_RANGE_COUNT, sizeof(EAT_SubRange));
    if (range->subRanges == NULL) {
        return false;
    }
    range->usedCount = 0;
    range->capacity = EAT_INITIAL_RANGE_COUNT;
    range->maxCount = maxCount;

    return true;
}

void EAT_RangeUninit(EAT_Range *range)
{
    if (range->subRanges == NULL) {
        return;
    }
    EAT_LOG_DTL("range with maxCount %u and usedCount %u was destroyed", range->maxCount, range->usedCount);
    free(range->subRanges);
    range->usedCount = 0;
    range->subRanges = NULL;
}

// When range reach range->maxCount，remove the earliest added subRange
static bool EAT_RangeLRU(EAT_Range *range)
{
    if (range->capacity != range->maxCount) {
        EAT_LOG_ERR("Capacity is invalid for subRange LRU,");
        return false;
    }

    for (uint32_t i = 1; i < range->capacity; ++i) {
        range->subRanges[i - 1].start = range->subRanges[i].start;
        range->subRanges[i - 1].end = range->subRanges[i].end;
    }
    range->usedCount = range->maxCount - 1;
    return true;
}

static bool EAT_RangeGrow(EAT_Range *range, bool *meetLRU)
{
    *meetLRU = false;
    if (range->capacity > (UINT32_MAX >> 1)) {
        return false;
    }

    // newSize = 64, 128, 256, 512
    uint32_t newSize = range->capacity << 1;
    if (newSize > range->maxCount) {
        // Remove the earliest added subRange
        *meetLRU = true;
        return EAT_RangeLRU(range);
    }

    EAT_SubRange *newSubRanges = (EAT_SubRange *)calloc(newSize, sizeof(EAT_SubRange));
    if (newSubRanges == NULL) {
        return false;
    }
    size_t len = sizeof(EAT_SubRange) * range->usedCount;
    if (memcpy_s(newSubRanges, newSize * sizeof(EAT_SubRange), range->subRanges, len) != EOK) {
        EAT_LOG_ERR("failed to memcpy sub-ranges with size %lu", len);
        free(newSubRanges);
        return false;
    }

    free(range->subRanges);
    range->subRanges = newSubRanges;
    range->capacity = newSize;
    return true;
}

// returns an iterator to the first element not less than the given key
static uint32_t EAT_RangeLowBound(EAT_Range *range, uint64_t key)
{
    if ((range->usedCount == 0) || (range->subRanges[0].start >= key)) {
        return 0;
    }

    uint32_t right = range->usedCount - 1;
    if (range->subRanges[right].end < key) {
        return range->usedCount;
    }

    if (range->subRanges[right].end == key) {
        return right;
    }

    uint32_t left = 0;
    right = range->usedCount;
    while (left < right) {
        uint32_t middle = (left + right) / 2;
        EAT_SubRange *sub = &range->subRanges[middle];
        if (key <= sub->end) {
            if (sub->start <= key) {
                return middle;
            }
            right = middle;
        } else {
            left = middle + 1;
        }
    }
    return left;
}

EAT_SubRange *EAT_RangeAdd(EAT_Range *range, uint64_t start, uint64_t end)
{
    if (start >= end) {
        return NULL;
    }

    uint32_t it = EAT_RangeLowBound(range, start);
    if ((it >= range->capacity) || (range->usedCount == range->capacity)) {
        bool meetLRU = false;
        if (!EAT_RangeGrow(range, &meetLRU)) {
            return NULL;
        }
        if (meetLRU) {
            it = range->usedCount;
        }
    }

    // insert [start, end) at the end
    if (it == range->usedCount) {
        EAT_SubRange *subRange = &range->subRanges[range->usedCount];
        subRange->start = start;
        subRange->end = end;
        ++range->usedCount;
        return subRange;
    }

    // it contains [start, end)
    // ....[-------)...[--------)...[-------)...
    // ..................[--i--)...
    if ((range->subRanges[it].start <= start) && (end <= range->subRanges[it].end)) {
        return &range->subRanges[it];
    }

    uint32_t usedCount = range->usedCount;
    EAT_SubRange subRange = {start, end};
    uint32_t startIt = it;
    while (it < range->usedCount) {
        EAT_SubRange *cur = &range->subRanges[it];
        // ............[----cur----)...
        // [---i----)...
        if (subRange.end < cur->start) {
            break;
        }

        // spanning subRange
        // ..[---cur----)...
        // ......[---i------------)
        // .............[----i----)
        if (cur->start < subRange.start) {
            subRange.start = cur->start;
        }
        // .........|----cur----)...
        // [---i----)
        // [-----i------)
        // [----------i---------)
        if (cur->end > subRange.end) {
            subRange.end = cur->end;
        }
        ++it;
        --usedCount;
    }

    // range[startIt + 1...it) will be erased,
    // range[it...usedCount) will be move forward,
    // and range[startIt] wil set to subRange
    if ((range->usedCount != it) &&
        memmove_s(&range->subRanges[startIt + 1], sizeof(EAT_SubRange) * (range->capacity - (startIt + 1)),
            &range->subRanges[it], sizeof(EAT_SubRange) * (range->usedCount - it)) != EOK) {
        return NULL;
    }
    range->usedCount = usedCount + 1;
    range->subRanges[startIt] = subRange;
    return &range->subRanges[startIt];
}

static EAT_Range EAT_RangeDifference(EAT_Range *range, EAT_Range *other)
{
    EAT_Range result;
    if (!EAT_RangeInit(&result, range->maxCount)) {
        return result;
    }

    bool fail = false;
    EAT_SubRange *mine = EAT_RangeBegin(range);
    EAT_SubRange *theirs = EAT_RangeBegin(other);
    EAT_SubRange myInterval = *mine;
    while (mine != EAT_RangeEnd(range)) {
        // Loop invariants:
        // 1.myInterval is nonempty, and
        // 2.|mine| points at an EAT_SubRange that is a suffix of myInterval.

        if ((theirs == EAT_RangeEnd(other)) || (myInterval.end <= theirs->start)) {
            // ...[----myInterval----)...
            // ......................[--theirs--)...
            // ..........................[--theirs--)...
            //    --> consume myInterval into result.
            if (!EAT_RangeAdd(&result, myInterval.start, myInterval.end)) {
                fail = true;
                break;
            }
            myInterval.start = 0;
            myInterval.end = 0;
        } else if (myInterval.start >= theirs->end) {
            // ................[----myInterval----)...
            // ...[--theirs--..)...
            // ...[--theirs-.)...
            //    --> theirs can no longer affect us, so ++theirs.
            ++theirs;
        } else if (myInterval.start < theirs->start) {
            // ...[----myInterval----)...
            // .......[--theirs---)...
            // .......[--theirs------)...
            // .......[--theirs-------------)...
            //    --> consume the prefix of myInterval into the result.
            if (!EAT_RangeAdd(&result, myInterval.start, theirs->start)) {
                fail = true;
                break;
            }
            myInterval.start = theirs->start;
        } else {
            // ...[----myInterval----)...
            // ...[--theirs--)...
            // ...[--theirs----------)...
            // ...[--theirs----------------)...
            //    --> reduce myInterval
            myInterval.start = theirs->end;
        }

        // if myInterval became empty, find the next interval
        if (myInterval.start >= myInterval.end) {
            ++mine;
            if (mine != EAT_RangeEnd(range)) {
                myInterval = *mine;
            }
        }
    }

    if (fail) {
        EAT_RangeUninit(&result);
    }
    return result;
}

bool EAT_RangeDelOther(EAT_Range *range, EAT_Range *other)
{
    // internal module, needn't check input parameter
    if ((range->usedCount == 0) || (other->usedCount == 0)) {
        return true;
    }

    EAT_Range result = EAT_RangeDifference(range, other);
    if (result.subRanges == NULL) {
        return false;
    }
    EAT_RangeSwap(range, &result);
    EAT_RangeUninit(&result);
    return true;
}

bool EAT_RangeDel(EAT_Range *range, uint64_t start, uint64_t end)
{
    if (start > end) {
        return false;
    }

    if (start == end) {
        return true;
    }

    EAT_SubRange *first = EAT_RangeBegin(range);
    if ((first == NULL) || (end <= first->start)) {  // small optimization
        return true;
    }
    EAT_SubRange *last = EAT_RangeReverseBegin(range);
    if ((last == NULL) || (start >= last->end)) {  // small optimization
        return true;
    }

    EAT_SubRange otherInterval = {start, end};
    EAT_Range other;
    other.usedCount = 1;
    other.capacity = 1;
    other.subRanges = &otherInterval;
    return EAT_RangeDelOther(range, &other);
}

void EAT_RangeSetMin(EAT_Range *range, uint64_t value)
{
    if (range->usedCount == 0) {
        return;
    }

    if (value < EAT_RangeGetMin(range)) {
        return;
    }
    if (value > EAT_RangeGetMax(range)) {
        range->usedCount = 0;
        EAT_LOG_DTL("remove all ranges");
        return;
    }

    int low = 0;
    int high = (int)range->usedCount - 1;
    int target = 0;
    while (low <= high) {
        int middle = (low + high) / 2;

        EAT_SubRange *sub = &range->subRanges[middle];
        if (value < sub->start) {
            high = middle - 1;
            target = middle;
        } else if (value >= sub->start && value < sub->end) {
            sub->start = value;
            target = middle;
            break;
        } else if (value >= sub->end) {
            low = middle + 1;
            target = middle + 1;
        }
    }

    if (target > 0 && (uint32_t)target < range->usedCount) {
        size_t srcSize = (range->usedCount - (uint32_t)target) * sizeof(EAT_SubRange);
        size_t dstSize = range->capacity * sizeof(EAT_SubRange);
        if (memmove_s(range->subRanges, dstSize, range->subRanges + target, srcSize) != EOK) {
            EAT_LOG_ERR("failed to memmove sub-range %d to position 0", target);
            return;
        }
        range->usedCount = range->usedCount - (uint32_t)target;
    }
}

bool EAT_RangeHasValue(EAT_Range *range, uint64_t value)
{
    if (range->usedCount == 0) {
        return false;
    }

    if (range->subRanges[0].start > value) {  // small optimization
        return false;
    }

    if (range->subRanges[range->usedCount - 1].end <= value) {  // small optimization
        return false;
    }

    uint32_t low = 0;
    uint32_t high = range->usedCount;
    while (low < high) {
        uint32_t middle = low + ((high - low) / 2);
        EAT_SubRange *sub = &range->subRanges[middle];
        if (value >= sub->start && value <= sub->end) {
            return value != sub->end;
        } else if (value < sub->start) {
            high = middle;
        } else if (value > sub->end) {
            low = middle + 1;
        }
    }

    return false;
}