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

#ifndef HUIO_PLATFORM_POSIX
#define HUIO_PLATFORM_POSIX

#ifdef DEBUG
#include <assert.h>
#endif

#include <pthread.h>

#include "huio_log.h"
#include "huio_consts.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HUIO_CONTAINER_OF(ptr, type, member) ((type *)(void *)((uint8_t *)(ptr) - offsetof(type, member)))

#define CHECK_EXPR(f)                                                                                                \
    do {                                                                                                             \
        if (!(f)) {                                                                                                  \
            UNIFORM_IO_LOG_WARN("[%s:%d,%s] check %s failed, errno: %d\n", __FILE__, __LINE__, __func__, #f, errno); \
        }                                                                                                            \
    } while (0)

#ifdef DEBUG
#define DEBUG_ASSERT(f) assert(f)
#else
#define DEBUG_ASSERT(f) ((void)0)
#endif

#define MEMORY_POOL_MAX_DEPTH (4 * 1024 * 1024)

#define UNIFORM_LOCK_INIT(lock, lock_free_) uniform_lock_init(lock, lock_free_)
#define UNIFORM_LOCK_UNINIT(lock)                                   \
    do {                                                            \
        if (!(lock)->lock_free) {                                   \
            CHECK_EXPR(pthread_mutex_destroy(&(lock)->mutex) == 0); \
        }                                                           \
    } while (0)
#define UNIFORM_LOCK_ACQUIRE(lock)                               \
    do {                                                         \
        if (!(lock)->lock_free) {                                \
            CHECK_EXPR(pthread_mutex_lock(&(lock)->mutex) == 0); \
        }                                                        \
    } while (0)
#define UNIFORM_LOCK_RELEASE(lock)                                 \
    do {                                                           \
        if (!(lock)->lock_free) {                                  \
            CHECK_EXPR(pthread_mutex_unlock(&(lock)->mutex) == 0); \
        }                                                          \
    } while (0)

typedef pthread_t uniform_thread;
typedef void *(*thread_func)(void *);

typedef struct uniform_list_entry {
    struct uniform_list_entry *next;
} uniform_list_entry;

typedef struct bidirect_list_entry {
    struct bidirect_list_entry *prev;
    struct bidirect_list_entry *next;
} bidirect_list_entry;

typedef struct uniform_lock {
    bool lock_free;
    pthread_mutex_t mutex;
} uniform_lock;

typedef struct uniform_memory_pool {
    uniform_list_entry head;
    uint32_t pool_size;
    uint32_t in_use_size;
    uniform_lock lock;
    uint32_t element_size;
} uniform_memory_pool;

typedef struct uniform_thread_config {
    uint16_t proc_id;
    const char *thread_name;
    thread_func thread_func;
    void *worker_context;
    bool set_affinity;
} uniform_thread_config;

typedef struct uniform_event {
    bool triggered;
    pthread_mutex_t lock;
    pthread_cond_t cond;
} uniform_event;

typedef struct uniform_stop_event {
    uniform_event stop_complete_event;
    int64_t ref_count;
} uniform_stop_event;

void uniform_lock_init(uniform_lock *lock, bool lock_free);

uint32_t get_proc_id(void);

bidirect_list_entry *uniform_list_remove_head(bidirect_list_entry *list_head);

bool uniform_is_list_empty(const bidirect_list_entry *list_head);

void uniform_memory_pool_init(uint32_t size, uniform_memory_pool *pool, bool lock_free);

void uniform_event_uninit(uniform_event *event);

void uniform_memory_pool_uninit(uniform_memory_pool *pool);

uint64_t get_thread_id(void);

uint32_t get_processors_count(void);

uint32_t get_current_proc(void);

int uniform_thread_create(uniform_thread_config *config, uniform_thread *thread);

void uniform_thread_wait(const uniform_thread *thread);

void uniform_event_init(uniform_event *event);

void uniform_event_trigger(uniform_event *event);

void uniform_event_wait(uniform_event *event);

void bidirect_list_init(bidirect_list_entry *head);

bool bidirect_list_is_empty(const bidirect_list_entry *head);

void bidirect_list_insert_end(bidirect_list_entry *head, bidirect_list_entry *element);

bidirect_list_entry *bidirect_list_pop_pront(bidirect_list_entry *head);

void bidirect_list_remove_entry(bidirect_list_entry *element);

void platform_init(void);

void uniform_init_stop_event(uniform_stop_event *stop_event);

void uniform_uninit_stop_event(uniform_stop_event *stop_event);

void uniform_add_stop_reference(uniform_stop_event *stop_event);

bool uniform_sub_stop_reference(uniform_stop_event *stop_event);

void uniform_release_stop_reference(uniform_stop_event *stop_event);

void uniform_wait_stop_event(uniform_stop_event *stop_event, uint32_t wait_seconds);

static inline uniform_list_entry *uniform_pop_entry(uniform_list_entry *head)
{
    uniform_list_entry *next_entry = head->next;
    if (next_entry != NULL) {
        head->next = next_entry->next;
    }
    return next_entry;
}

static inline void uniform_push_entry(uniform_list_entry *head, uniform_list_entry *element)
{
    element->next = head->next;
    head->next = element;
}

static inline void *uniform_alloc(size_t length)
{
    if (length > 0) {
        return malloc(length);
    }
    return NULL;
}

static inline void uniform_free(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    free(ptr);
}

static inline void *uniform_memory_pool_system_alloc(uniform_memory_pool *pool)
{
    void *element = uniform_alloc(pool->element_size);
    if (element != NULL) {
        UNIFORM_LOCK_ACQUIRE(&pool->lock);
        ++pool->in_use_size;
        UNIFORM_LOCK_RELEASE(&pool->lock);
    }
    return element;
}

static inline void *uniform_memory_pool_alloc(uniform_memory_pool *pool)
{
    void *element = NULL;

    UNIFORM_LOCK_ACQUIRE(&pool->lock);
    if (pool->pool_size > 0) {
        element = uniform_pop_entry(&pool->head);
        pool->pool_size--;
        ++pool->in_use_size;
    }
    UNIFORM_LOCK_RELEASE(&pool->lock);

    return element != NULL ? element : uniform_memory_pool_system_alloc(pool);
}

void uniform_memory_pool_clean_up_excess_entry(uniform_memory_pool *pool);

static inline void uniform_memory_pool_free(uniform_memory_pool *pool, void *entry)
{
    UNIFORM_LOCK_ACQUIRE(&pool->lock);
    uniform_push_entry(&pool->head, (uniform_list_entry *)entry);
    pool->pool_size++;
    if (--pool->in_use_size == 0) {
        uniform_memory_pool_clean_up_excess_entry(pool);
    }
    UNIFORM_LOCK_RELEASE(&pool->lock);
}

#ifdef __cplusplus
}
#endif

#endif