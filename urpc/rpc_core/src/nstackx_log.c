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
#include "nstackx_util.h"
#include "nstackx_error.h"

#ifdef __linux__
#include <sys/time.h>
#endif

#define TAG "nStackXLog"

#if defined(BUILD_FOR_HMOS) && !defined(HMOS_DEBUG)
#define HMOS_DEBUG
#endif


static uint32_t g_logLevel = NSTACKX_LOG_LEVEL_INFO;

#ifndef BUILD_FOR_WINDOWS

#define LOG_MAX_LEN (8 * 1024 * 1024)
#define TIME_LEN 26

#if !defined(FILLP_HMOS)
#ifdef HMOS_DEBUG
#define LOG_DIR "/data/log/nstackx-%d-%s.log"
#else
#define LOG_DIR "nstackx-%d-%s.log"
#endif
#endif
#endif

uint32_t GetLogLevel(void)
{
    return g_logLevel;
}

void SetLogLevel(uint32_t logLevel)
{
    if (logLevel >= (uint32_t)NSTACKX_LOG_LEVEL_END) {
        LOGE(TAG, "invalid loglevel:%u", logLevel);
        return;
    }
    g_logLevel = logLevel;
}

#ifdef ENABLE_HILOG
#ifndef HILOG_LEVEL_MAX
#define HILOG_LEVEL_MAX LOG_LEVEL_MAX
#endif
uint32_t CheckLogLevel(LogLevel level)
{
    uint32_t nsLevel = HILOG_LEVEL_MAX - level;
    if (nsLevel <= g_logLevel) {
        return NSTACKX_TRUE;
    } else {
        return NSTACKX_FALSE;
    }
}
#endif

#ifdef ENABLE_USER_LOG
#ifdef BUILD_FOR_WINDOWS
#ifndef NEED_EXPORT_VARIABLE
#define NEED_EXPORT_VARIABLE
#endif
#endif

NstakcxLogCallback g_nstackxLogCallBack = PrintfImpl;

int32_t SetLogCallback(NstakcxLogCallback logCb)
{
    if (logCb == NULL) {
        LOGE(TAG, "log callback is null");
        return NSTACKX_EINVAL;
    }
    if (logCb == g_nstackxLogCallBack) {
        LOGW(TAG, "log callback is the same");
        return NSTACKX_EOK;
    }
    LOGD(TAG, "log callback changed");
    g_nstackxLogCallBack = logCb;
    return NSTACKX_EOK;
}

void SetDefaultLogCallback(void)
{
    g_nstackxLogCallBack = PrintfImpl;
    return;
}
#endif /* ENABLE_USER_LOG */