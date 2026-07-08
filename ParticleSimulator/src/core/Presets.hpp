#pragma once

#include <array>
#include <cstdint>

#include "core/RuleMatrix.hpp"

namespace ps {

// Named rule presets that fill a RuleMatrix for the current type count. These
// give the user recognisable starting behaviours without hand-tuning.
enum class Preset { Random, Clusters, Chase, Symmetry, Count };

inline const char* preset_name(Preset p) {
    switch (p) {
        case Preset::Random:   return "Random";
        case Preset::Clusters: return "Clusters";
        case Preset::Chase:    return "Chase";
        case Preset::Symmetry: return "Symmetry";
        default:               return "?";
    }
}

// Applies `preset` to `rules` using `seed` for any randomness, with radii in
// [minR, maxR].
inline void apply_preset(Preset preset, RuleMatrix& rules, std::uint32_t seed,
                         float minR, float maxR) {
    const int n = rules.num_types();
    if (n <= 0) return;
    const float midR = 0.5f * (minR + maxR);

    switch (preset) {
        case Preset::Random:
            rules.randomize(seed, minR, maxR);
            break;

        case Preset::Clusters:
            // Same-type attracts, different-type mildly repels -> blobs form.
            for (int a = 0; a < n; ++a)
                for (int b = 0; b < n; ++b)
                    rules.set(a, b, (a == b) ? 0.9f : -0.3f, midR);
            break;

        case Preset::Chase:
            // Each type chases the next and flees the previous -> moving trains.
            for (int a = 0; a < n; ++a) {
                for (int b = 0; b < n; ++b) rules.set(a, b, 0.0f, midR);
                rules.set(a, (a + 1) % n, 1.0f, maxR);           // chase next
                rules.set(a, (a + n - 1) % n, -0.6f, midR);      // flee previous
                rules.set(a, a, 0.4f, minR);                     // slight cohesion
            }
            break;

        case Preset::Symmetry: {
            // Symmetric random: rule(a,b) == rule(b,a). Tends toward stable
            // lattice-like structures.
            rules.randomize(seed, minR, maxR);
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                    rules.set(b, a, rules.attraction(a, b), rules.radius(a, b));
            break;
        }
        default:
            break;
    }
}

} // namespace ps
