#include "core/Boundary.hpp"
#include "test_framework.hpp"

using ps::apply_boundary;
using ps::BoundaryMode;
using ps::Vec2;

TEST(boundary_wrap_left_and_right) {
    Vec2 p{-5.0f, 50.0f}, v{-1.0f, 0.0f};
    apply_boundary(BoundaryMode::Wrap, 100.0f, 100.0f, p, v);
    CHECK_NEAR(p.x, 95.0, 1e-4);
    CHECK_NEAR(v.x, -1.0, 1e-6);  // wrap preserves velocity

    Vec2 q{105.0f, 50.0f}, w{1.0f, 0.0f};
    apply_boundary(BoundaryMode::Wrap, 100.0f, 100.0f, q, w);
    CHECK_NEAR(q.x, 5.0, 1e-4);
}

TEST(boundary_wrap_handles_large_overshoot) {
    Vec2 p{-250.0f, 50.0f}, v{0.0f, 0.0f};
    apply_boundary(BoundaryMode::Wrap, 100.0f, 100.0f, p, v);
    CHECK(p.x >= 0.0f && p.x < 100.0f);
    CHECK_NEAR(p.x, 50.0, 1e-3);  // -250 mod 100 == 50
}

TEST(boundary_bounce_reflects_velocity) {
    Vec2 p{-10.0f, 50.0f}, v{-3.0f, 0.0f};
    apply_boundary(BoundaryMode::Bounce, 100.0f, 100.0f, p, v);
    CHECK_NEAR(p.x, 10.0, 1e-4);   // reflected back inside
    CHECK_NEAR(v.x, 3.0, 1e-6);    // velocity flipped
}

TEST(boundary_clamp_stops_at_wall) {
    Vec2 p{120.0f, 50.0f}, v{5.0f, 0.0f};
    apply_boundary(BoundaryMode::Clamp, 100.0f, 100.0f, p, v);
    CHECK_NEAR(p.x, 100.0, 1e-4);
    CHECK_NEAR(v.x, 0.0, 1e-6);    // outward velocity zeroed
}

TEST(boundary_clamp_keeps_inward_velocity) {
    Vec2 p{-5.0f, 50.0f}, v{4.0f, 0.0f};  // outside left, moving right (inward)
    apply_boundary(BoundaryMode::Clamp, 100.0f, 100.0f, p, v);
    CHECK_NEAR(p.x, 0.0, 1e-4);
    CHECK_NEAR(v.x, 4.0, 1e-6);    // inward velocity preserved
}

TEST(boundary_absorb_flags_out_of_bounds) {
    Vec2 p{150.0f, 50.0f}, v{1.0f, 1.0f};
    const bool absorbed = apply_boundary(BoundaryMode::Absorb, 100.0f, 100.0f, p, v);
    CHECK(absorbed);

    Vec2 q{50.0f, 50.0f}, w{1.0f, 1.0f};
    const bool inside = apply_boundary(BoundaryMode::Absorb, 100.0f, 100.0f, q, w);
    CHECK(!inside);
}
