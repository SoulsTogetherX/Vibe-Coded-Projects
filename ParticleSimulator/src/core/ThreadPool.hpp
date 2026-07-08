#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace ps {

// A persistent fork-join thread pool specialised for parallel_for over an
// index range. Workers are created once and reused every frame to avoid
// per-frame thread-creation overhead. The calling thread participates as one
// of the workers, so a requested concurrency of N spawns N-1 background
// threads. Ranges are contiguous and assigned by a monotonic counter, which
// keeps each particle owned by exactly one thread (no write races) while still
// balancing load if chunks finish at different times.
class ThreadPool {
public:
    // `concurrency` = desired number of participating threads (including the
    // caller). 0 or 1 means fully single-threaded (work runs inline).
    explicit ThreadPool(unsigned concurrency = 0);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Number of participating threads (background workers + the caller).
    unsigned concurrency() const { return static_cast<unsigned>(workers_.size()) + 1; }

    // Splits [0, count) into contiguous chunks and invokes fn(begin, end) for
    // each chunk across the pool. Blocks until every chunk has completed.
    void parallel_for(int count, const std::function<void(int, int)>& fn);

private:
    void worker_loop();
    void run_tasks();

    std::vector<std::thread> workers_;
    std::mutex m_;
    std::condition_variable cv_start_;
    std::condition_variable cv_done_;
    bool stop_ = false;
    std::uint64_t generation_ = 0;

    const std::function<void(int, int)>* fn_ = nullptr;
    std::vector<std::pair<int, int>> ranges_;
    std::atomic<std::size_t> next_{0};
    std::atomic<std::size_t> done_{0};
    std::size_t total_tasks_ = 0;
};

} // namespace ps
