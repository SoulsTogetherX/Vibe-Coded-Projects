#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace ps {

// Evaluates the scalar interaction force between two particles a distance `r`
// apart, given the pair's maximum interaction radius `rmax` and signed
// attraction coefficient `attraction` (positive = attract, negative = repel).
//
// The profile is the well-known "particle life" curve:
//   * r/rmax < beta        -> universal short-range repulsion (independent of
//                             attraction) that prevents particles overlapping.
//   * beta < r/rmax < 1     -> a tent function scaled by `attraction`.
//   * r/rmax >= 1           -> no force.
//
// Returns a signed magnitude; the caller multiplies it by the unit direction
// from the source particle toward the neighbour.
inline float interaction_force(float r, float rmax, float attraction, float beta) {
    if (rmax <= 0.0f || r >= rmax) return 0.0f;
    const float rn = r / rmax;
    if (rn < beta) {
        // Rises from -1 (full repulsion at r=0) to 0 at r/rmax = beta.
        return rn / beta - 1.0f;
    }
    // Tent: 0 at beta, peak (=attraction) at the midpoint, 0 at rmax.
    const float t = 1.0f - std::abs(2.0f * rn - 1.0f - beta) / (1.0f - beta);
    return attraction * t;
}

// A dense NxN table of interaction parameters between particle types.
// Row = the particle feeling the force, Column = the neighbour exerting it.
// Interactions are intentionally allowed to be asymmetric (A may chase B while
// B flees A), which is what produces interesting emergent behaviour.
class RuleMatrix {
public:
    RuleMatrix() = default;
    explicit RuleMatrix(int numTypes) { resize(numTypes); }

    void resize(int numTypes);
    int num_types() const { return num_types_; }

    float attraction(int a, int b) const { return attract_[index(a, b)]; }
    float radius(int a, int b) const { return radius_[index(a, b)]; }

    void set(int a, int b, float attraction, float radius) {
        attract_[index(a, b)] = attraction;
        radius_[index(a, b)] = radius;
    }
    void set_attraction(int a, int b, float v) { attract_[index(a, b)] = v; }
    void set_radius(int a, int b, float v) { radius_[index(a, b)] = v; }

    // Largest interaction radius in the table; drives the spatial grid cell size.
    float max_radius() const;

    // Fills the table with reproducible pseudo-random rules for `seed`.
    // Attractions in [-1, 1], radii in [minRadius, maxRadius].
    void randomize(uint32_t seed, float minRadius, float maxRadius);

    const std::vector<float>& attraction_data() const { return attract_; }
    const std::vector<float>& radius_data() const { return radius_; }

private:
    int index(int a, int b) const { return a * num_types_ + b; }

    int num_types_ = 0;
    std::vector<float> attract_;  // size num_types_^2
    std::vector<float> radius_;   // size num_types_^2
};

} // namespace ps
