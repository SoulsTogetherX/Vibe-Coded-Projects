#include "core/Simulation.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

// Cell-sorted reordering of particle state before the force loop, so neighbour
// reads stream contiguous memory. On by default; set to 0 to benchmark the
// naive scattered-gather path (used to validate the optimisation).
#ifndef PS_REORDER
#define PS_REORDER 1
#endif

namespace ps {

namespace {
double ms_since(std::chrono::steady_clock::time_point t0) {
    const auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
} // namespace

void Simulation::set_config(const SimConfig& cfg) {
    const int oldTypes = static_cast<int>(types_.size());
    cfg_ = cfg;
    if (cfg_.typeCount < 1) cfg_.typeCount = 1;

    // Rebuild the type palette if the count changed.
    if (cfg_.typeCount != oldTypes) {
        types_.resize(cfg_.typeCount);
        for (int i = 0; i < cfg_.typeCount; ++i) types_[i] = default_type(i);
        // Resize rules to match; new entries default to neutral (0).
        RuleMatrix resized(cfg_.typeCount);
        const int keep = std::min(cfg_.typeCount, rules_.num_types());
        for (int a = 0; a < keep; ++a)
            for (int b = 0; b < keep; ++b)
                resized.set(a, b, rules_.attraction(a, b), rules_.radius(a, b));
        rules_ = std::move(resized);
    }

    ensure_pool();
}

void Simulation::ensure_pool() {
    unsigned want = cfg_.threads;
    if (want == 0) want = std::max(1u, std::thread::hardware_concurrency());
    if (!pool_ || want != pool_concurrency_) {
        pool_ = std::make_unique<ThreadPool>(want);
        pool_concurrency_ = pool_->concurrency();
    }
}

void Simulation::randomize_rules() {
    rules_.resize(cfg_.typeCount);
    rules_.randomize(cfg_.seed, cfg_.minRuleRadius, cfg_.maxRuleRadius);
}

void Simulation::spawn_random(int count) {
    std::uniform_real_distribution<float> ux(0.0f, cfg_.worldWidth);
    std::uniform_real_distribution<float> uy(0.0f, cfg_.worldHeight);
    std::uniform_int_distribution<int> ut(0, std::max(0, cfg_.typeCount - 1));
    particles_.reserve(particles_.size() + count);
    for (int i = 0; i < count; ++i) {
        particles_.add({ux(rng_), uy(rng_)}, {0.0f, 0.0f}, ut(rng_));
    }
}

void Simulation::reset() {
    particles_.clear();
    rng_.seed(cfg_.seed);  // deterministic particle layout for a given seed
    spawn_random(cfg_.particleCount);
    stats_.frame = 0;
}

void Simulation::spawn_at(Vec2 center, int typeId, int count, float spread) {
    if (cfg_.typeCount <= 0) return;
    typeId = std::clamp(typeId, 0, cfg_.typeCount - 1);
    std::uniform_real_distribution<float> off(-spread, spread);
    particles_.reserve(particles_.size() + count);
    for (int i = 0; i < count; ++i) {
        Vec2 p{center.x + off(rng_), center.y + off(rng_)};
        p.x = std::clamp(p.x, 0.0f, cfg_.worldWidth);
        p.y = std::clamp(p.y, 0.0f, cfg_.worldHeight);
        particles_.add(p, {0.0f, 0.0f}, typeId);
    }
}

int Simulation::erase_near(Vec2 center, float radius) {
    const float r2 = radius * radius;
    int removed = 0;
    for (int i = particles_.size() - 1; i >= 0; --i) {
        const float dx = particles_.posX[i] - center.x;
        const float dy = particles_.posY[i] - center.y;
        if (dx * dx + dy * dy <= r2) {
            particles_.remove_at(i);
            ++removed;
        }
    }
    return removed;
}

void Simulation::step() {
    const auto tStep = std::chrono::steady_clock::now();
    const int n = particles_.size();
    stats_.threads = pool_ ? static_cast<int>(pool_->concurrency()) : 1;
    if (n == 0) {
        stats_.updateMs = ms_since(tStep);
        stats_.gridMs = 0.0;
        stats_.forcesMs = 0.0;
        return;
    }

    // Cell size must be at least the largest interaction radius so a 3x3 cell
    // block contains every possible neighbour.
    const float rmax = std::max(1.0f, rules_.max_radius());
    const bool wrap = cfg_.boundary == BoundaryMode::Wrap;

    const auto tGrid = std::chrono::steady_clock::now();
    grid_.configure(cfg_.worldWidth, cfg_.worldHeight, rmax, wrap);
    grid_.build(particles_.posX, particles_.posY);

#if PS_REORDER
    // Reorder the live state into cell-sorted order. After this, the particles
    // of any grid cell occupy a contiguous index range, so the neighbour loop
    // below streams sequential memory instead of chasing scattered indices --
    // the key win when particles pile into dense clusters. Correctness is
    // unaffected: it is a permutation, and the force summation order stays
    // deterministic (fixed cell order, ascending slot within a cell).
    const auto& order = grid_.sorted();
    rPosX_.resize(n); rPosY_.resize(n);
    rVelX_.resize(n); rVelY_.resize(n);
    rType_.resize(n);
    for (int k = 0; k < n; ++k) {
        const int src = order[k];
        rPosX_[k] = particles_.posX[src];
        rPosY_[k] = particles_.posY[src];
        rVelX_[k] = particles_.velX[src];
        rVelY_[k] = particles_.velY[src];
        rType_[k] = particles_.type[src];
    }
#endif
    stats_.gridMs = ms_since(tGrid);

    nextPosX_.resize(n);
    nextPosY_.resize(n);
    nextVelX_.resize(n);
    nextVelY_.resize(n);
    alive_.assign(n, 1);

    const int T = std::max(1, cfg_.typeCount);
    const bool approximate = cfg_.approximate;

    // Approximate mode: build per-cell, per-type centroid+count aggregates so
    // neighbouring cells can be summarised instead of iterated particle by
    // particle. Built single-threaded (O(n)) to keep the float sums, and thus
    // the whole step, bit-for-bit deterministic and thread-count invariant.
    if (approximate) {
        const int cells = grid_.num_cells();
        aggX_.assign(static_cast<std::size_t>(cells) * T, 0.0f);
        aggY_.assign(static_cast<std::size_t>(cells) * T, 0.0f);
        aggN_.assign(static_cast<std::size_t>(cells) * T, 0);
        for (int k = 0; k < n; ++k) {
            const float x = rPosX_[k], y = rPosY_[k];
            int t = rType_[k];
            if (t < 0 || t >= T) t = 0;
            const int cell = grid_.cell_index(grid_.cell_col(x), grid_.cell_row(y));
            const std::size_t idx = static_cast<std::size_t>(cell) * T + t;
            aggX_[idx] += x;
            aggY_[idx] += y;
            aggN_[idx] += 1;
        }
    }

    // Snapshot config into locals for the hot loop.
    const float ww = cfg_.worldWidth;
    const float hh = cfg_.worldHeight;
    const float dtEff = cfg_.dt * cfg_.timeScale;
    const float beta = cfg_.beta;
    const float fscale = cfg_.forceScale;
    const float friction = std::clamp(cfg_.friction, 0.0f, 1.0f);
    const float retain = 1.0f - friction;
    const float maxSpeed = cfg_.maxSpeed;
    const BoundaryMode boundary = cfg_.boundary;

#if PS_REORDER
    // Read from the reordered (contiguous-per-cell) buffers.
    const float* px = rPosX_.data();
    const float* py = rPosY_.data();
    const float* vx = rVelX_.data();
    const float* vy = rVelY_.data();
    const std::int32_t* ty = rType_.data();
#else
    // Naive path: read directly from the (unsorted) live arrays.
    const float* px = particles_.posX.data();
    const float* py = particles_.posY.data();
    const float* vx = particles_.velX.data();
    const float* vy = particles_.velY.data();
    const std::int32_t* ty = particles_.type.data();
#endif

    const auto tForces = std::chrono::steady_clock::now();
    pool_->parallel_for(n, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const float xi = px[i];
            const float yi = py[i];
            const int ti = ty[i];
            float fx = 0.0f, fy = 0.0f;

            auto accumulate = [&](int j) {
                if (j == i) return;
                float dx = px[j] - xi;
                float dy = py[j] - yi;
                if (wrap) {
                    if (dx >  ww * 0.5f) dx -= ww; else if (dx < -ww * 0.5f) dx += ww;
                    if (dy >  hh * 0.5f) dy -= hh; else if (dy < -hh * 0.5f) dy += hh;
                }
                const int tj = ty[j];
                const float rmaxPair = rules_.radius(ti, tj);
                if (rmaxPair <= 0.0f) return;
                const float r2 = dx * dx + dy * dy;
                if (r2 >= rmaxPair * rmaxPair) return;
                const float r = std::sqrt(r2);
                if (r < 1e-6f) return;  // coincident: no direction
                const float a = rules_.attraction(ti, tj);
                const float fmag = interaction_force(r, rmaxPair, a, beta);
                const float inv = 1.0f / r;
                fx += fmag * dx * inv;
                fy += fmag * dy * inv;
            };

            // Force from an aggregate of `count` particles of type tj at their
            // centroid -- one evaluation stands in for the whole group.
            auto accumulate_agg = [&](float cx, float cy, int tj, int count) {
                float dx = cx - xi;
                float dy = cy - yi;
                if (wrap) {
                    if (dx >  ww * 0.5f) dx -= ww; else if (dx < -ww * 0.5f) dx += ww;
                    if (dy >  hh * 0.5f) dy -= hh; else if (dy < -hh * 0.5f) dy += hh;
                }
                const float rmaxPair = rules_.radius(ti, tj);
                if (rmaxPair <= 0.0f) return;
                const float r2 = dx * dx + dy * dy;
                if (r2 >= rmaxPair * rmaxPair) return;
                const float r = std::sqrt(r2);
                if (r < 1e-6f) return;
                const float a = rules_.attraction(ti, tj);
                const float fmag = interaction_force(r, rmaxPair, a, beta) * static_cast<float>(count);
                const float inv = 1.0f / r;
                fx += fmag * dx * inv;
                fy += fmag * dy * inv;
            };

#if PS_REORDER
            const int c0 = grid_.cell_col(xi);
            const int r0 = grid_.cell_row(yi);
            if (approximate) {
                const int myCell = grid_.cell_index(c0, r0);
                grid_.for_neighbor_cells_indexed(c0, r0, [&](int cell, int nb, int ne) {
                    if (cell == myCell) {
                        for (int j = nb; j < ne; ++j) accumulate(j);  // own cell: exact
                    } else {
                        const std::size_t base = static_cast<std::size_t>(cell) * T;
                        for (int t = 0; t < T; ++t) {
                            const int cnt = aggN_[base + t];
                            if (cnt <= 0) continue;
                            accumulate_agg(aggX_[base + t] / cnt, aggY_[base + t] / cnt, t, cnt);
                        }
                    }
                });
            } else {
                grid_.for_neighbor_cells(c0, r0, [&](int nb, int ne) {
                    for (int j = nb; j < ne; ++j) accumulate(j);
                });
            }
#else
            (void)accumulate_agg;
            grid_.for_neighbors(xi, yi, accumulate);
#endif

            // Semi-implicit integration with velocity damping.
            float nvx = vx[i] * retain + fx * fscale * dtEff;
            float nvy = vy[i] * retain + fy * fscale * dtEff;

            const float sp2 = nvx * nvx + nvy * nvy;
            if (sp2 > maxSpeed * maxSpeed && sp2 > 0.0f) {
                const float s = maxSpeed / std::sqrt(sp2);
                nvx *= s;
                nvy *= s;
            }

            Vec2 p{xi + nvx * dtEff, yi + nvy * dtEff};
            Vec2 v{nvx, nvy};
            const bool absorbed = apply_boundary(boundary, ww, hh, p, v);

            nextPosX_[i] = p.x;
            nextPosY_[i] = p.y;
            nextVelX_[i] = v.x;
            nextVelY_[i] = v.y;
            alive_[i] = absorbed ? 0u : 1u;
        }
    });
    stats_.forcesMs = ms_since(tForces);

    // Commit the integrated result into the live state.
    std::swap(particles_.posX, nextPosX_);
    std::swap(particles_.posY, nextPosY_);
    std::swap(particles_.velX, nextVelX_);
    std::swap(particles_.velY, nextVelY_);
#if PS_REORDER
    // The result is in reordered order; adopt the matching reordered types.
    std::swap(particles_.type, rType_);
#endif

    // Absorb boundary: compact out dead particles (rare path).
    if (boundary == BoundaryMode::Absorb) {
        int w = 0;
        for (int i = 0; i < n; ++i) {
            if (!alive_[i]) continue;
            if (w != i) {
                particles_.posX[w] = particles_.posX[i];
                particles_.posY[w] = particles_.posY[i];
                particles_.velX[w] = particles_.velX[i];
                particles_.velY[w] = particles_.velY[i];
                particles_.type[w] = particles_.type[i];
            }
            ++w;
        }
        particles_.posX.resize(w);
        particles_.posY.resize(w);
        particles_.velX.resize(w);
        particles_.velY.resize(w);
        particles_.type.resize(w);
    }

    ++stats_.frame;
    stats_.updateMs = ms_since(tStep);
}

} // namespace ps
