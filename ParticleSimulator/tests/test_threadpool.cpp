#include <atomic>
#include <numeric>
#include <vector>

#include "core/ThreadPool.hpp"
#include "test_framework.hpp"

using ps::ThreadPool;

TEST(threadpool_covers_every_index_once) {
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        ThreadPool pool(threads);
        const int n = 1000;
        std::vector<int> visits(n, 0);
        // Ranges are contiguous and disjoint, so writing visits[i] is race-free.
        pool.parallel_for(n, [&](int begin, int end) {
            for (int i = begin; i < end; ++i) visits[i] += 1;
        });
        for (int i = 0; i < n; ++i) {
            CHECK_MSG(visits[i] == 1, "index visited exactly once");
        }
    }
}

TEST(threadpool_handles_small_and_odd_counts) {
    ThreadPool pool(8);
    for (int n : {0, 1, 3, 7, 13}) {
        std::atomic<int> sum{0};
        pool.parallel_for(n, [&](int begin, int end) {
            for (int i = begin; i < end; ++i) sum.fetch_add(i, std::memory_order_relaxed);
        });
        const int expected = n > 0 ? (n - 1) * n / 2 : 0;
        CHECK(sum.load() == expected);
    }
}

TEST(threadpool_reusable_across_calls) {
    ThreadPool pool(4);
    long long total = 0;
    for (int call = 0; call < 100; ++call) {
        std::vector<int> v(200, 0);
        pool.parallel_for(200, [&](int b, int e) {
            for (int i = b; i < e; ++i) v[i] = call;
        });
        total += std::accumulate(v.begin(), v.end(), 0LL);
    }
    // Sum over calls: 200 * (0+1+...+99)
    CHECK(total == 200LL * (99 * 100 / 2));
}

TEST(threadpool_result_independent_of_thread_count) {
    // Compute a per-index deterministic value; result must not depend on how
    // the range was partitioned across threads.
    auto run = [](unsigned threads) {
        ThreadPool pool(threads);
        std::vector<double> out(500, 0.0);
        pool.parallel_for(500, [&](int b, int e) {
            for (int i = b; i < e; ++i) out[i] = std::sqrt(double(i)) * 2.0;
        });
        return out;
    };
    CHECK(run(1) == run(6));
}
