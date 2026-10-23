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

#ifndef EAT_WINDOWED_FILTER_H
#define EAT_WINDOWED_FILTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_MAX_WINDOWED_FILTER_SAMPLE_COUNT 3

typedef struct EAT_WindowedFilterSample {
    uint64_t sample;
    uint64_t time;
} EAT_WindowedFilterSample;

typedef struct EAT_WindowedFilter {
    uint64_t window;
    EAT_WindowedFilterSample samples[EAT_MAX_WINDOWED_FILTER_SAMPLE_COUNT];
} EAT_WindowedFilter;

void EAT_WindowedFilterReset(EAT_WindowedFilter *windowFilter, EAT_WindowedFilterSample sample);
void EAT_WindowedFilterInit(EAT_WindowedFilter *windowFilter, uint8_t windowLength);

void EAT_WindowedFilterUpdate(EAT_WindowedFilter *windowFilter, const EAT_WindowedFilterSample *sample);
void EAT_WindowedFilterUpdateMax(EAT_WindowedFilter *windowFilter, uint64_t newSample, uint64_t newTime);

uint64_t EAT_WindowedFilterGetMax(const EAT_WindowedFilter *windowFilter);
uint64_t EAT_WindowedFilterGetSecondMax(const EAT_WindowedFilter *windowFilter);
uint64_t EAT_WindowedFilterGetThirdMax(const EAT_WindowedFilter *windowFilter);

#ifdef __cplusplus
}
#endif
#endif
