#pragma once

#include <cstdint>
#include <memory>
#include <random>
#include <vector>

#include "core/Config.hpp"
#include "core/ParticleSystem.hpp"
#include "core/ParticleType.hpp"
#include "core/RuleMatrix.hpp"
#include "core/SpatialGrid.hpp"
#include "core/ThreadPool.hpp"
#include "core/Vec2.hpp"

namespace ps {

// Per-step diagnostic timings, surfaced to the debug overlay.
struct SimStats {
    double updateMs = 0.0;   // wall time of the whole step()
    double forcesMs = 0.0;   // parallel force + integrate phase
    double gridMs = 0.0;     // spatial grid rebuild
    std::uint64_t frame = 0; // steps executed since construction
    int threads = 1;         // participating threads used this step
};

// Owns the full simulation state and drives one update step. Rendering and UI
// read from it but never mutate particle state directly during a step; all
// mutation happens through the explicit methods below. The update is a
// two-phase read/write: forces are read from the current buffers and results
// written into scratch buffers, then swapped, so parallel workers never write a
// particle another worker is reading.
class Simulation {
public:
    Simulation() { set_config(cfg_); randomize_rules(); reset(); }
    explicit Simulation(const SimConfig& cfg) {
        set_config(cfg);
        randomize_rules();
        reset();
    }

    // --- configuration -----------------------------------------------------
    // Applies a new config. Rebuilds the type palette and thread pool as
    // needed. Does not respawn particles (call reset() for that).
    void set_config(const SimConfig& cfg);
    const SimConfig& config() const { return cfg_; }
    SimConfig& mutable_config() { return cfg_; }  // caller must re-sync via set_config

    void randomize_rules();                 // reproducible from cfg_.seed
    RuleMatrix& rules() { return rules_; }
    const RuleMatrix& rules() const { return rules_; }

    const std::vector<ParticleType>& types() const { return types_; }
    std::vector<ParticleType>& types() { return types_; }

    // --- particle management ----------------------------------------------
    void reset();                           // clear + spawn cfg_.particleCount
    void clear_particles() { particles_.clear(); }
    // Spawns `count` particles of `typeId` around `center` within `spread`.
    void spawn_at(Vec2 center, int typeId, int count, float spread);
    // Removes every particle within `radius` of `center` (interactive erase).
    int erase_near(Vec2 center, float radius);

    const ParticleSystem& particles() const { return particles_; }
    ParticleSystem& particles() { return particles_; }
    int particle_count() const { return particles_.size(); }

    // Participating threads the pool will use (available before the first step).
    int thread_count() const { return pool_ ? static_cast<int>(pool_->concurrency()) : 1; }

    // --- stepping ----------------------------------------------------------
    void step();                            // advance one timestep
    const SimStats& stats() const { return stats_; }

private:
    void ensure_pool();
    void spawn_random(int count);

    SimConfig cfg_;
    RuleMatrix rules_;
    ParticleSystem particles_;
    std::vector<ParticleType> types_;

    SpatialGrid grid_;
    std::unique_ptr<ThreadPool> pool_;
    unsigned pool_concurrency_ = 0;

    std::mt19937 rng_{1337};

    // Two-phase scratch buffers (reused across steps to avoid allocations).
    // The r* buffers hold the current state reordered into cell-sorted order so
    // the force loop reads contiguous memory; the next* buffers receive the
    // integrated result (also in reordered order) before being swapped in.
    std::vector<float> rPosX_, rPosY_, rVelX_, rVelY_;
    std::vector<std::int32_t> rType_;
    std::vector<float> nextPosX_, nextPosY_, nextVelX_, nextVelY_;
    std::vector<std::uint8_t> alive_;

    // Approximate-mode per-cell, per-type force aggregates: index = cell*T + t.
    std::vector<float> aggX_, aggY_;   // summed positions
    std::vector<int> aggN_;            // particle counts

    SimStats stats_;
};

} // namespace ps
