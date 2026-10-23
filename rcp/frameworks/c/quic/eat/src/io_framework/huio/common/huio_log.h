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

#ifndef HUIO_LOG_H
#define HUIO_LOG_H

#include <stdbool.h>
#include <stdint.h>

#include "securec.h"

#include "huio_api_log.h"

#ifdef __cplusplus
extern "C" {
#endif

enum uniform_io_log_level {
    UNIFORM_IO_LOG_LEVEL_FATAL = 0,
    UNIFORM_IO_LOG_LEVEL_ERR = 3,
    UNIFORM_IO_LOG_LEVEL_WARN,
    UNIFORM_IO_LOG_LEVEL_NOTICE,
    UNIFORM_IO_LOG_LEVEL_INFO,
    UNIFORM_IO_LOG_LEVEL_DEBUG,
    UNIFORM_IO_LOG_LEVEL_MAX
};

void uniform_io_log_init(void);

int uniform_io_debug_log(void);

uint32_t uniform_io_log_get_level(void);

void uniform_io_log_set_level(uint32_t level);

void uniform_io_log(const char *function, int line, uint32_t level, const char *format, ...);

bool uniform_io_log_drop(uint32_t level);

#define UNIFORM_IO_LOG(l, ...)                                                     \
    if (!uniform_io_log_drop(UNIFORM_IO_LOG_LEVEL_##l)) {                          \
        uniform_io_log(__func__, __LINE__, UNIFORM_IO_LOG_LEVEL_##l, __VA_ARGS__); \
    }
#define UNIFORM_IO_LOG_DEBUG(...) UNIFORM_IO_LOG(DEBUG, __VA_ARGS__)
#define UNIFORM_IO_LOG_INFO(...) UNIFORM_IO_LOG(INFO, __VA_ARGS__)
#define UNIFORM_IO_LOG_NOTICE(...) UNIFORM_IO_LOG(NOTICE, __VA_ARGS__)
#define UNIFORM_IO_LOG_WARN(...) UNIFORM_IO_LOG(WARN, __VA_ARGS__)
#define UNIFORM_IO_LOG_ERR(...) UNIFORM_IO_LOG(ERR, __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* UNIFORM_IO_LOG_H */
