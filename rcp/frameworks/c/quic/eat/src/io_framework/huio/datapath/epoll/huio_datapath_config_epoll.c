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

#include "huio_datapath_config_epoll.h"

#include <cJSON.h>
#include <ctype.h>
#include <fcntl.h>

#include "huio_parsejson.h"
#include "huio_platform_posix.h"

#define MAX_CORE_MASK_LEN 128
#define MIN_CORE_MASK_LEN 3
#define DEFALUT_CORE_MASK "0x4"
#define MAX_WORKER_COUNT 256

static int check_core_mask(const char *core_mask)
{
    if (core_mask == NULL) {
        return INVALID_FD;
    }
    size_t core_mask_len = strlen(core_mask);
    if (core_mask_len < MIN_CORE_MASK_LEN || core_mask_len > MAX_CORE_MASK_LEN) {
        return INVALID_FD;
    }
    if (core_mask[0] != '0' || core_mask[1] != 'x') {
        return INVALID_FD;
    }
    for (size_t i = 2; i < core_mask_len; i++) {
        if (!isxdigit(core_mask[i])) {
            return INVALID_FD;
        }
    }
    return CODE_SUCCESS;
}

int init_epoll_config(const char *core_mask, uint16_t worker_count, bool own_thread, epoll_usr_config *cfg)
{
    cfg->common.core_mask = (char *)uniform_alloc(MAX_CORE_MASK_LEN);
    cfg->set_affinity = true;
    int ret = EOK;
    if (worker_count == 0) {
        if (check_core_mask(core_mask) != INVALID_FD) {
            ret = strcpy_s(cfg->common.core_mask, MAX_CORE_MASK_LEN, core_mask);
        } else {
            ret = strncpy_s(cfg->common.core_mask, MAX_CORE_MASK_LEN, DEFALUT_CORE_MASK, sizeof(DEFALUT_CORE_MASK));
        }
    } else {
        if (worker_count > MAX_WORKER_COUNT || (core_mask != NULL)) {
            UNIFORM_IO_LOG_ERR("the value of worker_count or core_mask is error.");
            ret = CODE_PARAM_ERROR;
        }
        cfg->set_affinity = false;
        cfg->worker_count = worker_count;
    }
    if (ret != EOK && own_thread) {
        UNIFORM_IO_LOG_ERR("Failed to copy core_mask.");
        return ret;
    }
    return CODE_SUCCESS;
}