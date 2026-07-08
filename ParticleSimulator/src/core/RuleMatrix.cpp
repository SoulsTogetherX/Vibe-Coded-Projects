#include "core/RuleMatrix.hpp"

#include <algorithm>
#include <random>

namespace ps {

void RuleMatrix::resize(int numTypes) {
    if (numTypes < 0) numTypes = 0;
    num_types_ = numTypes;
    const std::size_t n = static_cast<std::size_t>(numTypes) * numTypes;
    attract_.assign(n, 0.0f);
    radius_.assign(n, 0.0f);
}

float RuleMatrix::max_radius() const {
    float m = 0.0f;
    for (float r : radius_) m = std::max(m, r);
    return m;
}

void RuleMatrix::randomize(uint32_t seed, float minRadius, float maxRadius) {
    // A fixed generator + seed makes rule sets fully reproducible for debugging.
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> attr(-1.0f, 1.0f);
    std::uniform_real_distribution<float> rad(minRadius, maxRadius);
    for (std::size_t i = 0; i < attract_.size(); ++i) {
        attract_[i] = attr(rng);
        radius_[i] = rad(rng);
    }
}

} // namespace ps
