#pragma once

#include <string>

#include "app_gui/Camera.hpp"
#include "core/Simulation.hpp"

namespace ps {

// Presentation/interaction state owned by the app (not the simulation).
struct UiState {
    bool paused = false;
    bool stepOnce = false;      // set true to advance exactly one frame

    int spawnType = 0;          // type placed by left-click
    int brushCount = 40;        // particles spawned per click
    float brushRadius = 30.0f;  // spawn spread (world units)
    float eraseRadius = 45.0f;  // right-click erase radius

    float sizeScale = 1.6f;     // particle draw-size multiplier
    bool showDebug = true;

    Camera camera;              // pan/zoom view
    bool resetView = false;     // set by the GUI button; consumed by the app
    float uiScale = 1.0f;       // ImGui interface scale (Ctrl+scroll / slider)

    int presetIndex = 0;
    int reactionPresetIndex = 1;  // default "Fusion"
    std::string cfgPath = "particlesim.cfg";
    std::string presetName = "My Preset";     // name written into exported JSON
    std::string presetPath = "mypreset.json"; // custom-preset file path
    std::string status;                        // last save/load message
};

// Draws the full ImGui control panel and applies edits to `sim`. `fps` and
// `frameMs` feed the debug overlay.
void draw_gui(Simulation& sim, UiState& ui, float fps, double frameMs);

} // namespace ps
