#pragma once

#include "core/Vec2.hpp"

namespace ps {

// How particles behave when they reach the edge of the world.
enum class BoundaryMode {
    Wrap,    // teleport to the opposite edge (toroidal world)
    Bounce,  // reflect velocity at the wall
    Clamp,   // stop at the wall, zeroing the outward velocity component
    Absorb   // mark for removal (handled by the caller); here we clamp+freeze
};

// Applies the boundary rule to a single particle in-place. Operates on a
// [0, width) x [0, height) world. Returns true if the particle should be
// considered "absorbed" (removed) by the caller.
//
// Header-only and branch-light so it can be called from the hot integration
// loop without a function-call barrier.
inline bool apply_boundary(BoundaryMode mode, float width, float height,
                           Vec2& pos, Vec2& vel) {
    switch (mode) {
        case BoundaryMode::Wrap: {
            // fmod keeps the position inside the world regardless of how far
            // it overshot in a single step.
            if (pos.x < 0.0f)       pos.x += width  * (1.0f + std::floor(-pos.x / width));
            if (pos.x >= width)     pos.x -= width  * std::floor(pos.x / width);
            if (pos.y < 0.0f)       pos.y += height * (1.0f + std::floor(-pos.y / height));
            if (pos.y >= height)    pos.y -= height * std::floor(pos.y / height);
            return false;
        }
        case BoundaryMode::Bounce: {
            if (pos.x < 0.0f)    { pos.x = -pos.x;                 vel.x = -vel.x; }
            if (pos.x > width)   { pos.x = 2.0f * width  - pos.x;  vel.x = -vel.x; }
            if (pos.y < 0.0f)    { pos.y = -pos.y;                 vel.y = -vel.y; }
            if (pos.y > height)  { pos.y = 2.0f * height - pos.y;  vel.y = -vel.y; }
            return false;
        }
        case BoundaryMode::Clamp: {
            if (pos.x < 0.0f)    { pos.x = 0.0f;   if (vel.x < 0.0f) vel.x = 0.0f; }
            if (pos.x > width)   { pos.x = width;  if (vel.x > 0.0f) vel.x = 0.0f; }
            if (pos.y < 0.0f)    { pos.y = 0.0f;   if (vel.y < 0.0f) vel.y = 0.0f; }
            if (pos.y > height)  { pos.y = height; if (vel.y > 0.0f) vel.y = 0.0f; }
            return false;
        }
        case BoundaryMode::Absorb: {
            const bool out = pos.x < 0.0f || pos.x > width ||
                             pos.y < 0.0f || pos.y > height;
            if (out) { vel = {0.0f, 0.0f}; }
            return out;
        }
    }
    return false;
}

inline const char* to_string(BoundaryMode m) {
    switch (m) {
        case BoundaryMode::Wrap:   return "wrap";
        case BoundaryMode::Bounce: return "bounce";
        case BoundaryMode::Clamp:  return "clamp";
        case BoundaryMode::Absorb: return "absorb";
    }
    return "unknown";
}

} // namespace ps
