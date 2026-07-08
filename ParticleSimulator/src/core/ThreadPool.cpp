#include "core/ThreadPool.hpp"

#include <algorithm>

namespace ps {

ThreadPool::ThreadPool(unsigned concurrency) {
    if (concurrency == 0) {
        concurrency = std::max(1u, std::thread::hardware_concurrency());
    }
    // Spawn concurrency-1 background workers; the caller is the final worker.
    const unsigned workers = concurrency - 1;
    workers_.reserve(workers);
    for (unsigned i = 0; i < workers; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lk(m_);
        stop_ = true;
        ++generation_;
    }
    cv_start_.notify_all();
    for (auto& t : workers_) {
        if (t.joinable()) t.join();
    }
}

void ThreadPool::run_tasks() {
    for (;;) {
        const std::size_t i = next_.fetch_add(1, std::memory_order_relaxed);
        if (i >= total_tasks_) break;
        (*fn_)(ranges_[i].first, ranges_[i].second);
        const std::size_t d = done_.fetch_add(1, std::memory_order_acq_rel) + 1;
        if (d == total_tasks_) {
            std::lock_guard<std::mutex> lk(m_);
            cv_done_.notify_all();
        }
    }
}

void ThreadPool::worker_loop() {
    std::uint64_t my_gen = 0;
    for (;;) {
        std::unique_lock<std::mutex> lk(m_);
        cv_start_.wait(lk, [&] { return stop_ || generation_ != my_gen; });
        if (stop_) return;
        my_gen = generation_;
        lk.unlock();
        run_tasks();
    }
}

void ThreadPool::parallel_for(int count, const std::function<void(int, int)>& fn) {
    if (count <= 0) return;

    // Build contiguous chunks: one per participating thread (extra chunks are
    // fine and improve balance, but one-per-thread keeps overhead minimal).
    const unsigned participants = concurrency();
    int chunk = (count + static_cast<int>(participants) - 1) / static_cast<int>(participants);
    if (chunk < 1) chunk = 1;

    ranges_.clear();
    for (int s = 0; s < count; s += chunk) {
        ranges_.emplace_back(s, std::min(s + chunk, count));
    }
    total_tasks_ = ranges_.size();

    // Single-threaded fast path: no workers, run inline.
    if (workers_.empty()) {
        for (const auto& r : ranges_) fn(r.first, r.second);
        return;
    }

    {
        std::lock_guard<std::mutex> lk(m_);
        fn_ = &fn;
        next_.store(0, std::memory_order_relaxed);
        done_.store(0, std::memory_order_relaxed);
        ++generation_;
    }
    cv_start_.notify_all();

    // The caller pitches in as a worker.
    run_tasks();

    // Wait for every chunk (including those grabbed by background workers).
    std::unique_lock<std::mutex> lk(m_);
    cv_done_.wait(lk, [&] { return done_.load(std::memory_order_acquire) == total_tasks_; });
    fn_ = nullptr;
}

} // namespace ps
