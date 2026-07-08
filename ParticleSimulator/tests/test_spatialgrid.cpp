#include <algorithm>
#include <vector>

#include "core/SpatialGrid.hpp"
#include "test_framework.hpp"

using ps::SpatialGrid;

namespace {
std::vector<int> neighbors_of(const SpatialGrid& g, float x, float y) {
    std::vector<int> out;
    g.for_neighbors(x, y, [&](int j) { out.push_back(j); });
    std::sort(out.begin(), out.end());
    return out;
}
bool contains(const std::vector<int>& v, int x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}
} // namespace

TEST(grid_finds_close_excludes_far) {
    // Cell size 10 in a 100x100 world.
    std::vector<float> px = {5.0f, 12.0f, 85.0f};
    std::vector<float> py = {5.0f, 5.0f, 85.0f};
    SpatialGrid g;
    g.configure(100.0f, 100.0f, 10.0f, /*wrap=*/false);
    g.build(px, py);

    auto near0 = neighbors_of(g, 5.0f, 5.0f);
    CHECK(contains(near0, 0));   // itself
    CHECK(contains(near0, 1));   // adjacent cell
    CHECK(!contains(near0, 2));  // far corner not in 3x3 block
}

TEST(grid_every_particle_finds_itself) {
    std::vector<float> px, py;
    for (int i = 0; i < 50; ++i) {
        px.push_back(static_cast<float>((i * 7) % 100));
        py.push_back(static_cast<float>((i * 13) % 100));
    }
    SpatialGrid g;
    g.configure(100.0f, 100.0f, 10.0f, false);
    g.build(px, py);
    for (int i = 0; i < 50; ++i) {
        auto n = neighbors_of(g, px[i], py[i]);
        CHECK(contains(n, i));
    }
}

TEST(grid_wrap_crosses_seam) {
    // Two particles in opposite corners are neighbours only under wrapping.
    std::vector<float> px = {1.0f, 99.0f};
    std::vector<float> py = {1.0f, 99.0f};

    SpatialGrid wrapped;
    wrapped.configure(100.0f, 100.0f, 10.0f, /*wrap=*/true);
    wrapped.build(px, py);
    auto nw = neighbors_of(wrapped, 1.0f, 1.0f);
    CHECK(contains(nw, 1));  // seam crossed

    SpatialGrid plain;
    plain.configure(100.0f, 100.0f, 10.0f, /*wrap=*/false);
    plain.build(px, py);
    auto np = neighbors_of(plain, 1.0f, 1.0f);
    CHECK(!contains(np, 1));  // no seam
}

TEST(grid_handles_empty_and_single) {
    SpatialGrid g;
    g.configure(100.0f, 100.0f, 10.0f, false);
    std::vector<float> empty;
    g.build(empty, empty);
    auto n = neighbors_of(g, 50.0f, 50.0f);
    CHECK(n.empty());

    std::vector<float> px = {50.0f}, py = {50.0f};
    g.build(px, py);
    auto n1 = neighbors_of(g, 50.0f, 50.0f);
    CHECK(contains(n1, 0));
}
