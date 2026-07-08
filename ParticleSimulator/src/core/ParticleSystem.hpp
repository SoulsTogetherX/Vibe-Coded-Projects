#pragma once

#include <cstdint>
#include <vector>

#include "core/Vec2.hpp"

namespace ps {

// Structure-of-Arrays storage for all live particles. Parallel arrays keep the
// hot fields (positions) contiguous and cache-friendly, and let the renderer
// upload a tightly packed position/type stream to the GPU.
//
// This is a plain data container: it owns state and offers spawn/remove/clear
// helpers, but the physics lives in Simulation.
class ParticleSystem {
public:
    std::vector<float> posX;
    std::vector<float> posY;
    std::vector<float> velX;
    std::vector<float> velY;
    std::vector<int32_t> type;

    int size() const { return static_cast<int>(posX.size()); }
    bool empty() const { return posX.empty(); }

    void clear() {
        posX.clear();
        posY.clear();
        velX.clear();
        velY.clear();
        type.clear();
    }

    void reserve(int n) {
        posX.reserve(n);
        posY.reserve(n);
        velX.reserve(n);
        velY.reserve(n);
        type.reserve(n);
    }

    // Appends a particle and returns its index.
    int add(Vec2 pos, Vec2 vel, int typeId) {
        posX.push_back(pos.x);
        posY.push_back(pos.y);
        velX.push_back(vel.x);
        velY.push_back(vel.y);
        type.push_back(typeId);
        return size() - 1;
    }

    // O(1) swap-remove; invalidates the last index by moving it into `i`.
    void remove_at(int i) {
        const int last = size() - 1;
        if (i < 0 || i > last) return;
        posX[i] = posX[last];
        posY[i] = posY[last];
        velX[i] = velX[last];
        velY[i] = velY[last];
        type[i] = type[last];
        posX.pop_back();
        posY.pop_back();
        velX.pop_back();
        velY.pop_back();
        type.pop_back();
    }
};

} // namespace ps
