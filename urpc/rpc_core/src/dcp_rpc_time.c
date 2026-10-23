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

#include "dcp_rpc_time.h"

#include <stdint.h>
#include "nstackx_log.h"

#define TAG "NSTACKX_RPC_TIME"

#ifdef WIN32

// winmm.lib is not default link lib. we need it in SetTimerResolution
#pragma comment(lib, "winmm.lib")

void SetTimerResolution(void)
{
    TIMECAPS tc;
    UINT timeres;
    int targetResolution = 1;

    if (timeGetDevCaps(&tc, sizeof(TIMECAPS)) != TIMERR_NOERROR) {
        LOGE(TAG, "timeGetDevCaps excute failed.");
        return;
    }

    timeres = min(max(tc.wPeriodMin, targetResolution), tc.wPeriodMax);
    timeBeginPeriod(timeres);
}

int GetTimeOfDay(struct timeval *tv, struct TimeZone *tz)
{
    FILETIME ft;
    uint64_t value = 0;
    static int flag = 0;

    if (NULL != tv) {
        GetSystemTimeAsFileTime(&ft);

        value |= ft.dwHighDateTime;
        value <<= UINT32_BIT_NUM;
        value |= ft.dwLowDateTime;

        value /= DCP_RPC_DIVISOR;  /* convert into microseconds */
        /* converting file time to unix epoch */
        value -= DELTA_EPOCH_IN_MICROSECS;
        tv->tv_sec = (long)(value / DCP_RPC_MICRO_TICKS);
        tv->tv_usec = (long)(value % DCP_RPC_MICRO_TICKS);
    }

    if (NULL != tz) {
        if (!flag) {
            _tzset();
            flag++;
        }
        tz->minuteSwest = _timezone / DCP_RPC_ZONE_NUMBER;
        tz->dstTime = _daylight;
    }
    return 0;
}
#else
void SetTimerResolution(void)
{
    LOGI(TAG, "set timer success");
    return;
}

int GetTimeOfDay(struct timeval *tv, struct TimeZone *tz)
{
    return gettimeofday(tv, (struct timezone *)tz);
}
#endif

