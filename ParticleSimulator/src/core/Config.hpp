#pragma once

#include <cstdint>
#include <string>

#include "core/Boundary.hpp"
#include "core/RuleMatrix.hpp"

namespace ps {

// All runtime-tunable simulation parameters. Rendering/UI-only settings live
// elsewhere; this is the authoritative description of the *physics*.
struct SimConfig {
    float worldWidth = 1200.0f;
    float worldHeight = 800.0f;
    int typeCount = 5;
    int particleCount = 3000;

    BoundaryMode boundary = BoundaryMode::Wrap;

    float dt = 0.015f;        // base timestep (seconds)
    float timeScale = 1.0f;   // multiplies dt; 0 pauses integration
    float friction = 0.10f;   // fraction of velocity shed per step (0..1)
    float forceScale = 40.0f; // interaction force -> acceleration multiplier
    float beta = 0.30f;       // repulsion-zone fraction of each pair's radius
    float maxSpeed = 400.0f;  // velocity magnitude clamp (world units/sec)

    // Approximate force mode: a Barnes-Hut quadtree summarises distant clusters
    // by their per-type centre of mass instead of iterating every particle.
    // Trades a little accuracy for a large speedup in dense/clustered scenes;
    // nearby particles are still evaluated exactly.
    bool approximate = false;
    // Barnes-Hut opening angle. 0 = fully exact (slow); larger = more
    // aggregation / faster / less accurate. ~1.0 balances speed and fidelity;
    // push toward 1.5-2.0 for maximum speed in very dense scenes.
    float theta = 1.0f;

    unsigned threads = 0;     // 0 = auto (hardware_concurrency)
    std::uint32_t seed = 1337;

    // Range used when randomising rule radii.
    float minRuleRadius = 30.0f;
    float maxRuleRadius = 90.0f;
};

// Serialises the config and rule matrix to a small human-readable text format.
std::string serialize_config(const SimConfig& cfg, const RuleMatrix& rules);

// Parses text produced by serialize_config. Unknown keys and blank/comment
// (`#`) lines are ignored. Returns false only on structurally broken input.
bool parse_config(const std::string& text, SimConfig& outCfg, RuleMatrix& outRules);

// File helpers. Return false on I/O failure.
bool save_config_file(const std::string& path, const SimConfig& cfg, const RuleMatrix& rules);
bool load_config_file(const std::string& path, SimConfig& outCfg, RuleMatrix& outRules);

// Maps a boundary name ("wrap"/"bounce"/"clamp"/"absorb") to the enum.
// Returns false if the name is unrecognised.
bool parse_boundary(const std::string& name, BoundaryMode& out);

} // namespace ps
