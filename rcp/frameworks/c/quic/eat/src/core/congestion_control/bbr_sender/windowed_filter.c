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

#include "windowed_filter.h"

#define EAT_BEST_IDX 0
#define EAT_SECOND_BEST_IDX 1
#define EAT_THIRD_BEST_IDX 2
#define EAT_ONE_FOURTH_SHIFT_NUM 2

static inline uint64_t HalfOfWindow(uint64_t window)
{
    return window >> 1;
}

static inline uint64_t OneFourthOfWindow(uint64_t window)
{
    return window >> EAT_ONE_FOURTH_SHIFT_NUM;
}

void EAT_WindowedFilterReset(EAT_WindowedFilter *windowFilter, EAT_WindowedFilterSample sample)
{
    windowFilter->samples[EAT_THIRD_BEST_IDX] = sample;
    windowFilter->samples[EAT_SECOND_BEST_IDX] = windowFilter->samples[EAT_THIRD_BEST_IDX];
    windowFilter->samples[EAT_BEST_IDX] = windowFilter->samples[EAT_SECOND_BEST_IDX];
}

void EAT_WindowedFilterInit(EAT_WindowedFilter *windowFilter, uint8_t windowLength)
{
    EAT_WindowedFilterSample sample = {.sample = 0, .time = 0};
    windowFilter->window = windowLength;
    EAT_WindowedFilterReset(windowFilter, sample);
}

/* As time advances, update the 1st, 2nd, and 3rd choices. */
void EAT_WindowedFilterUpdate(EAT_WindowedFilter *windowFilter, const EAT_WindowedFilterSample *sample)
{
    uint64_t dt = sample->time - windowFilter->samples[EAT_BEST_IDX].time;

    if (dt > windowFilter->window) {
        /*
         * Passed entire window without a new sample so make 2nd
         * choice the new sample & 3rd choice the new 2nd choice.
         * we may have to iterate this since our 2nd choice
         * may also be outside the window (we checked on entry
         * that the third choice was in the window).
         */
        windowFilter->samples[EAT_BEST_IDX] = windowFilter->samples[EAT_SECOND_BEST_IDX];
        windowFilter->samples[EAT_SECOND_BEST_IDX] = windowFilter->samples[EAT_THIRD_BEST_IDX];
        windowFilter->samples[EAT_THIRD_BEST_IDX] = *sample;
        if (sample->time - windowFilter->samples[EAT_BEST_IDX].time > windowFilter->window) {
            windowFilter->samples[EAT_BEST_IDX] = windowFilter->samples[EAT_SECOND_BEST_IDX];
            windowFilter->samples[EAT_SECOND_BEST_IDX] = windowFilter->samples[EAT_THIRD_BEST_IDX];
            windowFilter->samples[EAT_THIRD_BEST_IDX] = *sample;
        }
    } else if (windowFilter->samples[EAT_SECOND_BEST_IDX].time == windowFilter->samples[EAT_BEST_IDX].time &&
               dt > OneFourthOfWindow(windowFilter->window)) {
        /*
         * We've passed a quarter of the window without a new sample
         * so take a 2nd choice from the 2nd quarter of the window.
         */
        windowFilter->samples[EAT_THIRD_BEST_IDX] = windowFilter->samples[EAT_SECOND_BEST_IDX] = *sample;
    } else if (windowFilter->samples[EAT_THIRD_BEST_IDX].time == windowFilter->samples[EAT_SECOND_BEST_IDX].time &&
               dt > HalfOfWindow(windowFilter->window)) {
        /*
         * We've passed half the window without finding a new sample
         * so take a 3rd choice from the last half of the window
         */
        windowFilter->samples[EAT_THIRD_BEST_IDX] = *sample;
    }
}

/* Check if new measurement updates the 1st, 2nd or 3rd choice max. */
void EAT_WindowedFilterUpdateMax(EAT_WindowedFilter *windowFilter, uint64_t newSample, uint64_t newTime)
{
    EAT_WindowedFilterSample sample = {.sample = newSample, .time = newTime};

    /* uninitialized */
    if (windowFilter->samples[EAT_BEST_IDX].sample == 0 ||
        /* found new max */
        sample.sample >= windowFilter->samples[EAT_BEST_IDX].sample ||
        /* nothing left in window? */
        sample.time - windowFilter->samples[EAT_THIRD_BEST_IDX].time > windowFilter->window) {
        /* forget earlier samples */
        EAT_WindowedFilterReset(windowFilter, sample);
        return;
    }

    if (sample.sample >= windowFilter->samples[EAT_SECOND_BEST_IDX].sample) {
        windowFilter->samples[EAT_SECOND_BEST_IDX] = sample;
        windowFilter->samples[EAT_THIRD_BEST_IDX] = windowFilter->samples[EAT_SECOND_BEST_IDX];
    } else if (sample.sample >= windowFilter->samples[EAT_THIRD_BEST_IDX].sample) {
        windowFilter->samples[EAT_THIRD_BEST_IDX] = sample;
    }

    EAT_WindowedFilterUpdate(windowFilter, &sample);
}

uint64_t EAT_WindowedFilterGetMax(const EAT_WindowedFilter *windowFilter)
{
    return windowFilter->samples[EAT_BEST_IDX].sample;
}

uint64_t EAT_WindowedFilterGetSecondMax(const EAT_WindowedFilter *windowFilter)
{
    return windowFilter->samples[EAT_SECOND_BEST_IDX].sample;
}

uint64_t EAT_WindowedFilterGetThirdMax(const EAT_WindowedFilter *windowFilter)
{
    return windowFilter->samples[EAT_THIRD_BEST_IDX].sample;
}
