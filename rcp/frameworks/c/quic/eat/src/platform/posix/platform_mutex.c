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

#include "platform_mutex.h"
#include "log.h"
#include "clock.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_COMMON

void EAT_LockLogFatal(const char *action, int error)
{
    EAT_LOG_FATAL("%s error %d", action, error);
}

PlatThread PlatThreadSelf()
{
    return pthread_self();
}

int PlatMutexInit(PlatMutex *mtx, bool lockFree)
{
    mtx->lockFree = lockFree;
    if (lockFree) {
        return 0;
    }
    int ret;
    if ((ret = pthread_mutex_init(&mtx->mutex, NULL)) != 0) {
        EAT_LOG_FATAL("pthread_mutex_init error : %d", ret);
    }
    return ret;
}

void PlatMutexDestroy(PlatMutex *mtx)
{
    if (mtx->lockFree) {
        return;
    }
    int ret;
    if ((ret = pthread_mutex_destroy(&mtx->mutex)) != 0) {
        EAT_LOG_FATAL("pthread_mutex_destroy error : %d", ret);
    }
}

void PlatMutexLock(PlatMutex *mtx)
{
    if (mtx->lockFree) {
        return;
    }
    int ret;
    if ((ret = pthread_mutex_lock(&mtx->mutex)) != 0) {
        EAT_LOG_FATAL("pthread_mutex_lock error : %d", ret);
    }
}

int PlatMutexTryLock(PlatMutex *mtx)
{
    if (mtx->lockFree) {
        return 0;
    }
    int ret;
    // EBUSY means locked by others, should not FATAL log
    if ((ret = pthread_mutex_trylock(&mtx->mutex)) != 0 && ret != EBUSY) {
        EAT_LOG_FATAL("pthread_mutex_unlock error : %d", ret);
    }
    return ret;
}

void PlatMutexUnlock(PlatMutex *mtx)
{
    if (mtx->lockFree) {
        return;
    }
    int ret;
    if ((ret = pthread_mutex_unlock(&mtx->mutex)) != 0) {
        EAT_LOG_FATAL("pthread_mutex_unlock error : %d", ret);
    }
}

int PlatEventInit(PlatEvent *event)
{
    int ret = pthread_mutex_init(&event->mutex, NULL);
    if (ret != 0) {
        EAT_LOG_FATAL("pthread_mutex_init error : %d", ret);
    }

    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&event->cond, &attr);
    pthread_condattr_destroy(&attr);
    event->signaled = false;
    return 0;
}

int PlatEventSend(PlatEvent *event)
{
    int ret = pthread_mutex_lock(&event->mutex);
    if (ret != 0) {
        return ret;
    }
    event->signaled = true;
    pthread_cond_broadcast(&event->cond);
    (void)pthread_mutex_unlock(&event->mutex);
    return 0;
}

int PlatEventBlockRecv(PlatEvent *event)
{
    int ret = pthread_mutex_lock(&event->mutex);
    if (ret != 0) {
        return ret;
    }
    while (!event->signaled) {
        pthread_cond_wait(&event->cond, &event->mutex);
    }
    (void)pthread_mutex_unlock(&event->mutex);
    return 0;
}

void PlatEventBlockWaitRecv(PlatEvent *event, uint64_t deltaUs)
{
    struct timespec ts = {0, 0};

    EAT_GetAbsoluteTime(deltaUs, &ts);
    (void)pthread_mutex_lock(&event->mutex);
    while (!event->signaled) {
        int ret = pthread_cond_timedwait(&event->cond, &event->mutex, &ts);
        if (ret == ETIMEDOUT) {
            break;
        }
    }
    event->signaled = false;
    (void)pthread_mutex_unlock(&event->mutex);
}

int PlatEventDestroy(PlatEvent *event)
{
    pthread_cond_destroy(&event->cond);
    (void)pthread_mutex_destroy(&event->mutex);
    return 0;
}

void PlatEventRefInit(PlatEventRef *eventRef)
{
    atomic_init(&eventRef->refCount, 1);
    (void)PlatEventInit(&eventRef->event);
}

void PlatEventRefAcquire(PlatEventRef *eventRef)
{
    atomic_fetch_add(&eventRef->refCount, 1);
}

void PlatEventRefRelease(PlatEventRef *eventRef)
{
    if (atomic_load(&eventRef->refCount) <= 0) {
        return;
    }
    atomic_fetch_sub(&eventRef->refCount, 1);
    int refCount = atomic_load(&eventRef->refCount);
    if (refCount == 0) {
        (void)PlatEventSend(&eventRef->event);
    }
}
void PlatEventRefReleaseAndWait(PlatEventRef *eventRef)
{
    if (atomic_load(&eventRef->refCount) <= 0) {
        return;
    }
    atomic_fetch_sub(&eventRef->refCount, 1);
    if (atomic_load(&eventRef->refCount) != 0) {
        (void)PlatEventBlockRecv(&eventRef->event);
    }
}

void PlatEventRefDestroy(PlatEventRef *eventRef)
{
    (void)PlatEventDestroy(&eventRef->event);
}