#pragma once

#include <algorithm>
#include <vector>

namespace ps {

// One "recipe". Reactant particle types (listed by id; repeat an id to require
// several of that type) must come within `radius` of each other, then with
// probability derived from `chance` and the reactants' kinetic energy they are
// consumed and replaced by the `outputs` product particles.
//
// A recipe with a single input models spontaneous decay (no partner needed):
// the lone particle transforms on its own, its speed feeding the probability.
struct Reaction {
    std::vector<int> inputs;   // reactant type ids (multiplicity by repetition)
    std::vector<int> outputs;  // product type ids
    float radius = 25.0f;      // proximity required (ignored for single-input decay)
    float chance = 0.5f;       // base probability per opportunity, per frame
    float energyBias = 0.0f;   // kinetic-energy influence: >0 favours fast, <0 slow
    bool enabled = true;

    bool is_decay() const { return inputs.size() == 1; }
};

// A collection of recipes plus a couple of convenience queries.
struct ReactionSet {
    std::vector<Reaction> items;

    bool empty() const { return items.empty(); }

    bool any_enabled() const {
        // Empty outputs are allowed: that recipe annihilates its reactants.
        for (const auto& r : items)
            if (r.enabled && !r.inputs.empty()) return true;
        return false;
    }

    // Largest radius among enabled multi-input recipes (drives the reaction grid).
    float max_collision_radius() const {
        float m = 0.0f;
        for (const auto& r : items)
            if (r.enabled && r.inputs.size() > 1) m = std::max(m, r.radius);
        return m;
    }
};

// Probability that a recipe fires, given the reactant group's mean normalised
// kinetic energy (speed^2 / maxSpeed^2, in ~[0,1]). Clamped to a valid range.
inline float reaction_probability(const Reaction& r, float normKineticEnergy) {
    const float p = r.chance * (1.0f + r.energyBias * normKineticEnergy);
    return std::clamp(p, 0.0f, 1.0f);
}

} // namespace ps
