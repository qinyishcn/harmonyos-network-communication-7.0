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

#include "nstackx_util.h"

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_timer.h"

#include "securec.h"

#define TAG "nStackXUtil"

#define CLOCK_REALTIME 0

int SemTimedWait(sem_t *sem, struct timespec expire)
{
    struct timespec timeout;

    if (clock_gettime(CLOCK_REALTIME, &timeout) != NSTACKX_EOK) {
        LOGE(TAG, "clock_gettime fail");
        return NSTACKX_EFAILED;
    }

    timeout.tv_sec += expire.tv_sec;
    timeout.tv_nsec += expire.tv_nsec;
    if (timeout.tv_nsec >= NSEC_TICKS_PER_SEC) {
        timeout.tv_sec += 1;
        timeout.tv_nsec -= NSEC_TICKS_PER_SEC;
    }
    int ret = sem_timedwait(sem, &timeout);
    if (ret == NSTACKX_EFAILED) {
        if (GetErrno() == ETIMEDOUT || GetErrno() == EINTR) {
            return NSTACKX_EAGAIN;
        }
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}
