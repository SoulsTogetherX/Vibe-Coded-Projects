#pragma once

#include <string>
#include <vector>

#include "core/Config.hpp"
#include "core/ParticleType.hpp"
#include "core/RuleMatrix.hpp"

namespace ps {

// A preset captures everything that defines a simulation's *behaviour and look*
// -- particle types (colours/sizes), the rule matrix, and the physics feel --
// but not the environment (particle count, world size, thread count, seed),
// which belongs to the running session. Presets are stored as human-readable
// JSON so they can be shared and hand-edited.
struct PresetData {
    std::string name;
    SimConfig cfg;                     // behaviour fields overwritten; rest kept
    RuleMatrix rules;
    std::vector<ParticleType> types;
};

// Serialises the current types/rules/physics to a JSON preset document.
std::string preset_to_json(const std::string& name, const SimConfig& cfg,
                           const RuleMatrix& rules,
                           const std::vector<ParticleType>& types);

// Parses a JSON preset. `base` supplies the environment fields (world size,
// particle count, threads, seed) that presets do not carry; behaviour fields in
// `out.cfg` are taken from the document. Returns false (with *err set, if
// provided) on malformed input.
bool preset_from_json(const std::string& text, const SimConfig& base,
                      PresetData& out, std::string* err = nullptr);

bool save_preset_file(const std::string& path, const std::string& name,
                      const SimConfig& cfg, const RuleMatrix& rules,
                      const std::vector<ParticleType>& types);

bool load_preset_file(const std::string& path, const SimConfig& base,
                      PresetData& out, std::string* err = nullptr);

} // namespace ps
