#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#include "core/BarnesHutTree.hpp"
#include "test_framework.hpp"

using ps::BarnesHutTree;

namespace {
struct Cloud {
    std::vector<float> x, y;
    std::vector<std::int32_t> t;
};
Cloud make_cloud(int n, int types, std::uint32_t seed, float w, float h) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> ux(0, w), uy(0, h);
    std::uniform_int_distribution<int> ut(0, types - 1);
    Cloud c;
    for (int i = 0; i < n; ++i) {
        c.x.push_back(ux(rng));
        c.y.push_back(uy(rng));
        c.t.push_back(ut(rng));
    }
    return c;
}
} // namespace

TEST(bh_theta0_visits_every_particle_once) {
    const int n = 500;
    Cloud c = make_cloud(n, 3, 7, 200.0f, 200.0f);
    BarnesHutTree tree;
    tree.build(c.x.data(), c.y.data(), c.t.data(), n, 3, 200.0f, 200.0f);

    std::vector<int> visits(n, 0);
    int aggCalls = 0;
    // theta = 0 never approximates; radius covers the whole world -> no pruning.
    tree.query(100.0f, 100.0f, 0.0f, 10000.0f, false, 200.0f, 200.0f,
               [&](int j) { visits[j] += 1; },
               [&](float, float, int, int) { ++aggCalls; });

    CHECK(aggCalls == 0);  // theta 0 => pure exact traversal
    for (int i = 0; i < n; ++i) CHECK_MSG(visits[i] == 1, "each particle visited exactly once");
}

TEST(bh_theta0_covers_all_in_range) {
    const int n = 800;
    Cloud c = make_cloud(n, 4, 21, 300.0f, 300.0f);
    BarnesHutTree tree;
    tree.build(c.x.data(), c.y.data(), c.t.data(), n, 4, 300.0f, 300.0f);

    const float qx = 150.0f, qy = 150.0f, R = 40.0f;
    std::vector<char> visited(n, 0);
    tree.query(qx, qy, 0.0f, R, false, 300.0f, 300.0f,
               [&](int j) { visited[j] = 1; },
               [&](float, float, int, int) {});

    // Every particle within R of the query must have been visited (the caller
    // does the precise per-pair distance test; the tree must not omit any).
    for (int i = 0; i < n; ++i) {
        const float dx = c.x[i] - qx, dy = c.y[i] - qy;
        if (dx * dx + dy * dy < R * R) CHECK(visited[i]);
    }
}

TEST(bh_aggregates_conserve_counts) {
    // With a large theta and a distant query, the root is approximated: the sum
    // of aggregate counts across types must equal the particle total.
    const int n = 400;
    Cloud c = make_cloud(n, 3, 5, 100.0f, 100.0f);
    BarnesHutTree tree;
    tree.build(c.x.data(), c.y.data(), c.t.data(), n, 3, 100.0f, 100.0f);

    int totalCounted = 0;
    // Query far away so the whole tree opens at the root; huge radius avoids
    // range pruning.
    tree.query(100000.0f, 100000.0f, 100.0f, 1e12f, false, 100.0f, 100.0f,
               [&](int) { CHECK(false); /* should not reach leaves */ },
               [&](float, float, int, int count) { totalCounted += count; });
    CHECK(totalCounted == n);
}

TEST(bh_empty_is_safe) {
    BarnesHutTree tree;
    std::vector<float> e;
    std::vector<std::int32_t> et;
    tree.build(e.data(), e.data(), et.data(), 0, 3, 100.0f, 100.0f);
    CHECK(tree.empty());
    int calls = 0;
    tree.query(0, 0, 1.0f, 10.0f, false, 100.0f, 100.0f,
               [&](int) { ++calls; }, [&](float, float, int, int) { ++calls; });
    CHECK(calls == 0);
}
