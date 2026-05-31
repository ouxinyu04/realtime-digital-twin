#ifndef UPPER_MONITOR_SAFE_QUEUE_H
#define UPPER_MONITOR_SAFE_QUEUE_H

#include <condition_variable>
#include <mutex>
#include <queue>

template <typename T>
class SafeQueue {
public:
    SafeQueue() = default;
    ~SafeQueue() = default;

    SafeQueue(const SafeQueue&) = delete;
    SafeQueue& operator=(const SafeQueue&) = delete;

    void push(const T& value)
    {
        {
            // 面试考点: lock_guard 使用 RAII 自动加锁/解锁, 防止异常或提前 return 导致 mutex 未释放.
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push(value);
        }

        condition_.notify_one();
    }

    bool tryPop(T& value)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }

        value = queue_.front();
        queue_.pop();
        return true;
    }

    T waitAndPop()
    {
        // 面试考点: condition_variable 需要 unique_lock, 因为 wait 会临时释放锁并在唤醒后重新加锁.
        std::unique_lock<std::mutex> lock(mutex_);
        condition_.wait(lock, [this]() {
            return !queue_.empty();
        });

        T value = queue_.front();
        queue_.pop();
        return value;
    }

    bool empty() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

    std::size_t size() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

    void clear()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<T> emptyQueue;
        queue_.swap(emptyQueue);
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::queue<T> queue_;
};

#endif // UPPER_MONITOR_SAFE_QUEUE_H
