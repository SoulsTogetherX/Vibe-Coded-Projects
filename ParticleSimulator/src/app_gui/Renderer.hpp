#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "app_gui/Camera.hpp"
#include "core/ParticleSystem.hpp"
#include "core/ParticleType.hpp"
#include "core/Vec2.hpp"

namespace ps {

// GPU particle renderer. Draws every particle as an instanced, soft-edged quad
// via a single glDrawArraysInstanced call. Deliberately decoupled from the
// simulation: it consumes read-only particle arrays + the type palette and owns
// nothing but its GL objects and a reusable upload buffer.
class Renderer {
public:
    // Compiles shaders and creates GL objects. A current GL context and a
    // loaded GL function set (GLEW) must already exist. Returns false (with
    // last_error() populated) on failure.
    bool init();
    void shutdown();

    void set_viewport(int fbWidth, int fbHeight);

    // Clears the framebuffer to the given colour.
    void clear(float r, float g, float b);

    // Uploads particle positions/colours and issues the instanced draw.
    // `world` is the simulation extent, `cam` the view, `sizeScale` multiplies
    // each type's draw radius.
    void draw_particles(const ParticleSystem& ps,
                        const std::vector<ParticleType>& types,
                        const Camera& cam, Vec2 world, float sizeScale);

    const std::string& last_error() const { return error_; }

private:
    bool compile_program();

    unsigned int prog_ = 0;
    unsigned int vao_ = 0;
    unsigned int quadVBO_ = 0;
    unsigned int instVBO_ = 0;
    int uScale_ = -1;
    int uOffset_ = -1;
    int uSizeScale_ = -1;
    int fbWidth_ = 1;
    int fbHeight_ = 1;

    std::size_t instCapacityBytes_ = 0;
    std::vector<float> instance_;  // interleaved: x,y,r,g,b,size
    std::string error_;
};

} // namespace ps
