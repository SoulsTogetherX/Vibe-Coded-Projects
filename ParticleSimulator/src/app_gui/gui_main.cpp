// GUI application entry point. Owns the window/GL context and runs the explicit
// per-frame stages required by FRONTEND.md:
//   1) handle input   2) update simulation   3) transfer render data   4) draw
//
// Pass --selftest to create a hidden window, run a few frames, and exit 0 (used
// for automated verification on machines without an interactive display).

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#include "app_gui/Gui.hpp"
#include "core/Presets.hpp"
#include "app_gui/Renderer.hpp"
#include "core/Simulation.hpp"

namespace {

void glfw_error_callback(int code, const char* desc) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, desc);
}

// Scroll is an event delta, so we accumulate it in our own callback rather than
// reading ImGui's io.MouseWheel (which is only refreshed inside ImGui's
// NewFrame, i.e. after our input phase -> it would be stale). Installed before
// ImGui's backend so ImGui chains to it and its panels still scroll.
double g_scrollAccum = 0.0;
void scroll_callback(GLFWwindow* /*win*/, double /*xoff*/, double yoff) {
    g_scrollAccum += yoff;
}

// Edge-detected key: returns true only on the frame the key transitions down.
struct KeyEdge {
    bool prev = false;
    bool pressed(GLFWwindow* w, int key) {
        const bool now = glfwGetKey(w, key) == GLFW_PRESS;
        const bool edge = now && !prev;
        prev = now;
        return edge;
    }
};

ps::Vec2 cursor_world(GLFWwindow* win, const ps::Camera& cam,
                      float worldW, float worldH) {
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(win, &mx, &my);
    int winW = 1, winH = 1, fbW = 1, fbH = 1;
    glfwGetWindowSize(win, &winW, &winH);
    glfwGetFramebufferSize(win, &fbW, &fbH);
    float wx = 0.0f, wy = 0.0f;
    ps::cam_screen_to_world(cam, mx, my, winW, winH, fbW, fbH, worldW, worldH, wx, wy);
    return {wx, wy};
}

} // namespace

int main(int argc, char** argv) {
    bool selftest = false;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--selftest") == 0) selftest = true;

    if (selftest) { std::fprintf(stderr, "selftest: starting\n"); std::fflush(stderr); }

    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to init GLFW\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (selftest) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    ps::SimConfig cfg;  // defaults: 1200x800 world
    GLFWwindow* win = glfwCreateWindow(static_cast<int>(cfg.worldWidth),
                                       static_cast<int>(cfg.worldHeight),
                                       "Particle Simulator", nullptr, nullptr);
    if (!win) {
        std::fprintf(stderr, "Failed to create window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(selftest ? 0 : 1);  // vsync when interactive

    glewExperimental = GL_TRUE;
    const GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::fprintf(stderr, "GLEW init failed: %s\n", glewGetErrorString(glewErr));
        glfwDestroyWindow(win);
        glfwTerminate();
        return 1;
    }

    ps::Simulation sim(cfg);
    ps::apply_preset(ps::Preset::Clusters, sim.rules(), cfg.seed,
                     cfg.minRuleRadius, cfg.maxRuleRadius);

    ps::Renderer renderer;
    if (!renderer.init()) {
        std::fprintf(stderr, "Renderer init failed: %s\n", renderer.last_error().c_str());
        glfwDestroyWindow(win);
        glfwTerminate();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    // Let a plain click (not just double/ctrl-click) turn drag widgets into text
    // input, so the rule-matrix cells are easy to type exact values into.
    ImGui::GetIO().ConfigDragClickToInputText = true;
    const ImGuiStyle baseStyle = ImGui::GetStyle();  // captured for UI scaling
    float appliedUiScale = -1.0f;
    // Install our scroll callback first so ImGui's backend chains to it.
    glfwSetScrollCallback(win, scroll_callback);
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    ps::UiState ui;
    ui.camera = {cfg.worldWidth * 0.5f, cfg.worldHeight * 0.5f, 1.0f};  // fit world
    KeyEdge kSpace, kR, kC, kS, kF;

    // Panning state (middle-mouse drag).
    double lastCursorX = 0.0, lastCursorY = 0.0;
    bool panning = false;

    auto reset_view = [&] {
        ui.camera = {sim.config().worldWidth * 0.5f, sim.config().worldHeight * 0.5f, 1.0f};
    };

    double lastTime = glfwGetTime();
    float fps = 0.0f;
    double frameMs = 0.0;
    int frameCounter = 0;

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();

        // ---- 1) input ----------------------------------------------------
        const ImGuiIO& io = ImGui::GetIO();
        const float worldW = sim.config().worldWidth;
        const float worldH = sim.config().worldHeight;

        if (kSpace.pressed(win, GLFW_KEY_SPACE)) ui.paused = !ui.paused;
        if (kR.pressed(win, GLFW_KEY_R)) sim.reset();
        if (kC.pressed(win, GLFW_KEY_C)) sim.clear_particles();
        if (kS.pressed(win, GLFW_KEY_S)) { ui.stepOnce = true; ui.paused = true; }
        if (kF.pressed(win, GLFW_KEY_F)) reset_view();
        if (ui.resetView) { reset_view(); ui.resetView = false; }
        for (int k = 0; k < 9; ++k)
            if (glfwGetKey(win, GLFW_KEY_1 + k) == GLFW_PRESS &&
                k < static_cast<int>(sim.types().size()))
                ui.spawnType = k;

        double curX = 0.0, curY = 0.0;
        glfwGetCursorPos(win, &curX, &curY);
        int fbW = 1, fbH = 1, winW = 1, winH = 1;
        glfwGetFramebufferSize(win, &fbW, &fbH);
        glfwGetWindowSize(win, &winW, &winH);

        // Fresh scroll delta accumulated by our callback this frame.
        const float wheel = static_cast<float>(g_scrollAccum);
        g_scrollAccum = 0.0;
        const bool ctrl = glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                          glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
        if (wheel != 0.0f && ctrl) {
            // Ctrl + scroll zooms the GUI (interface scale), anywhere.
            ui.uiScale = std::clamp(ui.uiScale * std::pow(1.1f, wheel), 0.5f, 3.0f);
        } else if (wheel != 0.0f && !io.WantCaptureMouse) {
            // Plain scroll over the sim zooms the camera toward the cursor.
            const ps::Vec2 before = cursor_world(win, ui.camera, worldW, worldH);
            ui.camera.zoom *= std::pow(1.15f, wheel);
            ps::cam_clamp_to_world(ui.camera, (float)fbW, (float)fbH, worldW, worldH);
            const ps::Vec2 after = cursor_world(win, ui.camera, worldW, worldH);
            ui.camera.cx += before.x - after.x;  // keep point under cursor fixed
            ui.camera.cy += before.y - after.y;
        }

        // Camera: middle-mouse drag to pan.
        const bool midDown = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;
        if (midDown && !io.WantCaptureMouse) {
            if (panning) {
                const float pw = ps::cam_px_per_world(ui.camera, (float)fbW, (float)fbH, worldW, worldH);
                const float sx = (float)fbW / (winW > 0 ? winW : 1);
                const float sy = (float)fbH / (winH > 0 ? winH : 1);
                ui.camera.cx -= static_cast<float>(curX - lastCursorX) * sx / pw;
                ui.camera.cy -= static_cast<float>(curY - lastCursorY) * sy / pw;
            }
            panning = true;
        } else {
            panning = false;
        }
        lastCursorX = curX;
        lastCursorY = curY;

        // Keep the view inside the room after any zoom/pan.
        ps::cam_clamp_to_world(ui.camera, (float)fbW, (float)fbH, worldW, worldH);

        // Apply GUI interface scale when it changes.
        if (ui.uiScale != appliedUiScale) {
            ImGuiStyle& style = ImGui::GetStyle();
            style = baseStyle;
            style.ScaleAllSizes(ui.uiScale);
            ImGui::GetIO().FontGlobalScale = ui.uiScale;
            appliedUiScale = ui.uiScale;
        }

        if (!io.WantCaptureMouse) {
            const ps::Vec2 w = cursor_world(win, ui.camera, worldW, worldH);
            if (glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
                sim.spawn_at(w, ui.spawnType, ui.brushCount, ui.brushRadius);
            if (glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
                sim.erase_near(w, ui.eraseRadius);
        }

        // ---- 2) update ---------------------------------------------------
        if (!ui.paused || ui.stepOnce) {
            sim.step();
            ui.stepOnce = false;
        }

        // ---- 3) transfer + 4) draw --------------------------------------
        renderer.set_viewport(fbW, fbH);
        renderer.clear(0.04f, 0.04f, 0.06f);
        renderer.draw_particles(sim.particles(), sim.types(), ui.camera,
                                {sim.config().worldWidth, sim.config().worldHeight},
                                ui.sizeScale);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ps::draw_gui(sim, ui, fps, frameMs);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(win);

        // FPS / frame time (smoothed).
        const double now = glfwGetTime();
        const double dt = now - lastTime;
        lastTime = now;
        frameMs = frameMs * 0.9 + (dt * 1000.0) * 0.1;
        fps = frameMs > 0.0 ? static_cast<float>(1000.0 / frameMs) : 0.0f;

        if (selftest && ++frameCounter >= 30) break;
    }

    if (selftest) {
        std::fprintf(stderr, "selftest ok: %d frames, %d particles, %d threads\n",
                     frameCounter, sim.particle_count(), sim.thread_count());
        std::fflush(stderr);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    renderer.shutdown();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
