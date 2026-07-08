# FEATURES — Simulation and Rule System Requirements

This file defines the feature set for the particle simulator.

## Core simulation features
- 2D particle world with position, velocity, and optionally mass / radius / lifetime
- Particle types represented by color
- Rule-driven interactions between particle types
- Continuous update loop with stable timestep handling
- Particle spawning, clearing, and reset controls
- Optional boundary behavior:
  - bounce
  - wrap
  - absorb
  - clamp

## Rule system requirements
- Rules must be configurable per color/type pair
- Rules should support attraction, repulsion, damping, and neutral behavior
- Rules must allow strength/range parameters
- Rules should be easy to serialize and reload
- The rule system should support experimentation without recompiling whenever possible

## Particle type model
Each particle type should support at least:
- Unique color
- Optional name/label
- Interaction profile against other types
- Optional visual parameters such as size or alpha

## Parallelism requirements
- Update computations should be partitionable across threads
- Threading must not introduce race conditions or nondeterministic corruption
- Shared data access should be minimized
- If a two-phase update is needed, use clearly separated read and write buffers
- Threading strategy should remain understandable and debuggable

## Performance requirements
- Avoid O(n^2) behavior where practical unless explicitly justified
- Use spatial partitioning or neighborhood reduction if particle counts demand it
- Minimize allocations during the simulation loop
- Reuse buffers and preallocate where appropriate
- Keep hot loops cache-friendly

## Configuration requirements
- Particle count
- Rule strengths and ranges
- Spawn parameters
- Simulation speed / timestep
- Thread count or threading mode
- Rendering density / point size
- Debug overlay options

## Quality requirements
- Results should be visually stable and reproducible enough for debugging
- The simulator should degrade gracefully if GPU or threading features are unavailable
- Default settings should produce a visually interesting simulation without manual tuning

## Nice-to-have features
- Preset rule profiles
- Save / load configurations
- Pause, step, and reset controls
- FPS / update timing display
- Color legend for particle types

Use this file as the source of truth for feature scope while implementing.
