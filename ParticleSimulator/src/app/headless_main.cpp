// Headless driver: runs the simulation without any GPU/GUI dependency so the
// core can be exercised, benchmarked, and verified on any machine.
//
// Usage: ps_headless [--particles N] [--frames N] [--types N] [--threads N]
//                    [--seed N] [--boundary wrap|bounce|clamp|absorb]

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "core/Presets.hpp"
#include "core/Simulation.hpp"

namespace {

int arg_int(int argc, char** argv, const char* flag, int fallback) {
    for (int i = 1; i < argc - 1; ++i)
        if (std::strcmp(argv[i], flag) == 0) return std::atoi(argv[i + 1]);
    return fallback;
}

const char* arg_str(int argc, char** argv, const char* flag, const char* fallback) {
    for (int i = 1; i < argc - 1; ++i)
        if (std::strcmp(argv[i], flag) == 0) return argv[i + 1];
    return fallback;
}

} // namespace

int main(int argc, char** argv) {
    ps::SimConfig cfg;
    cfg.particleCount = arg_int(argc, argv, "--particles", 5000);
    cfg.typeCount = arg_int(argc, argv, "--types", 5);
    cfg.threads = static_cast<unsigned>(arg_int(argc, argv, "--threads", 0));
    cfg.seed = static_cast<std::uint32_t>(arg_int(argc, argv, "--seed", 1337));
    ps::parse_boundary(arg_str(argc, argv, "--boundary", "wrap"), cfg.boundary);
    const int frames = arg_int(argc, argv, "--frames", 300);
    const char* preset = arg_str(argc, argv, "--preset", "random");
    cfg.approximate = arg_int(argc, argv, "--approx", 0) != 0;
    {
        const char* th = arg_str(argc, argv, "--theta", "");
        if (th[0]) cfg.theta = static_cast<float>(std::atof(th));
    }

    ps::Simulation sim(cfg);

    // Clustering-heavy presets are the interesting perf case (dense cells).
    if (std::strcmp(preset, "clusters") == 0)
        ps::apply_preset(ps::Preset::Clusters, sim.rules(), cfg.seed,
                         cfg.minRuleRadius, cfg.maxRuleRadius);
    else if (std::strcmp(preset, "chase") == 0)
        ps::apply_preset(ps::Preset::Chase, sim.rules(), cfg.seed,
                         cfg.minRuleRadius, cfg.maxRuleRadius);
    else if (std::strcmp(preset, "collapse") == 0) {
        // Worst case: everything strongly attracts everything at max radius, so
        // particles pile into a few very dense cells (stresses neighbour reads).
        auto& r = sim.rules();
        for (int a = 0; a < cfg.typeCount; ++a)
            for (int b = 0; b < cfg.typeCount; ++b)
                r.set(a, b, 1.0f, cfg.maxRuleRadius);
    }

    std::cout << "ParticleSimulator (headless)\n"
              << "  particles: " << sim.particle_count() << "\n"
              << "  types:     " << cfg.typeCount << "\n"
              << "  boundary:  " << ps::to_string(cfg.boundary) << "\n"
              << "  threads:   " << sim.thread_count() << "\n"
              << "  frames:    " << frames << "\n\n";

    const auto t0 = std::chrono::steady_clock::now();
    double sumUpdate = 0.0;
    double firstQuarter = 0.0, lastQuarter = 0.0;
    const int q = frames / 4;
    for (int f = 0; f < frames; ++f) {
        sim.step();
        sumUpdate += sim.stats().updateMs;
        if (q > 0 && f < q) firstQuarter += sim.stats().updateMs;
        if (q > 0 && f >= frames - q) lastQuarter += sim.stats().updateMs;
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double wall = std::chrono::duration<double, std::milli>(t1 - t0).count();

    // Checksum of final state so different runs/configs are comparable and any
    // nondeterminism shows up as a differing value.
    double checksum = 0.0;
    const auto& p = sim.particles();
    for (int i = 0; i < p.size(); ++i) checksum += p.posX[i] + p.posY[i];

    std::cout << "Done.\n"
              << "  wall time:      " << wall << " ms\n"
              << "  avg update:     " << (sumUpdate / frames) << " ms/frame\n"
              << "  first 25%:      " << (q > 0 ? firstQuarter / q : 0.0) << " ms/frame\n"
              << "  last 25%:       " << (q > 0 ? lastQuarter / q : 0.0) << " ms/frame (clustered)\n"
              << "  last grid:      " << sim.stats().gridMs << " ms\n"
              << "  last forces:    " << sim.stats().forcesMs << " ms\n"
              << "  final particles:" << sim.particle_count() << "\n"
              << "  checksum:       " << checksum << "\n";
    return 0;
}
