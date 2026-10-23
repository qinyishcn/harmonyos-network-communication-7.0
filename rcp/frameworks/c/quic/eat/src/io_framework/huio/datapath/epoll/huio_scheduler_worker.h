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

#ifndef HUIO_WORKER_H
#define HUIO_WORKER_H

#include "huio_platform_posix.h"
#include "huio_datapath_epoll.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct worker_context {
    volatile bool running;
    uniform_thread thread;
    int thread_id;
    uniform_proc_context *proc_context;
} worker_context;

void *worker_run(void *context);

bool workers_init(uniform_datapath *datapath);

void uinit_workers(bool send_event);

void uinit_worker(uint32_t i, bool send_event);

#ifdef __cplusplus
}
#endif

#endif