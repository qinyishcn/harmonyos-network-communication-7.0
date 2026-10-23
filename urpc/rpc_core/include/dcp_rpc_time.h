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

#ifndef DCP_RPC_TIME_H
#define DCP_RPC_TIME_H

#ifdef WIN32
#include <time.h>
#include <WinSock2.h>
#else
#include <sys/time.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef RPC_EXPORT
#if defined(_WIN32) || defined(_WIN64)
#define RPC_EXPORT __declspec(dllexport)
#else
#define RPC_EXPORT
#endif
#endif

#define UINT32_BIT_NUM 32
#define DCP_RPC_DIVISOR 10
#define DCP_RPC_ZONE_NUMBER 60
#define DCP_RPC_MICRO_TICKS 1000000

#ifdef WIN32

#if defined(_MSC_VER) || defined(_MSC_EXTENSIONS)
#define DELTA_EPOCH_IN_MICROSECS  11644473600000000Ui64
#else
#define DELTA_EPOCH_IN_MICROSECS  11644473600000000ULL
#endif

#ifndef max
#define max(a, b)            (((a) > (b)) ? (a) : (b))
#endif

#ifndef min
#define min(a, b)            (((a) < (b)) ? (a) : (b))
#endif

#else
#endif

struct TimeZone {
    int  minuteSwest; /* minutes W of Greenwich */
    int  dstTime;     /* type of dst correction */
};

RPC_EXPORT void SetTimerResolution(void);
RPC_EXPORT int GetTimeOfDay(struct timeval *tv, struct TimeZone *tz);

#ifdef __cplusplus
}
#endif

#endif /* DCP_RPC_TIME_H */
