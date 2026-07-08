#include "app_gui/Gui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "imgui.h"

#include "core/Config.hpp"
#include "core/Presets.hpp"
#include "core/PresetIO.hpp"

namespace ps {

namespace {

ImVec4 type_color(const ParticleType& t) {
    return ImVec4(t.r, t.g, t.b, 1.0f);
}

// Small square button that draws a circular "reset/refresh" arrow (independent
// of the font, so it renders identically everywhere). Returns true when clicked.
bool reset_button(const char* id) {
    ImGui::PushID(id);
    const float h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::Button("##rst", ImVec2(h, h));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reset to default");

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c(p.x + h * 0.5f, p.y + h * 0.5f);
    const float rad = h * 0.26f;
    const ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
    const float a0 = -2.1f, a1 = 2.4f;  // open circular arc (radians)
    dl->PathClear();
    dl->PathArcTo(c, rad, a0, a1, 16);
    dl->PathStroke(col, ImDrawFlags_None, 1.6f);

    // Arrowhead at the a1 end, pointing along the tangent.
    const ImVec2 tip(c.x + std::cos(a1) * rad, c.y + std::sin(a1) * rad);
    const float tang = a1 + 1.5708f;
    const float ah = h * 0.17f;
    const ImVec2 dt(std::cos(tang) * ah, std::sin(tang) * ah);
    const ImVec2 dr(std::cos(a1) * ah, std::sin(a1) * ah);
    dl->AddTriangleFilled(tip,
                          ImVec2(tip.x - dt.x - dr.x, tip.y - dt.y - dr.y),
                          ImVec2(tip.x + dt.x - dr.x, tip.y + dt.y - dr.y), col);
    ImGui::PopID();
    return clicked;
}

// Common label-column width for a group of rows = widest label + padding. Rows
// that share this value all start their slider at the same x, giving uniform
// slider widths within a section regardless of individual label lengths.
float label_col(std::initializer_list<const char*> labels) {
    float w = 0.0f;
    for (const char* l : labels) w = std::max(w, ImGui::CalcTextSize(l).x);
    return w + ImGui::GetStyle().ItemSpacing.x * 2.0f;
}

// [label (fixed column)] [slider (fills, min 60px)] [reset button]. Double-click
// or Ctrl+click the slider to type an exact value (built-in ImGui behaviour).
bool edit_float(const char* label, float* v, float lo, float hi, float def,
                const char* fmt, float labelColW) {
    ImGui::PushID(label);
    const ImGuiStyle& st = ImGui::GetStyle();
    const float h = ImGui::GetFrameHeight();
    const float startX = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    ImGui::SetCursorPosX(startX + labelColW);

    float sliderW = ImGui::GetContentRegionAvail().x - h - st.ItemSpacing.x;
    if (sliderW < 60.0f) sliderW = 60.0f;
    ImGui::SetNextItemWidth(sliderW);
    bool changed = ImGui::SliderFloat("##s", v, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine(0, st.ItemSpacing.x);
    if (reset_button("r")) { *v = def; changed = true; }
    ImGui::PopID();
    return changed;
}

bool edit_int(const char* label, int* v, int lo, int hi, int def, float labelColW) {
    ImGui::PushID(label);
    const ImGuiStyle& st = ImGui::GetStyle();
    const float h = ImGui::GetFrameHeight();
    const float startX = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    ImGui::SetCursorPosX(startX + labelColW);

    float sliderW = ImGui::GetContentRegionAvail().x - h - st.ItemSpacing.x;
    if (sliderW < 60.0f) sliderW = 60.0f;
    ImGui::SetNextItemWidth(sliderW);
    bool changed = ImGui::SliderInt("##s", v, lo, hi, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine(0, st.ItemSpacing.x);
    if (reset_button("r")) { *v = def; changed = true; }
    ImGui::PopID();
    return changed;
}

void draw_rule_editor(Simulation& sim) {
    RuleMatrix& rules = sim.rules();
    const auto& types = sim.types();
    const int n = rules.num_types();
    if (n <= 0) return;

    ImGui::TextUnformatted("Attraction (row feels column): -1 repel .. +1 attract");
    ImGui::TextDisabled("Double-click a cell to type an exact value.");
    const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit;
    if (ImGui::BeginTable("attract", n + 1, flags)) {
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("");
        for (int b = 0; b < n; ++b) {
            ImGui::TableNextColumn();
            ImGui::TextColored(type_color(types[b]), "%d", b);
        }
        for (int a = 0; a < n; ++a) {
            ImGui::TableNextColumn();
            ImGui::TextColored(type_color(types[a]), "%d", a);
            for (int b = 0; b < n; ++b) {
                ImGui::TableNextColumn();
                ImGui::PushID(a * n + b);
                float v = rules.attraction(a, b);
                ImGui::SetNextItemWidth(52.0f);
                if (ImGui::DragFloat("##a", &v, 0.01f, -1.0f, 1.0f, "%.2f")) {
                    rules.set_attraction(a, b, std::clamp(v, -1.0f, 1.0f));
                }
                ImGui::PopID();
            }
        }
        ImGui::EndTable();
    }

    if (ImGui::TreeNode("Interaction radii")) {
        if (ImGui::BeginTable("radius", n + 1, flags)) {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("");
            for (int b = 0; b < n; ++b) {
                ImGui::TableNextColumn();
                ImGui::TextColored(type_color(types[b]), "%d", b);
            }
            for (int a = 0; a < n; ++a) {
                ImGui::TableNextColumn();
                ImGui::TextColored(type_color(types[a]), "%d", a);
                for (int b = 0; b < n; ++b) {
                    ImGui::TableNextColumn();
                    ImGui::PushID(10000 + a * n + b);
                    float v = rules.radius(a, b);
                    ImGui::SetNextItemWidth(56.0f);
                    if (ImGui::DragFloat("##r", &v, 0.5f, 0.0f, 500.0f, "%.0f")) {
                        rules.set_radius(a, b, std::max(0.0f, v));
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
        ImGui::TreePop();
    }
}

// A compact type picker (small combo) for reaction reactant/product slots.
void small_type_combo(int& value, const std::vector<ParticleType>& types) {
    const int n = static_cast<int>(types.size());
    value = std::clamp(value, 0, std::max(0, n - 1));
    ImGui::SetNextItemWidth(70.0f);
    const std::string preview = n > 0 ? types[value].name : std::string("-");
    if (ImGui::BeginCombo("##t", preview.c_str(), ImGuiComboFlags_NoArrowButton)) {
        for (int i = 0; i < n; ++i) {
            ImGui::PushStyleColor(ImGuiCol_Text, type_color(types[i]));
            if (ImGui::Selectable(types[i].name.c_str(), i == value)) value = i;
            ImGui::PopStyleColor();
        }
        ImGui::EndCombo();
    }
}

// One editable list of type slots (reactants or products) with add/remove.
// `minCount` is the fewest slots allowed (1 for inputs, 0 for outputs so a
// recipe can annihilate its reactants).
void draw_slot_list(const char* id, std::vector<int>& slots,
                    const std::vector<ParticleType>& types, int minCount) {
    ImGui::PushID(id);
    for (std::size_t k = 0; k < slots.size(); ++k) {
        ImGui::PushID(static_cast<int>(k));
        small_type_combo(slots[k], types);
        ImGui::SameLine(0, 2);
        ImGui::PopID();
    }
    if (ImGui::SmallButton("+")) slots.push_back(0);
    if (static_cast<int>(slots.size()) > minCount) {
        ImGui::SameLine(0, 2);
        if (ImGui::SmallButton("-") && !slots.empty()) slots.pop_back();
    }
    ImGui::PopID();
}

// The alchemy recipe editor.
void draw_reactions(Simulation& sim, UiState& ui) {
    ReactionSet& rs = sim.reactions();
    const auto& types = sim.types();
    const SimConfig& cfg = sim.config();

    ImGui::TextDisabled("A recipe consumes its inputs (in proximity) and spawns");
    ImGui::TextDisabled("its outputs. 1 input = decay; 0 outputs = annihilation.");
    ImGui::Text("Reactions this frame: %d", sim.reactions_last_frame());

    // Built-in reaction presets + randomiser.
    const char* rnames[] = {"None", "Fusion", "Decay chain", "Predator-prey", "Annihilation"};
    ImGui::SetNextItemWidth(150.0f);
    ImGui::Combo("Preset##rx", &ui.reactionPresetIndex, rnames, 5);
    ImGui::SameLine();
    if (ImGui::Button("Apply##rx")) {
        apply_reaction_preset(static_cast<ReactionPreset>(ui.reactionPresetIndex),
                              rs, cfg.typeCount, cfg.seed);
    }
    ImGui::SameLine();
    if (ImGui::Button("Randomize##rx")) {
        randomize_reactions(rs, cfg.typeCount, cfg.seed ^ 0x9e3779b9u,
                            std::max(2, cfg.typeCount));
    }

    int toDelete = -1;
    for (std::size_t r = 0; r < rs.items.size(); ++r) {
        Reaction& rx = rs.items[r];
        ImGui::PushID(static_cast<int>(r));
        ImGui::Separator();
        ImGui::Checkbox("##en", &rx.enabled);
        ImGui::SameLine();
        ImGui::TextUnformatted(rx.is_decay() ? "decay" : "react");
        ImGui::SameLine();
        if (ImGui::SmallButton("Delete")) toDelete = static_cast<int>(r);

        ImGui::TextUnformatted("in:");
        ImGui::SameLine();
        draw_slot_list("in", rx.inputs, types, 1);
        ImGui::SameLine();
        ImGui::TextUnformatted("->");
        ImGui::SameLine();
        draw_slot_list("out", rx.outputs, types, 0);

        const float lw = label_col({"Radius", "Chance", "Energy bias"});
        if (!rx.is_decay())
            edit_float("Radius", &rx.radius, 1.0f, 200.0f, 25.0f, "%.0f", lw);
        edit_float("Chance", &rx.chance, 0.0f, 1.0f, 0.5f, "%.3f", lw);
        edit_float("Energy bias", &rx.energyBias, -4.0f, 4.0f, 0.0f, "%.2f", lw);
        ImGui::PopID();
    }
    if (toDelete >= 0) rs.items.erase(rs.items.begin() + toDelete);

    ImGui::Separator();
    if (ImGui::Button("+ Add reaction")) {
        Reaction rx;
        rx.inputs = {0, 1};
        rx.outputs = {0};
        rs.items.push_back(rx);
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Add decay")) {
        Reaction rx;
        rx.inputs = {0};
        rx.outputs = {1};
        rs.items.push_back(rx);
    }
    if (!rs.items.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Clear all")) rs.items.clear();
    }
}

// Editable colour/name/size list for each particle type.
void draw_type_editor(Simulation& sim) {
    auto& types = sim.types();
    for (int i = 0; i < static_cast<int>(types.size()); ++i) {
        ImGui::PushID(i);
        ParticleType& t = types[i];
        float col[3] = {t.r, t.g, t.b};
        if (ImGui::ColorEdit3("##c", col, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            t.r = col[0]; t.g = col[1]; t.b = col[2];
        }
        ImGui::SameLine();
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s", t.name.c_str());
        ImGui::SetNextItemWidth(110.0f);
        if (ImGui::InputText("##n", buf, sizeof(buf))) t.name = buf;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90.0f);
        ImGui::DragFloat("size", &t.size, 0.05f, 0.5f, 12.0f, "%.1f");
        ImGui::PopID();
    }
}

} // namespace

void draw_gui(Simulation& sim, UiState& ui, float fps, double frameMs) {
    const SimConfig defaults;  // default-constructed = reset targets
    SimConfig cfg = sim.config();
    bool cfgChanged = false;

    ImGui::SetNextWindowSize(ImVec2(380, 680), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_FirstUseEver);
    ImGui::Begin("Particle Simulator");

    // --- transport controls ------------------------------------------------
    if (ImGui::Button(ui.paused ? "Play" : "Pause")) ui.paused = !ui.paused;
    ImGui::SameLine();
    if (ImGui::Button("Step")) { ui.stepOnce = true; ui.paused = true; }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) sim.reset();
    ImGui::SameLine();
    if (ImGui::Button("Clear")) sim.clear_particles();
    if (!ui.status.empty()) ImGui::TextDisabled("%s", ui.status.c_str());

    // --- rules, types & presets (the focus of the tool) --------------------
    if (ImGui::CollapsingHeader("Rules & Presets", ImGuiTreeNodeFlags_DefaultOpen)) {
        // Type count lives here because everything below is per-type.
        int typeCount = cfg.typeCount;
        if (edit_int("Types", &typeCount, 1, 12, defaults.typeCount, label_col({"Types"}))) {
            cfg.typeCount = std::clamp(typeCount, 1, 12);
            sim.set_config(cfg);           // rebuild palette + resize rules now
            cfg = sim.config();
        }

        const char* names[] = {"Random", "Clusters", "Chase", "Symmetry"};
        ImGui::SetNextItemWidth(150.0f);
        ImGui::Combo("Preset", &ui.presetIndex, names, 4);
        ImGui::SameLine();
        if (ImGui::Button("Apply preset")) {
            apply_preset(static_cast<Preset>(ui.presetIndex), sim.rules(),
                         cfg.seed, cfg.minRuleRadius, cfg.maxRuleRadius);
        }

        int seed = static_cast<int>(cfg.seed);
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::InputInt("Seed", &seed)) { cfg.seed = static_cast<unsigned>(seed); cfgChanged = true; }
        ImGui::SameLine();
        if (ImGui::Button("Randomize")) {
            cfg.seed = static_cast<unsigned>(cfg.seed * 1664525u + 1013904223u);
            sim.mutable_config().seed = cfg.seed;
            sim.randomize_rules();
        }

        // Custom presets (readable JSON).
        if (ImGui::TreeNodeEx("Custom preset (JSON)", ImGuiTreeNodeFlags_DefaultOpen)) {
            char nameBuf[128];
            std::snprintf(nameBuf, sizeof(nameBuf), "%s", ui.presetName.c_str());
            ImGui::SetNextItemWidth(230.0f);
            if (ImGui::InputText("Name", nameBuf, sizeof(nameBuf))) ui.presetName = nameBuf;

            char pathBuf[256];
            std::snprintf(pathBuf, sizeof(pathBuf), "%s", ui.presetPath.c_str());
            ImGui::SetNextItemWidth(230.0f);
            if (ImGui::InputText("File", pathBuf, sizeof(pathBuf))) ui.presetPath = pathBuf;

            if (ImGui::Button("Export .json")) {
                const bool ok = save_preset_file(ui.presetPath, ui.presetName,
                                                 sim.config(), sim.rules(), sim.types(),
                                                 sim.reactions());
                ui.status = ok ? "Exported preset to " + ui.presetPath
                               : "Export FAILED: " + ui.presetPath;
            }
            ImGui::SameLine();
            if (ImGui::Button("Import .json")) {
                PresetData pd;
                std::string err;
                if (load_preset_file(ui.presetPath, sim.config(), pd, &err)) {
                    sim.set_config(pd.cfg);
                    sim.rules() = pd.rules;
                    sim.types() = pd.types;
                    sim.reactions() = pd.reactions;
                    cfg = sim.config();
                    ui.presetName = pd.name;
                    ui.status = "Imported preset '" + pd.name + "'";
                } else {
                    ui.status = "Import FAILED: " + err;
                }
            }
            ImGui::TreePop();
        }

        draw_rule_editor(sim);

        if (ImGui::TreeNode("Type colours & names")) {
            draw_type_editor(sim);
            ImGui::TreePop();
        }
    }

    // --- alchemy / reactions ----------------------------------------------
    if (ImGui::CollapsingHeader("Reactions (Alchemy)")) {
        draw_reactions(sim, ui);
    }

    // --- physics tuning ----------------------------------------------------
    if (ImGui::CollapsingHeader("Physics", ImGuiTreeNodeFlags_DefaultOpen)) {
        const float lw = label_col({"Time scale", "Friction", "Force scale",
                                    "Repulsion (beta)", "Max speed", "dt"});
        cfgChanged |= edit_float("Time scale", &cfg.timeScale, 0.0f, 4.0f, defaults.timeScale, "%.2f", lw);
        cfgChanged |= edit_float("Friction", &cfg.friction, 0.0f, 1.0f, defaults.friction, "%.3f", lw);
        cfgChanged |= edit_float("Force scale", &cfg.forceScale, 0.0f, 200.0f, defaults.forceScale, "%.1f", lw);
        cfgChanged |= edit_float("Repulsion (beta)", &cfg.beta, 0.05f, 0.9f, defaults.beta, "%.2f", lw);
        cfgChanged |= edit_float("Max speed", &cfg.maxSpeed, 10.0f, 2000.0f, defaults.maxSpeed, "%.0f", lw);
        cfgChanged |= edit_float("dt", &cfg.dt, 0.001f, 0.05f, defaults.dt, "%.4f", lw);

        if (ImGui::Checkbox("Approximate forces (Barnes-Hut, faster in dense scenes)", &cfg.approximate))
            cfgChanged = true;
        if (cfg.approximate) {
            cfgChanged |= edit_float("Accuracy (theta)", &cfg.theta, 0.2f, 2.5f, 1.0f, "%.2f", lw);
            ImGui::TextDisabled("Lower theta = more accurate; higher = faster.");
        }
    }

    // --- world / particle settings -----------------------------------------
    if (ImGui::CollapsingHeader("World & Particles", ImGuiTreeNodeFlags_DefaultOpen)) {
        const float lw = label_col({"Count", "Threads (0=auto)"});
        int count = cfg.particleCount;
        if (edit_int("Count", &count, 0, 60000, defaults.particleCount, lw)) {
            cfg.particleCount = count;
            cfgChanged = true;
        }
        if (ImGui::Button("Respawn")) { sim.set_config(cfg); sim.reset(); }

        const char* boundaries[] = {"wrap", "bounce", "clamp", "absorb"};
        int bidx = static_cast<int>(cfg.boundary);
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::Combo("Boundary", &bidx, boundaries, 4)) {
            cfg.boundary = static_cast<BoundaryMode>(bidx);
            cfgChanged = true;
        }

        int threads = static_cast<int>(cfg.threads);
        if (edit_int("Threads (0=auto)", &threads, 0, 32, 0, lw)) {
            cfg.threads = static_cast<unsigned>(std::max(0, threads));
            cfgChanged = true;
        }
    }

    // --- interaction / brush ----------------------------------------------
    if (ImGui::CollapsingHeader("Brush (mouse)", ImGuiTreeNodeFlags_DefaultOpen)) {
        // Colour-tinted type picker.
        const auto& types = sim.types();
        const int nt = static_cast<int>(types.size());
        ui.spawnType = std::clamp(ui.spawnType, 0, std::max(0, nt - 1));
        ImGui::SetNextItemWidth(150.0f);
        if (nt > 0 && ImGui::BeginCombo("Spawn type", types[ui.spawnType].name.c_str())) {
            for (int i = 0; i < nt; ++i) {
                ImGui::PushStyleColor(ImGuiCol_Text, type_color(types[i]));
                if (ImGui::Selectable(types[i].name.c_str(), i == ui.spawnType)) ui.spawnType = i;
                ImGui::PopStyleColor();
            }
            ImGui::EndCombo();
        }
        const float lw = label_col({"Brush count", "Brush radius", "Erase radius"});
        edit_int("Brush count", &ui.brushCount, 1, 500, 40, lw);
        edit_float("Brush radius", &ui.brushRadius, 1.0f, 150.0f, 30.0f, "%.0f", lw);
        edit_float("Erase radius", &ui.eraseRadius, 1.0f, 200.0f, 45.0f, "%.0f", lw);
        ImGui::TextDisabled("L-click: spawn   R-click: erase   [1-9]: pick type");
    }

    // --- rendering ---------------------------------------------------------
    if (ImGui::CollapsingHeader("Rendering")) {
        const float lw = label_col({"Particle size", "UI scale"});
        edit_float("Particle size", &ui.sizeScale, 0.2f, 6.0f, 1.6f, "%.2f", lw);
        edit_float("UI scale", &ui.uiScale, 0.5f, 3.0f, 1.0f, "%.2f", lw);
        ImGui::Text("Zoom: %.2fx", ui.camera.zoom);
        ImGui::SameLine();
        if (ImGui::Button("Reset view (F)")) ui.resetView = true;
        ImGui::TextDisabled("Scroll: zoom view   Ctrl+scroll: zoom UI   Middle-drag: pan");
    }

    // --- full config save / load (text) ------------------------------------
    if (ImGui::CollapsingHeader("Full config file (.cfg)")) {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s", ui.cfgPath.c_str());
        ImGui::SetNextItemWidth(230.0f);
        if (ImGui::InputText("Path", buf, sizeof(buf))) ui.cfgPath = buf;
        if (ImGui::Button("Save config")) {
            ui.status = save_config_file(ui.cfgPath, sim.config(), sim.rules())
                            ? "Saved " + ui.cfgPath : "Save FAILED";
        }
        ImGui::SameLine();
        if (ImGui::Button("Load config")) {
            SimConfig loaded;
            RuleMatrix loadedRules;
            if (load_config_file(ui.cfgPath, loaded, loadedRules)) {
                sim.set_config(loaded);
                sim.rules() = loadedRules;
                sim.reset();
                ui.status = "Loaded " + ui.cfgPath;
                cfg = sim.config();
            } else {
                ui.status = "Load FAILED";
            }
        }
    }

    // --- legend ------------------------------------------------------------
    if (ImGui::CollapsingHeader("Legend")) {
        for (const auto& t : sim.types()) {
            ImGui::ColorButton(t.name.c_str(), type_color(t),
                               ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker,
                               ImVec2(16, 16));
            ImGui::SameLine();
            ImGui::TextUnformatted(t.name.c_str());
        }
    }

    ImGui::Checkbox("Show debug overlay", &ui.showDebug);
    ImGui::End();

    // Apply accumulated scalar edits (cheap; rebuilds pool only if threads changed).
    if (cfgChanged) sim.set_config(cfg);

    // --- debug overlay -----------------------------------------------------
    if (ui.showDebug) {
        const SimStats& s = sim.stats();
        ImGui::SetNextWindowBgAlpha(0.7f);
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 12, 12),
                                ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::Begin("Debug", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
        ImGui::Text("FPS        : %.1f  (%.2f ms)", fps, frameMs);
        ImGui::Text("Particles  : %d", sim.particle_count());
        ImGui::Text("Threads    : %d", sim.thread_count());
        ImGui::Text("Update     : %.2f ms", s.updateMs);
        ImGui::Text("  grid     : %.2f ms", s.gridMs);
        ImGui::Text("  forces   : %.2f ms", s.forcesMs);
        ImGui::Text("  reactions: %.2f ms (%d)", s.reactionsMs, s.reactions);
        ImGui::Text("Frame #    : %llu", static_cast<unsigned long long>(s.frame));
        ImGui::Text("Boundary   : %s", to_string(sim.config().boundary));
        ImGui::Text("Force mode : %s", sim.config().approximate ? "approximate" : "exact");
        ImGui::End();
    }
}

} // namespace ps
