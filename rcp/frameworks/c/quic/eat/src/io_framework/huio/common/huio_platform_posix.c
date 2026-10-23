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

#include "huio_platform_posix.h"
#include <sys/syscall.h>
#include <unistd.h>
#include <sys/time.h>

// 指定用几个核
uint32_t g_processors_count;

void uniform_lock_init(uniform_lock *lock, bool lock_free)
{
    lock->lock_free = lock_free;
    if (lock_free) {
        return;
    }
    pthread_mutexattr_t attr;
    CHECK_EXPR(pthread_mutexattr_init(&attr) == 0);
    CHECK_EXPR(pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE) == 0);
    CHECK_EXPR(pthread_mutex_init(&(lock->mutex), &attr) == 0);
    CHECK_EXPR(pthread_mutexattr_destroy(&attr) == 0);
}

uint32_t get_proc_id(void)
{
    return (uint32_t)sched_getcpu() % g_processors_count;
}

bidirect_list_entry *uniform_list_remove_head(bidirect_list_entry *list_head)
{
    bidirect_list_entry *entry = list_head->next;
    bidirect_list_entry *next_link = entry->next;
    list_head->next = next_link;
    next_link->prev = list_head;
    return entry;
}

bool uniform_is_list_empty(const bidirect_list_entry *list_head)
{
    return (bool)(list_head->next == list_head);
}

void uniform_memory_pool_init(uint32_t size, uniform_memory_pool *pool, bool lock_free)
{
    pool->element_size = size;
    pool->pool_size = 0;
    pool->in_use_size = 0;
    UNIFORM_LOCK_INIT(&(pool->lock), lock_free);
    size_t head_size = sizeof(pool->head);
    (void)memset_s(&(pool->head), head_size, 0, head_size);
}

void uniform_memory_pool_uninit(uniform_memory_pool *pool)
{
    UNIFORM_LOCK_ACQUIRE(&pool->lock);
    void *element = uniform_pop_entry(&pool->head);
    while (element != NULL) {
        CHECK_EXPR(pool->pool_size > 0);
        uniform_free(element);
        pool->pool_size--;
        element = uniform_pop_entry(&pool->head);
    }
    UNIFORM_LOCK_RELEASE(&pool->lock);
    UNIFORM_LOCK_UNINIT(&pool->lock);
}

void uniform_memory_pool_clean_up_excess_entry(uniform_memory_pool *pool)
{
    if (pool->pool_size >= MEMORY_POOL_MAX_DEPTH) {
        UNIFORM_IO_LOG_WARN(
            "memory pool exceeds preset limit count, element size %u, current count %u, expect not less than %lu",
            pool->element_size, pool->in_use_size, MEMORY_POOL_MAX_DEPTH);
    }

    while (pool->pool_size >= MEMORY_POOL_MAX_DEPTH) {
        uniform_list_entry *entry = uniform_pop_entry(&pool->head);
        if (entry != NULL) {
            free(entry);
        }
        pool->pool_size--;
    }
}

uint64_t get_thread_id(void)
{
    return (uint64_t)syscall(SYS_gettid);
}

uint32_t get_processors_count(void)
{
    return g_processors_count;
}

uint32_t get_current_proc(void)
{
    return (uint32_t)sched_getcpu();
}

int uniform_thread_create(uniform_thread_config *config, uniform_thread *thread)
{
    pthread_attr_t attr;
    int pthread_attr_destroy_result = 0;
    int pthread_result = pthread_attr_init(&attr);
    if (pthread_result != 0) {
        UNIFORM_IO_LOG_ERR("pthread_attr_init failed: %d.", pthread_result);
        return pthread_result;
    }

    pthread_result = pthread_create(thread, &attr, config->thread_func, config->worker_context);
    if (pthread_result != 0) {
        UNIFORM_IO_LOG_ERR("pthread_create failed: %d.", pthread_result);
        goto Error;
    }

#ifdef __OH__
    if (config->set_affinity) {
        cpu_set_t cpuSet;
        CPU_ZERO(&cpuSet);
        CPU_SET(config->proc_id, &cpuSet);
        if ((pthread_result = pthread_setaffinity_np(*thread, sizeof(cpu_set_t), &cpuSet)) != 0) {
            UNIFORM_IO_LOG_ERR("pthread_setaffinity_np failed, error code %d", pthread_result);
            (void)pthread_attr_destroy(&attr);
            return pthread_result;
        }
    }
#endif

    if (strlen(config->thread_name) > 0) {
        (void)pthread_setname_np(*thread, config->thread_name);
    }

Error:
    pthread_attr_destroy_result = pthread_attr_destroy(&attr);
    if (pthread_attr_destroy_result != 0) {
        UNIFORM_IO_LOG_ERR("pthread_attr_destroy failed: %d.", pthread_attr_destroy_result);
        return pthread_attr_destroy_result;
    }
    if (pthread_result != 0) {
        return pthread_result;
    }

    return CODE_SUCCESS;
}

void uniform_thread_wait(const uniform_thread *thread)
{
    int res = pthread_join(*thread, NULL);
    if (res != 0) {
        UNIFORM_IO_LOG_ERR("thread join failed: %d.", res);
    }
}

// runtime check instead of assert
void uniform_event_init(uniform_event *event)
{
    int res;
    event->triggered = false;
    res = pthread_mutex_init(&event->lock, NULL);
    CHECK_EXPR(res == 0);

    pthread_condattr_t attr;
    res = pthread_condattr_init(&attr);
    CHECK_EXPR(res == 0);

    res = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    CHECK_EXPR(res == 0);

    res = pthread_cond_init(&event->cond, &attr);
    CHECK_EXPR(res == 0);

    res = pthread_condattr_destroy(&attr);
    CHECK_EXPR(res == 0);
}

void uniform_event_uninit(uniform_event *event)
{
    int res;
    res = pthread_cond_destroy(&event->cond);
    CHECK_EXPR(res == 0);

    res = pthread_mutex_destroy(&event->lock);
    CHECK_EXPR(res == 0);
}

void uniform_event_trigger(uniform_event *event)
{
    event->triggered = true;
    int res = pthread_cond_broadcast(&event->cond);
    CHECK_EXPR(res == 0);
}

void uniform_event_wait(uniform_event *event)
{
    int res;
    res = pthread_mutex_lock(&event->lock);
    CHECK_EXPR(res == 0);

    while (!event->triggered) {
        res = pthread_cond_wait(&event->cond, &event->lock);
        CHECK_EXPR(res == 0);
        if (res != 0) {
            break;
        }
    }

    event->triggered = false;
    res = pthread_mutex_unlock(&event->lock);
    CHECK_EXPR(res == 0);
}

inline void bidirect_list_init(bidirect_list_entry *head)
{
    head->next = head;
    head->prev = head;
}

inline bool bidirect_list_is_empty(const bidirect_list_entry *head)
{
    return (head->next == head);
}

inline void bidirect_list_insert_end(bidirect_list_entry *head, bidirect_list_entry *element)
{
    element->next = head;
    element->prev = head->prev;
    head->prev->next = element;
    head->prev = element;
}

inline bidirect_list_entry *bidirect_list_pop_pront(bidirect_list_entry *head)
{
    bidirect_list_entry *element = head->next;
    head->next = element->next;
    element->next->prev = head;
    return element;
}

inline void bidirect_list_remove_entry(bidirect_list_entry *element)
{
    element->next->prev = element->prev;
    element->prev->next = element->next;
}

void platform_init(void)
{
    g_processors_count = (uint32_t)sysconf(_SC_NPROCESSORS_ONLN);
}

void uniform_init_stop_event(uniform_stop_event *stop_event)
{
    uniform_event_init(&((stop_event)->stop_complete_event));
    stop_event->ref_count = 0;
}

void uniform_uninit_stop_event(uniform_stop_event *stop_event)
{
    uniform_event_uninit(&(stop_event)->stop_complete_event);
    stop_event->ref_count = 0;
}

void uniform_add_stop_reference(uniform_stop_event *stop_event)
{
    __atomic_add_fetch(&(stop_event)->ref_count, 1, __ATOMIC_SEQ_CST);
}

bool uniform_sub_stop_reference(uniform_stop_event *stop_event)
{
    return __atomic_sub_fetch(&(stop_event)->ref_count, 1, __ATOMIC_SEQ_CST) <= 0;
}

void uniform_release_stop_reference(uniform_stop_event *stop_event)
{
    int res;
    res = pthread_mutex_lock(&(stop_event)->stop_complete_event.lock);
    CHECK_EXPR(res == 0);

    if (__atomic_sub_fetch(&(stop_event)->ref_count, 1, __ATOMIC_SEQ_CST) <= 0) {
        uniform_event_trigger(&(stop_event)->stop_complete_event);
    }

    res = pthread_mutex_unlock(&(stop_event)->stop_complete_event.lock);
    CHECK_EXPR(res == 0);
}

void uniform_wait_stop_event(uniform_stop_event *stop_event, uint32_t wait_seconds)
{
    int res;
    res = pthread_mutex_lock(&stop_event->stop_complete_event.lock);
    CHECK_EXPR(res == 0);
    if (res != 0) {
        return;
    }

    while (stop_event->ref_count > 0 && !stop_event->stop_complete_event.triggered && res != ETIMEDOUT) {
        struct timespec now, end;
        (void)clock_gettime(CLOCK_MONOTONIC, &now);
        end.tv_nsec = now.tv_nsec;
        end.tv_sec = now.tv_sec + wait_seconds;

        res =
            pthread_cond_timedwait(&stop_event->stop_complete_event.cond, &stop_event->stop_complete_event.lock, &end);
        CHECK_EXPR(res == 0);
    }

    if (res == ETIMEDOUT) {
        UNIFORM_IO_LOG_ERR("Waiting for clearance times out. Forced logout starts.");
    }
    stop_event->stop_complete_event.triggered = false;
    res = pthread_mutex_unlock(&stop_event->stop_complete_event.lock);
    CHECK_EXPR(res == 0);
}