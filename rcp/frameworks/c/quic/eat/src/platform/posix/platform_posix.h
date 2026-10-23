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

#ifndef EAT_PLATFORM_H
#define EAT_PLATFORM_H

#include <pthread.h>
#include <stdint.h>
#include <errno.h>
#include <sched.h>

#include "log.h"

#define MAX_THREAD_NAME_LENGTH 16
#define EAT_CORE_MASK_MAX_LEN 128
#define EAT_MAX_CPU_COUNT 512
#define EAT_CORE_MASK_CPU_COUNT_SINGLE_BIT 4
#define EAT_CORE_MASK_HEADER 2
#define EAT_CORE_MASK_BIT_LENGTH 2

#ifdef __cplusplus
extern "C" {
#endif

typedef pthread_t EAT_Thread;

typedef void *(*ThreadCallBack)(void *context);

typedef struct EAT_ProcConfig {
    uint16_t procCount;
    uint16_t *procList;
} EAT_ProcConfig;

typedef struct EAT_ThreadConfig {
    const char name[MAX_THREAD_NAME_LENGTH];
    ThreadCallBack callBack;
    uint32_t index;
    void *context;
    bool setAffinity; // whether Bind the worker thread to the CPU.
} EAT_ThreadConfig;

EAT_ErrorCode EAT_IoThreadCreate(EAT_ThreadConfig *config, EAT_Thread *thread);

uint32_t EAT_CurrentCpuNumber();

uint32_t EAT_CpuCount();

void EAT_ThreadWait(const EAT_Thread *thread);

uint32_t EAT_CurrentThreadID();

EAT_ErrorCode EAT_ParseCoreMask(const char *coreMask, EAT_ProcConfig *procConfig);

#ifndef likely
#define likely(x_) __builtin_expect((x_), 1)
#endif  // likely

#ifndef unlikely
#define unlikely(x_) __builtin_expect((x_), 0)
#endif  // unlikely

#define EAT_SCHED_YIELD() sched_yield()

static __inline bool EAT_CasU32(volatile uint32_t *mem, uint32_t oldVal, uint32_t newVal)
{
    return __sync_bool_compare_and_swap(mem, oldVal, newVal);
}

#ifdef __cplusplus
}
#endif
#endif
