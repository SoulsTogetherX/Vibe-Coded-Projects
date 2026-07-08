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

TEST(sim_reaction_transforms_types) {
    SimConfig cfg = base_config();
    cfg.particleCount = 0;
    cfg.typeCount = 3;
    Simulation sim(cfg);
    for (int a = 0; a < 3; ++a)      // neutral rules: isolate the reaction
        for (int b = 0; b < 3; ++b) sim.rules().set(a, b, 0.0f, 0.0f);

    auto& p = sim.particles();
    for (int i = 0; i < 50; ++i) {   // 50 adjacent A/B pairs
        p.add({100.0f + i * 3.0f, 100.0f}, {0.0f, 0.0f}, 0);
        p.add({101.0f + i * 3.0f, 100.0f}, {0.0f, 0.0f}, 1);
    }
    // A + B -> C, certain, within radius 5.
    sim.reactions().items.push_back({{0, 1}, {2}, 5.0f, 1.0f, 0.0f, true});

    sim.step();

    int c0 = 0, c1 = 0, c2 = 0;
    const auto& q = sim.particles();
    for (int i = 0; i < q.size(); ++i) {
        if (q.type[i] == 0) ++c0; else if (q.type[i] == 1) ++c1; else if (q.type[i] == 2) ++c2;
    }
    CHECK(sim.reactions_last_frame() > 0);
    CHECK(c2 > 0);          // C produced
    CHECK(c0 < 50);         // A consumed
    CHECK(c1 < 50);         // B consumed
}

TEST(sim_decay_reduces_and_replaces) {
    SimConfig cfg = base_config();
    cfg.particleCount = 0;
    cfg.typeCount = 2;
    Simulation sim(cfg);
    auto& p = sim.particles();
    for (int i = 0; i < 100; ++i) p.add({50.0f, 50.0f + i}, {0.0f, 0.0f}, 0);
    // Type 0 decays into a single type-1 particle, certainly.
    sim.reactions().items.push_back({{0}, {1}, 0.0f, 1.0f, 0.0f, true});
    sim.step();
    const auto& q = sim.particles();
    int c1 = 0;
    for (int i = 0; i < q.size(); ++i) if (q.type[i] == 1) ++c1;
    CHECK(c1 == 100);                  // all decayed to type 1
    CHECK(sim.particle_count() == 100);
}

TEST(sim_reactions_deterministic_and_thread_invariant) {
    auto build = [](unsigned threads) {
        SimConfig cfg = base_config();
        cfg.typeCount = 4;
        cfg.threads = threads;
        Simulation s(cfg);
        s.reactions().items.push_back({{0, 1}, {2}, 20.0f, 0.3f, 1.0f, true});
        s.reactions().items.push_back({{3}, {0}, 0.0f, 0.02f, 0.5f, true});
        return s;
    };
    Simulation a = build(1);
    Simulation b = build(8);
    for (int i = 0; i < 40; ++i) { a.step(); b.step(); }
    CHECK(a.particle_count() == b.particle_count());
    CHECK_MSG(snapshot(a) == snapshot(b),
              "reactions must be deterministic and thread-count invariant");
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
