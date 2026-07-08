#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>

#include "core/Reactions.hpp"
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

// ---------------------------------------------------------------------------
// Reaction (alchemy) presets
// ---------------------------------------------------------------------------

enum class ReactionPreset { None, Fusion, DecayChain, PredatorPrey, Annihilation, Count };

inline const char* reaction_preset_name(ReactionPreset p) {
    switch (p) {
        case ReactionPreset::None:         return "None";
        case ReactionPreset::Fusion:       return "Fusion";
        case ReactionPreset::DecayChain:   return "Decay chain";
        case ReactionPreset::PredatorPrey: return "Predator-prey";
        case ReactionPreset::Annihilation: return "Annihilation";
        default:                           return "?";
    }
}

// Replaces the reaction set with a recognisable recipe collection for `T` types.
inline void apply_reaction_preset(ReactionPreset p, ReactionSet& rs, int T,
                                  std::uint32_t /*seed*/) {
    rs.items.clear();
    if (T < 1) return;
    switch (p) {
        case ReactionPreset::None:
            break;
        case ReactionPreset::Fusion:
            // Adjacent pair fuses into the next type; fast pairs favoured.
            for (int i = 0; i < T; ++i) {
                Reaction r;
                r.inputs = {i, (i + 1) % T};
                r.outputs = {(i + 2) % T};
                r.radius = 22.0f; r.chance = 0.35f; r.energyBias = 1.5f;
                rs.items.push_back(r);
            }
            break;
        case ReactionPreset::DecayChain:
            // Each type slowly decays into the next; faster particles decay more.
            for (int i = 0; i < T; ++i) {
                Reaction r;
                r.inputs = {i};
                r.outputs = {(i + 1) % T};
                r.radius = 0.0f; r.chance = 0.01f; r.energyBias = 1.0f;
                rs.items.push_back(r);
            }
            break;
        case ReactionPreset::PredatorPrey:
            // 0 = predator, 1 = prey. Predator eats prey and multiplies, prey
            // reproduces on its own, predator occasionally starves (annihilates).
            if (T >= 2) {
                rs.items.push_back({{0, 1}, {0, 0}, 22.0f, 0.5f, 0.5f, true});
                rs.items.push_back({{1}, {1, 1}, 0.0f, 0.01f, 0.5f, true});
                rs.items.push_back({{0}, {}, 0.0f, 0.006f, -0.5f, true});
            }
            break;
        case ReactionPreset::Annihilation:
            // Pairs of types cancel out (energy-favoured).
            for (int i = 0; i + 1 < T; i += 2)
                rs.items.push_back({{i, i + 1}, {}, 25.0f, 0.4f, 1.0f, true});
            break;
        default:
            break;
    }
}

// Fills the reaction set with `count` reproducible random recipes.
inline void randomize_reactions(ReactionSet& rs, int T, std::uint32_t seed, int count) {
    rs.items.clear();
    if (T < 1) return;
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> typeD(0, T - 1);
    std::uniform_int_distribution<int> inN(1, std::min(3, T));
    std::uniform_int_distribution<int> outN(0, 2);
    std::uniform_real_distribution<float> radD(12.0f, 40.0f);
    std::uniform_real_distribution<float> chD(0.05f, 0.5f);
    std::uniform_real_distribution<float> biasD(-2.0f, 2.0f);
    for (int k = 0; k < count; ++k) {
        Reaction r;
        const int ni = inN(rng);
        for (int a = 0; a < ni; ++a) r.inputs.push_back(typeD(rng));
        const int no = outN(rng);
        for (int a = 0; a < no; ++a) r.outputs.push_back(typeD(rng));
        r.radius = radD(rng);
        r.chance = chD(rng);
        r.energyBias = biasD(rng);
        r.enabled = true;
        rs.items.push_back(r);
    }
}

} // namespace ps
