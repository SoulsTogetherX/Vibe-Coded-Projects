#include "core/Vec2.hpp"
#include "test_framework.hpp"

using ps::Vec2;

TEST(vec2_arithmetic) {
    Vec2 a{1.0f, 2.0f};
    Vec2 b{3.0f, -1.0f};
    CHECK((a + b) == Vec2(4.0f, 1.0f));
    CHECK((a - b) == Vec2(-2.0f, 3.0f));
    CHECK((a * 2.0f) == Vec2(2.0f, 4.0f));
    CHECK((2.0f * a) == Vec2(2.0f, 4.0f));

    Vec2 c = a;
    c += b;
    CHECK(c == Vec2(4.0f, 1.0f));
}

TEST(vec2_geometry) {
    Vec2 a{3.0f, 4.0f};
    CHECK_NEAR(ps::length_sq(a), 25.0, 1e-6);
    CHECK_NEAR(ps::length(a), 5.0, 1e-6);
    CHECK_NEAR(ps::dot(a, Vec2(1.0f, 0.0f)), 3.0, 1e-6);

    Vec2 n = ps::normalized(a);
    CHECK_NEAR(ps::length(n), 1.0, 1e-6);
}

TEST(vec2_normalize_zero_is_safe) {
    Vec2 z = ps::normalized(Vec2(0.0f, 0.0f));
    CHECK(z == Vec2(0.0f, 0.0f));
}
