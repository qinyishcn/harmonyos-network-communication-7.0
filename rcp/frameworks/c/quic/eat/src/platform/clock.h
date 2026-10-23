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

#ifndef EAT_CLOCK_H
#define EAT_CLOCK_H

#include <utils.h>
#include <time.h>

#ifdef __OHOS__
#include <linux/stddef.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

void EAT_TscInit(void);

void EAT_GetAbsoluteTime(uint64_t deltaUs, struct timespec *ts);
double EAT_GetTicksPerUs(void);
uint64_t EAT_TimeUs(void);

static EAT_INLINE uint64_t EAT_GetTsc(void)
{
    union {
        uint64_t tsc64;
        struct {
            uint32_t lo32;
            uint32_t hi32;
        };
    } tsc;

#if __x86_64__
    asm volatile("rdtsc" : "=a"(tsc.lo32), "=d"(tsc.hi32));
#elif __aarch64__
    asm volatile("isb" : : : "memory");
    asm volatile("mrs %0, cntvct_el0" : "=r"(tsc));
#else
    // other platforms use the clock_gettime
    tsc.tsc64 = EAT_TimeUs();
#endif

    return tsc.tsc64;
}

static inline uint64_t EAT_CurrentTimeUs64(void)
{
    return (uint64_t)((double)EAT_GetTsc() / EAT_GetTicksPerUs());
}

uint64_t EAT_RealTimeUs();

#ifdef __cplusplus
}
#endif

#endif
