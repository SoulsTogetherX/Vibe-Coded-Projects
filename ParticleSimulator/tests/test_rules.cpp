#include "core/RuleMatrix.hpp"
#include "test_framework.hpp"

using ps::interaction_force;
using ps::RuleMatrix;

TEST(force_is_zero_beyond_radius) {
    CHECK_NEAR(interaction_force(100.0f, 50.0f, 1.0f, 0.3f), 0.0, 1e-6);
    CHECK_NEAR(interaction_force(50.0f, 50.0f, 1.0f, 0.3f), 0.0, 1e-6);  // r == rmax
}

TEST(force_is_repulsive_in_core) {
    const float rmax = 100.0f, beta = 0.3f;
    // Inside the repulsion zone (r/rmax < beta) force is negative regardless of
    // the (positive) attraction coefficient.
    CHECK(interaction_force(1.0f, rmax, 1.0f, beta) < 0.0f);
    CHECK(interaction_force(10.0f, rmax, 1.0f, beta) < 0.0f);
    // Approaches -1 near the centre.
    CHECK_NEAR(interaction_force(0.5f, rmax, 1.0f, beta), 0.5f / (beta * rmax) - 1.0f, 1e-4);
}

TEST(force_sign_follows_attraction_in_tent) {
    const float rmax = 100.0f, beta = 0.3f;
    const float rMid = 0.5f * (beta + 1.0f) * rmax;  // peak of the tent
    CHECK(interaction_force(rMid, rmax, 1.0f, beta) > 0.0f);   // attract
    CHECK(interaction_force(rMid, rmax, -1.0f, beta) < 0.0f);  // repel
    // At the peak the magnitude equals the attraction coefficient.
    CHECK_NEAR(interaction_force(rMid, rmax, 0.8f, beta), 0.8, 1e-4);
}

TEST(rulematrix_set_get_and_asymmetry) {
    RuleMatrix m(3);
    CHECK(m.num_types() == 3);
    m.set(0, 1, 0.5f, 40.0f);
    m.set(1, 0, -0.5f, 20.0f);  // asymmetric on purpose
    CHECK_NEAR(m.attraction(0, 1), 0.5, 1e-6);
    CHECK_NEAR(m.radius(0, 1), 40.0, 1e-6);
    CHECK_NEAR(m.attraction(1, 0), -0.5, 1e-6);
    CHECK_NEAR(m.radius(1, 0), 20.0, 1e-6);
    CHECK_NEAR(m.max_radius(), 40.0, 1e-6);
}

TEST(rulematrix_randomize_is_reproducible) {
    RuleMatrix a(4), b(4), c(4);
    a.randomize(123, 10.0f, 50.0f);
    b.randomize(123, 10.0f, 50.0f);   // same seed -> identical
    c.randomize(999, 10.0f, 50.0f);   // different seed -> should differ

    CHECK(a.attraction_data() == b.attraction_data());
    CHECK(a.radius_data() == b.radius_data());
    CHECK(a.attraction_data() != c.attraction_data());

    // Radii stay within the requested range.
    for (float r : a.radius_data()) CHECK(r >= 10.0f && r <= 50.0f);
    for (float v : a.attraction_data()) CHECK(v >= -1.0f && v <= 1.0f);
}

TEST(rulematrix_resize_clears) {
    RuleMatrix m(2);
    m.set(0, 0, 1.0f, 10.0f);
    m.resize(3);
    CHECK(m.num_types() == 3);
    CHECK_NEAR(m.attraction(0, 0), 0.0, 1e-6);  // cleared
    CHECK_NEAR(m.max_radius(), 0.0, 1e-6);
}
