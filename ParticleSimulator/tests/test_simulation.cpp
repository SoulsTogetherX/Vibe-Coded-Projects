#include <cmath>
#include <vector>

#include "core/Simulation.hpp"
#include "test_framework.hpp"

using namespace ps;

namespace {
SimConfig base_config() {
    SimConfig cfg;
    cfg.worldWidth = 500.0f;
    cfg.worldHeight = 500.0f;
    cfg.typeCount = 4;
    cfg.particleCount = 800;
    cfg.seed = 2024;
    cfg.boundary = BoundaryMode::Wrap;
    return cfg;
}

// Snapshot positions for comparison.
std::vector<float> snapshot(const Simulation& s) {
    std::vector<float> out;
    const auto& p = s.particles();
    out.reserve(p.size() * 2);
    for (int i = 0; i < p.size(); ++i) {
        out.push_back(p.posX[i]);
        out.push_back(p.posY[i]);
    }
    return out;
}
} // namespace

TEST(sim_reset_spawns_requested_count) {
    Simulation sim(base_config());
    CHECK(sim.particle_count() == 800);
    sim.clear_particles();
    CHECK(sim.particle_count() == 0);
    sim.reset();
    CHECK(sim.particle_count() == 800);
}

TEST(sim_empty_world_steps_safely) {
    SimConfig cfg = base_config();
    cfg.particleCount = 0;
    Simulation sim(cfg);
    CHECK(sim.particle_count() == 0);
    for (int i = 0; i < 5; ++i) sim.step();  // must not crash / UB
    CHECK(sim.particle_count() == 0);
}

TEST(sim_is_deterministic_for_same_seed) {
    Simulation a(base_config());
    Simulation b(base_config());
    for (int i = 0; i < 50; ++i) {
        a.step();
        b.step();
    }
    CHECK(snapshot(a) == snapshot(b));
}

TEST(sim_result_independent_of_thread_count) {
    // The central concurrency guarantee: parallel updates must produce exactly
    // the same state as a single-threaded run. Each particle is owned by one
    // thread and reads from a stable buffer, so summation order is fixed.
    SimConfig single = base_config();
    single.threads = 1;
    SimConfig many = base_config();
    many.threads = 8;

    Simulation a(single);
    Simulation b(many);
    for (int i = 0; i < 60; ++i) {
        a.step();
        b.step();
    }
    CHECK(a.stats().threads == 1);
    CHECK(b.stats().threads == 8);
    CHECK_MSG(snapshot(a) == snapshot(b),
              "multi-threaded result must match single-threaded exactly");
}

TEST(sim_particles_stay_in_world_under_wrap) {
    SimConfig cfg = base_config();
    cfg.boundary = BoundaryMode::Wrap;
    Simulation sim(cfg);
    for (int i = 0; i < 100; ++i) sim.step();
    const auto& p = sim.particles();
    for (int i = 0; i < p.size(); ++i) {
        CHECK(p.posX[i] >= 0.0f && p.posX[i] < cfg.worldWidth);
        CHECK(p.posY[i] >= 0.0f && p.posY[i] < cfg.worldHeight);
    }
}

TEST(sim_spawn_and_erase) {
    SimConfig cfg = base_config();
    cfg.particleCount = 0;
    Simulation sim(cfg);
    sim.spawn_at({250.0f, 250.0f}, 0, 100, 5.0f);
    CHECK(sim.particle_count() == 100);
    const int erased = sim.erase_near({250.0f, 250.0f}, 50.0f);
    CHECK(erased == 100);          // all within spread+radius
    CHECK(sim.particle_count() == 0);
}

TEST(sim_absorb_removes_escaping_particles) {
    SimConfig cfg = base_config();
    cfg.boundary = BoundaryMode::Absorb;
    cfg.particleCount = 0;
    Simulation sim(cfg);
    // Place particles at the very edge with strong outward velocity so they
    // cross the boundary on the first step.
    auto& p = sim.particles();
    for (int i = 0; i < 10; ++i) p.add({1.0f, 1.0f}, {-500.0f, -500.0f}, 0);
    CHECK(sim.particle_count() == 10);
    sim.step();
    CHECK(sim.particle_count() < 10);  // some/all absorbed
}

TEST(sim_approximate_is_deterministic_and_thread_invariant) {
    // Approximate mode need not match exact, but it must itself be
    // deterministic and independent of thread count.
    SimConfig single = base_config();
    single.approximate = true;
    single.threads = 1;
    SimConfig many = base_config();
    many.approximate = true;
    many.threads = 8;

    Simulation a(single);
    Simulation b(many);
    for (int i = 0; i < 60; ++i) { a.step(); b.step(); }
    CHECK_MSG(snapshot(a) == snapshot(b),
              "approximate multi-threaded result must match single-threaded");
}

TEST(sim_approximate_stays_stable_and_bounded) {
    SimConfig cfg = base_config();
    cfg.approximate = true;
    cfg.boundary = BoundaryMode::Wrap;
    Simulation sim(cfg);
    for (int i = 0; i < 120; ++i) sim.step();
    CHECK(sim.particle_count() == cfg.particleCount);  // no particles lost
    const auto& p = sim.particles();
    for (int i = 0; i < p.size(); ++i) {
        CHECK(p.posX[i] >= 0.0f && p.posX[i] < cfg.worldWidth);
        CHECK(p.posY[i] >= 0.0f && p.posY[i] < cfg.worldHeight);
        CHECK(std::isfinite(p.posX[i]) && std::isfinite(p.posY[i]));  // no NaN blowup
    }
}

TEST(sim_reconfigure_type_count_keeps_running) {
    Simulation sim(base_config());
    SimConfig cfg = sim.config();
    cfg.typeCount = 7;
    sim.set_config(cfg);
    sim.randomize_rules();
    sim.reset();
    CHECK(sim.rules().num_types() == 7);
    CHECK(static_cast<int>(sim.types().size()) == 7);
    for (int i = 0; i < 10; ++i) sim.step();
    CHECK(sim.particle_count() == cfg.particleCount);
}
