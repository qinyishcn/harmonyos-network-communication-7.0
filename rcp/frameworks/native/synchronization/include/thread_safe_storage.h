/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_THREAD_SAFE_STORAGE_H
#define REMOTE_COMMUNICATION_THREAD_SAFE_STORAGE_H

#include <mutex>
#include <queue>
#include <utility>
#include <vector>

#include "manual_reset_event.h"
#include "spinlock_mutex.h"

namespace OHOS::NetStackExt::Synchronization {

template <typename T> class ThreadSafeStorage {
public:
    void Push(const T &element);
    std::vector<T> Flush();
    std::vector<T> PopAll();
    [[nodiscard]] bool IsEmpty() const;
    [[nodiscard]] ManualResetEvent &GetSyncEvent();

    ThreadSafeStorage() = default;
    ~ThreadSafeStorage() = default;

    ThreadSafeStorage(const ThreadSafeStorage<T> &) = delete;
    ThreadSafeStorage(ThreadSafeStorage<T> &&) = delete;
    ThreadSafeStorage<T> &operator=(const ThreadSafeStorage<T> &) = delete;
    ThreadSafeStorage<T> &operator=(ThreadSafeStorage<T> &&) = delete;

private:
    std::mutex queueMutex_;
    std::queue<T> queue_;
    ManualResetEvent syncEvent_;
};

template <typename T> ManualResetEvent &ThreadSafeStorage<T>::GetSyncEvent()
{
    return syncEvent_;
}

template <typename T> void ThreadSafeStorage<T>::Push(const T &element)
{
    std::lock_guard lock(queueMutex_);
    queue_.push(element);
    syncEvent_.Set();
}

template <typename T> std::vector<T> ThreadSafeStorage<T>::PopAll()
{
    std::vector<T> elementsToReturn;
    std::lock_guard lock(queueMutex_);

    while (!queue_.empty()) {
        elementsToReturn.push_back(std::move(queue_.front()));
        queue_.pop();
    }

    return elementsToReturn;
}

template <typename T> std::vector<T> ThreadSafeStorage<T>::Flush()
{
    std::vector<T> elementsToReturn;
    std::lock_guard lock(queueMutex_);

    while (!queue_.empty()) {
        elementsToReturn.push_back(std::move(queue_.front()));
        queue_.pop();
    }

    syncEvent_.Reset();
    return elementsToReturn;
}

template <typename T> bool ThreadSafeStorage<T>::IsEmpty() const
{
    std::lock_guard lock(queueMutex_);
    return queue_.empty();
}

} // namespace OHOS::NetStackExt::Synchronization

#endif // REMOTE_COMMUNICATION_THREAD_SAFE_STORAGE_H
