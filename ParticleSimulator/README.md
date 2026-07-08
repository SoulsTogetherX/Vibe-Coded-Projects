# Particle Simulator

A high-performance 2D **particle-life** simulator in C++: colored particle
types attract/repel each other through a configurable rule matrix, updated in
parallel across threads with a spatial grid for O(n) neighbor lookup, and
rendered on the GPU with an interactive Dear ImGui control panel.

## Features

- **Particle-life physics** — an asymmetric NxN rule matrix (attraction +
  interaction radius per type pair) with a universal short-range repulsion core.
- **Parallel updates** — a persistent fork-join thread pool. The update is a
  two-phase read/write so results are **bit-identical regardless of thread
  count** (verified by tests).
- **O(n) neighbors** — a CSR uniform spatial grid with optional toroidal wrap.
  Particle state is reordered into cell-sorted order each step so neighbour
  reads stream contiguous memory — ~20% faster in dense/clustered scenes
  (toggle with `-DPS_REORDER=0` to benchmark the naive path).
- **Optional Barnes-Hut mode** — a per-type-centre-of-mass quadtree summarises
  distant clusters (nearby particles stay exact), with a `theta` opening-angle
  accuracy knob. **2–7× faster** in dense scenes; still fully deterministic and
  thread-count invariant. Toggle in the GUI ("Physics → Approximate forces") or
  `--approx 1 [--theta 1.0]` headless.
- **Boundaries** — wrap, bounce, clamp, absorb.
- **GPU rendering** — instanced, soft-glow quads via a single draw call
  (OpenGL 3.3), fully decoupled from simulation state.
- **Interactive GUI** — play/pause/step/reset/clear, live physics tuning, a
  rule-matrix editor, built-in presets (Random / Clusters / Chase / Symmetry),
  editable type colours/names, mouse spawn/erase, a color legend, and a
  debug/timing overlay. Every slider has an attached reset-to-default button and
  accepts an exact typed value (double-click or Ctrl+click).
- **Alchemy / reactions** — define "recipes": several particle types that meet
  in proximity are consumed and replaced by product particles (1 reactant =
  spontaneous decay; 0 products = annihilation). Firing probability is a base
  chance modulated by the reactants' **kinetic energy** with a tunable bias, so
  fast or slow particles can be favoured. Products conserve momentum. Built-in
  reaction presets (Fusion / Decay chain / Predator-prey / Annihilation) and a
  randomiser are one click away. Runs as a deterministic single-threaded pass
  (reproducible, thread-count invariant), edited live in the GUI, and saved in
  the JSON presets alongside rules and physics.
- **Custom presets** — export/import your own types + rules + physics +
  reactions as human-readable, hand-editable **JSON**.
- **Single-file build** — `-DPS_STATIC=ON` produces a self-contained
  `ps_gui.exe` (no MSYS2/GLFW/GLEW DLLs needed).

## Layout

```
src/core/      headless simulation library (ps_core) — no GPU dependency
src/app/       headless CLI driver / benchmark (ps_headless)
src/app_gui/   OpenGL + ImGui application (ps_gui)
tests/         unit / integration / concurrency tests (ps_tests)
third_party/   vendored Dear ImGui
prompts/       project directives (MAIN / FEATURES / FRONTEND / TESTING)
```

Core modules: `Vec2`, `Boundary`, `RuleMatrix`, `SpatialGrid`, `ThreadPool`,
`ParticleSystem` (SoA), `ParticleType`, `Config`, `Simulation`.

## Build (Windows, MSYS2 UCRT64)

Toolchain: MSYS2 UCRT64 g++, CMake, Ninja. The GUI needs GLFW + GLEW
(`pacman -S mingw-w64-ucrt-x86_64-glfw mingw-w64-ucrt-x86_64-glew`) and Dear
ImGui vendored at `third_party/imgui`.

```sh
export PATH="/c/msys64/ucrt64/bin:$PATH"

# Core + tests + headless driver:
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Add the GPU/GUI application:
cmake -S . -B build -G Ninja -DPS_BUILD_APP=ON
cmake --build build

# Single self-contained executable (no MSYS2 DLLs required at runtime):
cmake -S . -B build_static -G Ninja -DPS_BUILD_APP=ON -DPS_STATIC=ON
cmake --build build_static     # -> build_static/src/app_gui/ps_gui.exe
```

Build options: `PS_BUILD_TESTS` (default ON), `PS_BUILD_APP` (default OFF),
`PS_STATIC` (default OFF), and the `-DPS_REORDER=0` compile define to disable
the cache-locality reordering for benchmarking.

## Run

```sh
./build/ps_tests.exe                       # run the test suite (34 tests)
./build/ps_headless.exe --particles 20000 --frames 300 --threads 0
./build/src/app_gui/ps_gui.exe             # interactive GUI
./build/src/app_gui/ps_gui.exe --selftest  # headless render smoke test
```

Headless flags: `--particles N`, `--frames N`, `--types N`, `--threads N`
(0 = auto), `--seed N`, `--boundary wrap|bounce|clamp|absorb`.

## Controls (GUI)

| Input | Action |
|-------|--------|
| Left click / drag | Spawn particles of the selected type |
| Right click / drag | Erase nearby particles |
| Scroll wheel | Zoom the view toward the cursor (clamped to the world) |
| Ctrl + scroll | Zoom the GUI / interface scale |
| Middle-mouse drag | Pan the view |
| Space | Play / pause |
| S | Step one frame |
| F | Reset / fit view |
| R | Reset · C | Clear |
| 1–9 | Select spawn type |

All simulation parameters, rules, and presets are editable live in the panel.

## Testing

`ps_tests` covers vector math, rule evaluation, boundary handling, spatial-grid
correctness (including the wrap seam), Barnes-Hut tree coverage, thread-pool
coverage, config/preset round-tripping, and simulation determinism — including
the key concurrency guarantee that multi-threaded output exactly matches
single-threaded (in both exact and Barnes-Hut modes). See `prompts/TESTING.md`
for the verification protocol.

## Continuous integration

`.github/workflows/ci.yml` runs three jobs: a native **Windows/MSYS2** build +
tests, a **Linux ASan+UBSan** run, and a **Linux ThreadSanitizer** run over the
threaded workloads (the MinGW toolchain ships no sanitizer runtimes, so those
run on Linux). Enable a sanitizer build locally on a supporting toolchain with
`-DPS_SANITIZE=address,undefined` or `-DPS_SANITIZE=thread`.

> The workflow must sit at the **repository root** `.github/workflows/`. If this
> project is a subdirectory of a larger repo, move/symlink the file up and add a
> `working-directory:` to the build steps.
