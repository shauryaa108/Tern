#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace tern {

// Fixed set of worker threads fed by a BOUNDED queue.
// try_submit() never blocks: it returns false when the queue is full so the
// caller can shed load (the server answers 503) instead of growing without limit.
class ThreadPool {
public:
    ThreadPool(size_t workers, size_t max_queue);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    bool try_submit(std::function<void()> task);

    // Stop accepting work, run what is already queued, join all workers.
    void shutdown();

    size_t queue_depth() const;
    size_t worker_count() const { return worker_count_; }

private:
    void worker_loop();

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<std::function<void()>> queue_;
    std::vector<std::thread> threads_;
    size_t max_queue_;
    size_t worker_count_;
    bool stopping_ = false;
};

}  // namespace tern
