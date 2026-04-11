/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_SPINLOCK_MUTEX_H
#define REMOTE_COMMUNICATION_SPINLOCK_MUTEX_H

namespace OHOS::NetStackExt::Synchronization {
struct SpinlockMutex {
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    SpinlockMutex() = default;

    void lock()
    {
        while (flag.test_and_set(std::memory_order_acquire))
            ;
    }

    void unlock()
    {
        flag.clear(std::memory_order_release);
    }
};
} // namespace OHOS::NetStackExt::Synchronization
#endif // REMOTE_COMMUNICATION_SPINLOCK_MUTEX_H
