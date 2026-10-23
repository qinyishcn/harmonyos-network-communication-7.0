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

#include <unistd.h>
#include <sys/eventfd.h>
#include "huio_datapath_epoll.h"
#include "huio_scheduler_worker.h"


static uint32_t g_workers_count;
worker_context *g_workers;

void *worker_run(void *context)
{
    worker_context *worker = (worker_context *)context;
    DEBUG_ASSERT(worker != NULL);

    worker->proc_context->thread_id = get_thread_id();
    worker->thread_id = (int)(worker->proc_context->thread_id);

    while (worker->running) {
        if (worker->proc_context) {
            int wait_time = process_execution_context(worker->proc_context);
            (void)io_loop(&worker->proc_context, wait_time);
        } else {
            break;
        }
    }
    return NULL;
}

// this should be called after datapath init
bool workers_init(uniform_datapath *datapath)
{
    // limit cpu and workers
    g_workers_count = datapath->proc_config->proc_number;
    size_t alloc_size = sizeof(worker_context) * g_workers_count;
    g_workers = (worker_context *)uniform_alloc(alloc_size);
    if (g_workers == NULL) {
        UNIFORM_IO_LOG_ERR("alloc workers memory failed: %s", strerror(errno));
        return false;
    }
    (void) memset_s(g_workers, alloc_size, 0, alloc_size);

    uniform_thread_config thread_config = {0, "huio_worker", worker_run, NULL, true};
    for (uint32_t i = 0; i < g_workers_count; i++) {
        g_workers[i].running = true;
        g_workers[i].proc_context = &datapath->proc_contexts[i];

        if (datapath->proc_config->proc_list != NULL) {
            thread_config.proc_id = datapath->proc_config->proc_list[i];
        } else {
            thread_config.set_affinity = false;
        }
        thread_config.worker_context = &g_workers[i];

        if (uniform_thread_create(&thread_config, &g_workers[i].thread) != 0) {
            g_workers[i].running = false;
            goto Error;
        }
    }
    return true;

Error:
    uinit_workers(true);
    return false;
}

void uinit_worker(uint32_t i, bool send_event)
{
    if (!g_workers[i].running) {
        return;
    }

    g_workers[i].running = false;
    if (send_event) {
        const eventfd_t value = 1;
        (void)eventfd_write(g_workers[i].proc_context->event_fd, value);
    }

    uniform_thread_wait(&g_workers[i].thread);
    g_workers[i].proc_context = NULL;
}

void uinit_workers(bool send_event)
{
    if (g_workers == NULL) {
        return ;
    }

    for (uint32_t i = 0; i < g_workers_count; i++) {
        uinit_worker(i, send_event);
    }

    uniform_free(g_workers);
    g_workers = NULL;
}