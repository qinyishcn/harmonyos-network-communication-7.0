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

#include "clock.h"

#include <stdint.h>
#include <time.h>

#define EAT_US_PER_SEC 1000000
#define EAT_NS_PER_US 1000
#define EAT_NS_PER_SEC 1000000000

#define EAT_TICK_INIT_SLEEP_NS 1E8

static double g_ticksPerUs = 1.0;

static inline void EAT_GetTimeSpec(clockid_t id, struct timespec *ts)
{
    if (clock_gettime(id, ts) == -1) {
        return;
    }
}

uint64_t EAT_TimeUs(void)
{
    struct timespec ts = {0};
    EAT_GetTimeSpec(CLOCK_MONOTONIC, &ts);

    return (uint64_t)ts.tv_sec * EAT_US_PER_SEC + (uint64_t)ts.tv_nsec / EAT_NS_PER_US;
}

uint64_t EAT_RealTimeUs()
{
    struct timespec ts = {0};
    EAT_GetTimeSpec(CLOCK_REALTIME, &ts);

    return (uint64_t)ts.tv_sec * EAT_US_PER_SEC + (uint64_t)ts.tv_nsec / EAT_NS_PER_US;
}

void EAT_GetAbsoluteTime(uint64_t deltaUs, struct timespec *ts)
{
    if (clock_gettime(CLOCK_MONOTONIC, ts) == -1) {
        return;
    }
    ts->tv_sec += (int64_t)(deltaUs / EAT_US_PER_SEC);
    ts->tv_nsec += (int64_t)((deltaUs % EAT_US_PER_SEC) * EAT_NS_PER_US);

    if (ts->tv_nsec >= EAT_NS_PER_SEC) {
        ts->tv_sec += 1;
        ts->tv_nsec -= EAT_NS_PER_SEC;
    }
}

void EAT_TscInit(void)
{
#if defined(__x86_64__) || defined(__aarch64__)
    struct timespec timeSpecStart, timeSpecEnd;
    struct timespec startTime = {
        .tv_sec = 0,
        .tv_nsec = EAT_TICK_INIT_SLEEP_NS, /* 100ms */
    };

    int err = clock_gettime(CLOCK_MONOTONIC_RAW, &timeSpecStart);
    if (err != 0) {
        return;
    }

    uint64_t start = EAT_GetTsc();
    nanosleep(&startTime, NULL);
    (void)clock_gettime(CLOCK_MONOTONIC_RAW, &timeSpecEnd);
    uint64_t end = EAT_GetTsc();
    if (end <= start) {
        return;
    }

    uint64_t nsStart = timeSpecStart.tv_sec * EAT_NS_PER_SEC + timeSpecStart.tv_nsec;
    uint64_t nsEnd = timeSpecEnd.tv_sec * EAT_NS_PER_SEC + timeSpecEnd.tv_nsec;
    if (nsStart >= nsEnd) {
        return;
    }

    double ms = (double)(nsEnd - nsStart) / EAT_NS_PER_US;
    g_ticksPerUs = ((double)end - (double)start) / ms;
#endif
}

double EAT_GetTicksPerUs(void)
{
    return g_ticksPerUs;
}