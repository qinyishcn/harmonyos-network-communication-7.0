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

#include <pthread.h>
#include <syslog.h>
#include <sys/time.h>
#include <time.h>

#include "huio_log.h"

#define MAX_LOG_LEN 1024

pthread_mutex_t g_uniform_io_lock = PTHREAD_MUTEX_INITIALIZER;
uint32_t g_uniform_io_log_level = UNIFORM_IO_LOG_LEVEL_INFO;
void (*g_output_func)(unsigned int level, const char *logStr);
static bool g_uniform_io_log_switch = true;

void uniform_io_log_init(void)
{
    if (!g_uniform_io_log_switch) {
        return;
    }
    
    if (g_output_func != NULL) {
        return;
    }

    openlog("uniform_io_framework", LOG_PID | LOG_CONS | LOG_NDELAY, LOG_USER);
    (void)setlogmask(
        LOG_MASK(LOG_ERR) | LOG_MASK(LOG_WARNING) | LOG_MASK(LOG_NOTICE) | LOG_MASK(LOG_INFO) | LOG_MASK(LOG_DEBUG));
}

int uniform_io_debug_log(void)
{
    (void)pthread_mutex_lock(&g_uniform_io_lock);
    g_uniform_io_log_level = UNIFORM_IO_LOG_LEVEL_DEBUG;
    (void)pthread_mutex_unlock(&g_uniform_io_lock);
    return 0;
}

uint32_t uniform_io_log_get_level(void)
{
    uint32_t level;

    (void)pthread_mutex_lock(&g_uniform_io_lock);
    level = g_uniform_io_log_level;
    (void)pthread_mutex_unlock(&g_uniform_io_lock);

    return level;
}

void uniform_io_log_set_level(uint32_t level)
{
    (void)pthread_mutex_lock(&g_uniform_io_lock);
    g_uniform_io_log_level = level;
    (void)pthread_mutex_unlock(&g_uniform_io_lock);
}

inline bool uniform_io_log_drop(uint32_t level)
{
    return ((level > g_uniform_io_log_level) ? true : false);
}

static unsigned int uniform_io_level_convert(unsigned int level)
{
    unsigned int res_level = UNIFORM_API_LOG_LVL_INFO;
    switch (level) {
        case UNIFORM_IO_LOG_LEVEL_DEBUG:
            res_level = UNIFORM_API_LOG_LVL_DEBUG;
            break;
        case UNIFORM_IO_LOG_LEVEL_ERR:
            res_level = UNIFORM_API_LOG_LVL_ERROR;
            break;
        case UNIFORM_IO_LOG_LEVEL_WARN:
            res_level = UNIFORM_API_LOG_LVL_WARNING;
            break;
        case UNIFORM_IO_LOG_LEVEL_FATAL:
            res_level = UNIFORM_API_LOG_LVL_FATAL;
            break;
        case UNIFORM_IO_LOG_LEVEL_NOTICE:
            break;
        case UNIFORM_IO_LOG_LEVEL_INFO:
            break;
        default:
            break;
    }

    return res_level;
}

static unsigned int uniform_io_api_level_convert(unsigned int level)
{
    unsigned int res_level = UNIFORM_IO_LOG_LEVEL_INFO;
    switch (level) {
        case UNIFORM_API_LOG_LVL_DEBUG:
            res_level = UNIFORM_IO_LOG_LEVEL_DEBUG;
            break;
        case UNIFORM_API_LOG_LVL_ERROR:
            res_level = UNIFORM_IO_LOG_LEVEL_ERR;
            break;
        case UNIFORM_API_LOG_LVL_WARNING:
            res_level = UNIFORM_IO_LOG_LEVEL_WARN;
            break;
        case UNIFORM_API_LOG_LVL_FATAL:
            res_level = UNIFORM_IO_LOG_LEVEL_FATAL;
            break;
        case UNIFORM_API_LOG_LVL_INFO:
            break;
        default:
            break;
    }

    return res_level;
}

unsigned int uniform_io_log_get_api_level(void)
{
    return uniform_io_level_convert((unsigned int)uniform_io_log_get_level());
}

void uniform_io_log_set_api_level(unsigned int level)
{
    uniform_io_log_set_level(uniform_io_api_level_convert(level));
}

void uniform_io_log_set_switch(bool flag)
{
    g_uniform_io_log_switch = flag;
}

bool uniform_io_log_output_func_is_null(void)
{
    return g_output_func == NULL;
}

void uniform_io_log_set_output_func(void (*output_func)(unsigned int level, const char *logStr))
{
    g_output_func = output_func;
}

static void uniform_io_vlog(const char *function, int line, unsigned int level, const char *format, va_list va)
{
    int ret;
    char newformat[MAX_LOG_LEN + 1] = {0};
    char logmsg[MAX_LOG_LEN + 1] = {0};
    const char uniform_io_log_name[] = "UNIFORM_IO_LOG";

    struct timeval tval;
    struct tm time;
    (void)gettimeofday(&tval, NULL);
    (void)localtime_r(&tval.tv_sec, &time);

    ret = snprintf_s(
        newformat, sizeof(newformat), MAX_LOG_LEN, "%s|%s[%d]|%s\n", uniform_io_log_name, function, line, format);
    if (ret <= 0 || ret >= MAX_LOG_LEN) {
        return;
    }

    ret = vsnprintf_s(logmsg, sizeof(logmsg), MAX_LOG_LEN, newformat, va);
    if (ret <= 0) {
        return;
    }

    if (g_output_func != NULL) {
        g_output_func(uniform_io_level_convert(level), logmsg);
        return;
    }
    
    syslog((int)level, "%s", logmsg);
}

void uniform_io_log(const char *function, int line, uint32_t level, const char *format, ...)
{
    if (!g_uniform_io_log_switch) {
        return;
    }

    va_list va;

    va_start(va, format);
    uniform_io_vlog(function, line, level, format, va);
    va_end(va);
}
