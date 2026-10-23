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

#ifndef PLATFORM_MUTEX_H
#define PLATFORM_MUTEX_H

#ifndef __cplusplus
#include <stdatomic.h>
#else
#include <atomic>
#define _Atomic(X) std::atomic<X>
#endif
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <errno.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#define memory_barrier() __sync_synchronize()

typedef pthread_t PlatThread;

PlatThread PlatThreadSelf();

typedef struct PlatMutex {
    pthread_mutex_t mutex;
    bool lockFree;
} PlatMutex;

int PlatMutexInit(PlatMutex *mtx, bool lockFree);

void PlatMutexDestroy(PlatMutex *mtx);

void PlatMutexLock(PlatMutex *mtx);

int PlatMutexTryLock(PlatMutex *mtx);

void PlatMutexUnlock(PlatMutex *mtx);

typedef struct PlatEvent {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    volatile bool signaled;
} PlatEvent;

int PlatEventInit(PlatEvent *event);

int PlatEventSend(PlatEvent *event);

int PlatEventBlockRecv(PlatEvent *event);

void PlatEventBlockWaitRecv(PlatEvent *event, uint64_t deltaUs);

int PlatEventDestroy(PlatEvent *event);

typedef struct PlatEventRef {
    PlatEvent event;
#ifndef __cplusplus
    atomic_int refCount;
#else
    std::atomic_int refCount;
#endif
} PlatEventRef;

void PlatEventRefInit(PlatEventRef *eventRef);
void PlatEventRefAcquire(PlatEventRef *eventRef);
void PlatEventRefRelease(PlatEventRef *eventRef);
void PlatEventRefReleaseAndWait(PlatEventRef *eventRef);
void PlatEventRefDestroy(PlatEventRef *eventRef);

void EAT_LockLogFatal(const char *action, int error);

typedef struct PlatSpinLock {
    pthread_spinlock_t spinlock;
    bool lockFree;
} PlatSpinLock;

static inline void EAT_LockInit(PlatSpinLock *lock, bool lockFree)
{
    lock->lockFree = lockFree;
    if (lockFree) {
        return;
    }
    int ret = pthread_spin_init(&lock->spinlock, PTHREAD_PROCESS_PRIVATE);
    if (ret != 0) {
        EAT_LockLogFatal("EAT lock init", ret);
    }
}

static inline void EAT_LockUninit(PlatSpinLock *lock)
{
    if (lock->lockFree) {
        return;
    }
    int ret = pthread_spin_destroy(&lock->spinlock);
    if (ret != 0) {
        EAT_LockLogFatal("EAT lock uninit", ret);
    }
}

static inline void EAT_LockAcquire(PlatSpinLock *lock)
{
    if (lock->lockFree) {
        return;
    }
    int ret = pthread_spin_lock(&lock->spinlock);
    if (ret != 0) {
        EAT_LockLogFatal("EAT lock acquire", ret);
    }
}

static inline void EAT_LockTryAcquire(PlatSpinLock *lock)
{
    if (lock->lockFree) {
        return;
    }

    int ret = pthread_spin_trylock(&lock->spinlock);
    if (ret != 0 && ret != EBUSY) {
        EAT_LockLogFatal("EAT lock try acquire", ret);
    }
}

static inline void EAT_LockRelease(PlatSpinLock *lock)
{
    if (lock->lockFree) {
        return;
    }
    int ret = pthread_spin_unlock(&lock->spinlock);
    if (ret != 0) {
        EAT_LockLogFatal("EAT lock release", ret);
    }
}


#ifdef __cplusplus
}
#endif

#endif  // PLATFORM_MUTEX_H
