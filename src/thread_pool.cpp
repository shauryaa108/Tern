#include "thread_pool.hpp"

#include <exception>

#include "logger.hpp"

namespace tern {

ThreadPool::ThreadPool(size_t workers, size_t max_queue)
    : max_queue_(max_queue), worker_count_(workers == 0 ? 1 : workers) {
    threads_.reserve(worker_count_);
    for (size_t i = 0; i < worker_count_; ++i) {
        threads_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() { shutdown(); }

bool ThreadPool::try_submit(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_ || queue_.size() >= max_queue_) return false;
        queue_.push(std::move(task));
    }
    cv_.notify_one();
    return true;
}

void ThreadPool::shutdown() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    cv_.notify_all();
    for (std::thread& t : threads_) {
        if (t.joinable()) t.join();
    }
    threads_.clear();
}

size_t ThreadPool::queue_depth() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

void ThreadPool::worker_loop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty()) return;  // stopping and drained
            task = std::move(queue_.front());
            queue_.pop();
        }
        try {
            task();
        } catch (const std::exception& e) {
            Logger::error(std::string("task threw: ") + e.what());
        } catch (...) {
            Logger::error("task threw an unknown exception");
        }
    }
}

}  // namespace tern
