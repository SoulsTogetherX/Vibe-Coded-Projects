# FRONTEND — Rendering, UI, and Interaction Requirements

This file defines how the simulator should be presented to the user.

## Rendering requirements
- Particle rendering must be GPU-driven
- Rendering should handle many particles efficiently
- The renderer should be decoupled from simulation state management
- Prefer a modern GPU API path that fits the existing project, such as OpenGL, Vulkan, DirectX, Metal, or another compatible abstraction already in use
- The renderer should draw particles as points, sprites, or instanced quads depending on performance and visual quality needs

## Visual requirements
- Each particle color/type must be visibly distinct
- Particle motion should be easy to observe
- Optional effects may include:
  - glow
  - trails
  - size variation
  - alpha fading
- Visual design should remain readable even at high particle counts

## UI requirements
The frontend should expose controls for:
- Starting / pausing the simulation
- Stepping one frame at a time
- Resetting / clearing particles
- Changing particle counts
- Editing rule strengths and ranges
- Switching presets
- Toggling debug overlays
- Adjusting rendering quality / density

## Interaction requirements
- Users should be able to spawn particles interactively
- Users should be able to choose particle color/type before spawning
- Mouse or pointer controls should feel immediate
- Keyboard shortcuts are encouraged for common actions
- UI actions should update the simulation without requiring restarts when possible

## Debug display requirements
- Show FPS or frame time
- Show simulation update time
- Show thread usage / threading mode when useful
- Show current preset or active rule set
- Provide a way to inspect particle type definitions

## Frontend architecture guidance
- Keep rendering code separate from simulation logic
- Keep input handling separate from both
- Maintain a clear interface between simulation data and GPU buffers
- Avoid putting rule logic inside rendering code
- Prefer explicit update stages:
  1. handle input
  2. update simulation
  3. transfer render data
  4. draw frame

## UX priorities
- Immediate feedback
- Simple defaults
- Easy inspection of the simulation state
- Minimal clutter unless debug mode is enabled
- Smooth performance over decorative complexity

This file should guide all UI and rendering implementation decisions.
