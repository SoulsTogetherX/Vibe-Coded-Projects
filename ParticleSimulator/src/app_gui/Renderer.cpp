#include "app_gui/Renderer.hpp"

#include <GL/glew.h>

namespace ps {

namespace {

const char* kVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aCorner;  // unit quad corner in [-1,1]
layout(location = 1) in vec2 aPos;      // instance world position
layout(location = 2) in vec3 aColor;    // instance colour
layout(location = 3) in float aSize;    // instance world radius

uniform vec2 uScale;       // world -> NDC scale (from camera)
uniform vec2 uOffset;      // world -> NDC offset (from camera)
uniform float uSizeScale;  // draw-radius multiplier

out vec2 vCorner;
out vec3 vColor;

void main() {
    vCorner = aCorner;
    vColor = aColor;
    // Corner is added in world units, so particles scale with zoom.
    vec2 world = aPos + aCorner * (aSize * uSizeScale);
    vec2 ndc = world * uScale + uOffset;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)";

const char* kFragmentShader = R"(#version 330 core
in vec2 vCorner;
in vec3 vColor;
out vec4 fragColor;

void main() {
    float d = length(vCorner);
    if (d > 1.0) discard;                 // round the quad
    float a = smoothstep(1.0, 0.0, d);    // soft glow falloff
    fragColor = vec4(vColor * a, a);
}
)";

unsigned int compile_shader(GLenum type, const char* src, std::string& err) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        err = log;
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

} // namespace

bool Renderer::compile_program() {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertexShader, error_);
    if (!vs) return false;
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kFragmentShader, error_);
    if (!fs) { glDeleteShader(vs); return false; }

    prog_ = glCreateProgram();
    glAttachShader(prog_, vs);
    glAttachShader(prog_, fs);
    glLinkProgram(prog_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog_, sizeof(log), nullptr, log);
        error_ = log;
        return false;
    }
    uScale_ = glGetUniformLocation(prog_, "uScale");
    uOffset_ = glGetUniformLocation(prog_, "uOffset");
    uSizeScale_ = glGetUniformLocation(prog_, "uSizeScale");
    return true;
}

bool Renderer::init() {
    if (!compile_program()) return false;

    // Unit quad as a triangle strip.
    const float quad[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f,  1.0f,
    };

    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);

    glGenBuffers(1, &quadVBO_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    // Instance buffer: interleaved x,y,r,g,b,size (6 floats = 24 bytes).
    glGenBuffers(1, &instVBO_);
    glBindBuffer(GL_ARRAY_BUFFER, instVBO_);
    const GLsizei stride = 6 * sizeof(float);
    glEnableVertexAttribArray(1);  // position
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(0));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);  // colour
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(2 * sizeof(float)));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);  // size
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)(5 * sizeof(float)));
    glVertexAttribDivisor(3, 1);

    glBindVertexArray(0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);  // additive glow
    return true;
}

void Renderer::shutdown() {
    if (instVBO_) glDeleteBuffers(1, &instVBO_);
    if (quadVBO_) glDeleteBuffers(1, &quadVBO_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (prog_) glDeleteProgram(prog_);
    instVBO_ = quadVBO_ = vao_ = prog_ = 0;
}

void Renderer::set_viewport(int fbWidth, int fbHeight) {
    fbWidth_ = fbWidth > 0 ? fbWidth : 1;
    fbHeight_ = fbHeight > 0 ? fbHeight : 1;
    glViewport(0, 0, fbWidth, fbHeight);
}

void Renderer::clear(float r, float g, float b) {
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::draw_particles(const ParticleSystem& ps,
                              const std::vector<ParticleType>& types,
                              const Camera& cam, Vec2 world, float sizeScale) {
    const int n = ps.size();
    if (n == 0 || types.empty()) return;

    // Build the interleaved instance stream from SoA state + palette.
    instance_.resize(static_cast<std::size_t>(n) * 6);
    const int typeCount = static_cast<int>(types.size());
    for (int i = 0; i < n; ++i) {
        int t = ps.type[i];
        if (t < 0 || t >= typeCount) t = 0;
        const ParticleType& pt = types[t];
        float* out = &instance_[static_cast<std::size_t>(i) * 6];
        out[0] = ps.posX[i];
        out[1] = ps.posY[i];
        out[2] = pt.r * pt.alpha;
        out[3] = pt.g * pt.alpha;
        out[4] = pt.b * pt.alpha;
        out[5] = pt.size;
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, instVBO_);
    const std::size_t bytes = instance_.size() * sizeof(float);
    if (bytes > instCapacityBytes_) {
        // Grow (orphan) the buffer; reused across frames otherwise.
        glBufferData(GL_ARRAY_BUFFER, bytes, instance_.data(), GL_STREAM_DRAW);
        instCapacityBytes_ = bytes;
    } else {
        glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, instance_.data());
    }

    float scale[2], offset[2];
    cam_scale_offset(cam, static_cast<float>(fbWidth_), static_cast<float>(fbHeight_),
                     world.x, world.y, scale, offset);

    glUseProgram(prog_);
    glUniform2f(uScale_, scale[0], scale[1]);
    glUniform2f(uOffset_, offset[0], offset[1]);
    glUniform1f(uSizeScale_, sizeScale);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, n);

    glBindVertexArray(0);
}

} // namespace ps
