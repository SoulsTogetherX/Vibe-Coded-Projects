// GUI application entry point. Owns the window/GL context and runs the explicit
// per-frame stages required by FRONTEND.md:
//   1) handle input   2) update simulation   3) transfer render data   4) draw
//
// Pass --selftest to create a hidden window, run a few frames, and exit 0 (used
// for automated verification on machines without an interactive display).

#include <GL/glew.h>
#include <GLFW/glfw3.h>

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

ps::Vec2 cursor_world(GLFWwindow* win, const ps::SimConfig& cfg) {
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(win, &mx, &my);
    int ww = 1, wh = 1;
    glfwGetWindowSize(win, &ww, &wh);
    if (ww <= 0) ww = 1;
    if (wh <= 0) wh = 1;
    return {static_cast<float>(mx / ww) * cfg.worldWidth,
            static_cast<float>(my / wh) * cfg.worldHeight};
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
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    ps::UiState ui;
    KeyEdge kSpace, kR, kC, kS;

    double lastTime = glfwGetTime();
    float fps = 0.0f;
    double frameMs = 0.0;
    int frameCounter = 0;

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();

        // ---- 1) input ----------------------------------------------------
        const ImGuiIO& io = ImGui::GetIO();
        if (kSpace.pressed(win, GLFW_KEY_SPACE)) ui.paused = !ui.paused;
        if (kR.pressed(win, GLFW_KEY_R)) sim.reset();
        if (kC.pressed(win, GLFW_KEY_C)) sim.clear_particles();
        if (kS.pressed(win, GLFW_KEY_S)) { ui.stepOnce = true; ui.paused = true; }
        for (int k = 0; k < 9; ++k)
            if (glfwGetKey(win, GLFW_KEY_1 + k) == GLFW_PRESS &&
                k < static_cast<int>(sim.types().size()))
                ui.spawnType = k;

        if (!io.WantCaptureMouse) {
            const ps::Vec2 w = cursor_world(win, sim.config());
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
        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(win, &fbW, &fbH);
        renderer.set_viewport(fbW, fbH);
        renderer.clear(0.04f, 0.04f, 0.06f);
        renderer.draw_particles(sim.particles(), sim.types(),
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
