#pragma once

#include <cmath>

namespace ps {

// Minimal 2D vector used throughout the simulation.
// Kept header-only, constexpr-friendly, and free of hidden allocations so it
// can live in hot loops without overhead.
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(float s) const { return {x / s, y / s}; }

    constexpr Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(float s) { x *= s; y *= s; return *this; }

    constexpr bool operator==(const Vec2& o) const { return x == o.x && y == o.y; }
};

constexpr Vec2 operator*(float s, const Vec2& v) { return {v.x * s, v.y * s}; }

constexpr float dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }

constexpr float length_sq(const Vec2& v) { return v.x * v.x + v.y * v.y; }

inline float length(const Vec2& v) { return std::sqrt(length_sq(v)); }

// Returns the unit vector, or {0,0} if the input is (near) zero length.
inline Vec2 normalized(const Vec2& v) {
    const float len = length(v);
    if (len <= 1e-12f) return {0.0f, 0.0f};
    return {v.x / len, v.y / len};
}

} // namespace ps
