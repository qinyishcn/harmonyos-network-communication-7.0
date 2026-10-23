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

#include "nstackx_log.h"
#include "securec.h"
#define TIME_NANO_TO_MS(nano) ((nano) / 1000000)
#define TIME_LEN 19
#define LOG_BUF_LEN 1024
static void LogTime(char *szTime, uint32_t len)
{
    int ret;
    struct timespec stTime;
    ret = clock_gettime(CLOCK_REALTIME, &stTime);
    if (ret != 0) {
        printf("clock_gettime failed\n");
        (void)memset_s(szTime, len, 0, len);
        return;
    }
    struct tm ptm;
    if (localtime_r(&stTime.tv_sec, &ptm) == NULL) {
        printf("get local time failed\n");
        (void)memset_s(szTime, len, 0, len);
        return;
    }
    if (sprintf_s(szTime, len, "%02d-%02d %02d:%02d:%02d.%03d",
        ptm.tm_mon + 1, ptm.tm_mday, ptm.tm_hour, ptm.tm_min, ptm.tm_sec, TIME_NANO_TO_MS(stTime.tv_nsec)) < 0) {
        printf("sprintf failed\n");
        (void)memset_s(szTime, len, 0, len);
    }
    return;
}

__attribute__((format(printf, 3, 4))) void PrintfImpl(const char *moduleName,
    uint32_t logLevel, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    char logBuf[LOG_BUF_LEN];
    char szTime[TIME_LEN];
    LogTime(szTime, TIME_LEN);
    (void)vsprintf_s(logBuf, LOG_BUF_LEN - 1U, format, args);
    va_end(args);
    fprintf(stderr, "%s %u %s: %s", szTime, logLevel, moduleName, logBuf);
}
