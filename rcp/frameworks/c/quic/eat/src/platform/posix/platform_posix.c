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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "platform_posix.h"

#include <sched.h>
#include <syscall.h>

#ifndef WIN32
#include <unistd.h>
#endif

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_POSIX

EAT_ErrorCode EAT_IoThreadCreate(EAT_ThreadConfig *config, EAT_Thread *thread)
{
    if (config->callBack == NULL) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    EAT_ErrorCode errorCode = EAT_ERROR_CODE_SUCCESS;
    pthread_attr_t attr;
    if ((errorCode = pthread_attr_init(&attr)) != 0) {
        EAT_LOG_ERR("pthread_attr_init failed, error code %d", errorCode);
        return errorCode;
    }

    if ((errorCode = pthread_create(thread, &attr, config->callBack, (void *)config->context)) != 0) {
        EAT_LOG_ERR("pthread_create failed, error code %d", errorCode);
        (void)pthread_attr_destroy(&attr);
        return errorCode;
    }

#ifdef __OH__
    if (config->setAffinity) {
        cpu_set_t cpuSet;
        CPU_ZERO(&cpuSet);
        CPU_SET(config->index, &cpuSet);
        if ((errorCode = pthread_setaffinity_np(*thread, sizeof(cpu_set_t), &cpuSet)) != 0) {
            EAT_LOG_ERR("pthread_setaffinity_np failed, error code %d", errorCode);
            (void)pthread_attr_destroy(&attr);
            return errorCode;
        }
    }
#endif

    if (strlen(config->name) > 0) {
        (void)pthread_setname_np(*thread, config->name);
    }

    (void)pthread_attr_destroy(&attr);
    return errorCode;
}

uint32_t EAT_CurrentCpuNumber()
{
    return sched_getcpu() % EAT_CpuCount();
}

uint32_t EAT_CpuCount()
{
    return sysconf(_SC_NPROCESSORS_ONLN);
}

void EAT_ThreadWait(const EAT_Thread *thread)
{
    pthread_join(*thread, NULL);
}

uint32_t EAT_CurrentThreadID()
{
    return syscall(SYS_gettid);
}

EAT_ErrorCode EAT_ParseCoreMask(const char *coreMask, EAT_ProcConfig *procConfig)
{
    int len = strlen(coreMask);
    if (len <= EAT_CORE_MASK_HEADER || len - EAT_CORE_MASK_HEADER > EAT_CORE_MASK_MAX_LEN || coreMask[0] != '0' ||
        coreMask[1] != 'x') {
        EAT_LOG_ERR("coreMask is invalid.");
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    procConfig->procCount = 0;
    procConfig->procList = (uint16_t *)EAT_ALLOC_WITH_ZERO(EAT_MAX_CPU_COUNT * sizeof(uint16_t), EAT_MEM_DEFAULT);
    if (procConfig->procList == NULL) {
        return EAT_ERROR_CODE_OUT_OF_MEM;
    }

    unsigned long decimalCoreMask;
    int length = 0;
    int length_split = 0;
    char core_mask_bit[EAT_CORE_MASK_BIT_LENGTH] = {0};
    char *checkChar = NULL;
    errno = 0;
    // len肯定大于“0x”字符串的长度
    for (int i = 0; i < len - EAT_CORE_MASK_HEADER; i++) {
        core_mask_bit[0] = coreMask[len - i - 1];
        decimalCoreMask = strtoul(core_mask_bit, &checkChar, 16);
        if (errno != 0 || (decimalCoreMask == 0 && core_mask_bit == checkChar)) {
            EAT_LOG_ERR("coreMask: (%c) is invalid, %d-th digit", coreMask[len - i - 1], i);
            EAT_FREE(procConfig->procList, EAT_MEM_DEFAULT);
            return EAT_ERROR_CODE_INVALID_PARAM;
        }
        while (decimalCoreMask != 0) {
            unsigned long core_num = decimalCoreMask & 0x1;
            if (core_num == 1) {
                procConfig->procList[procConfig->procCount] = (uint16_t)(length + length_split);
                procConfig->procCount++;
            }
            decimalCoreMask >>= 1;
            length_split++;
        }
        length += EAT_CORE_MASK_CPU_COUNT_SINGLE_BIT;
        length_split = 0;
    }

    if (procConfig->procCount == 0) {
        EAT_FREE(procConfig->procList, EAT_MEM_DEFAULT);
        procConfig->procList = NULL;
    }

    return EAT_ERROR_CODE_SUCCESS;
}