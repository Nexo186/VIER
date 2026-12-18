// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include <algorithm>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace vier {

class ThreadPool {
public:
    explicit ThreadPool(unsigned threads = 0) {
        unsigned n = threads == 0 ? std::max(1u, std::thread::hardware_concurrency()) : threads;
        for (unsigned i = 0; i < n; ++i) workers_.emplace_back([this] { workerLoop(); });
    }
    ~ThreadPool() { shutdown(); }
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void submit(std::function<void()> fn) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) return;
            queue_.push(std::move(fn));
        }
        cv_.notify_one();
    }
    void shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) return;
            stopping_ = true;
        }
        cv_.notify_all();
        for (auto& t : workers_) if (t.joinable()) t.join();
        workers_.clear();
    }
    std::size_t pending() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }
private:
    void workerLoop() {
        while (true) {
            std::function<void()> fn;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
                if (stopping_ && queue_.empty()) return;
                if (queue_.empty()) continue;
                fn = std::move(queue_.front());
                queue_.pop();
            }
            fn();
        }
    }
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stopping_ = false;
};

} // namespace vier
