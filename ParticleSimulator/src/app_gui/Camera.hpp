#pragma once

#include <algorithm>

namespace ps {

// A 2D view: a world-space centre point and a zoom factor. zoom = 1 fits the
// whole world to the viewport (aspect-correct, letterboxed); larger zooms in.
struct Camera {
    float cx = 0.0f;
    float cy = 0.0f;
    float zoom = 1.0f;
};

// Pixels-per-world-unit for the current view. Uniform in x and y (so particles
// stay round regardless of window aspect); "fit" scale times the zoom.
inline float cam_px_per_world(const Camera& c, float fbW, float fbH,
                              float worldW, float worldH) {
    const float fit = std::min(fbW / worldW, fbH / worldH);
    return fit * c.zoom;
}

// world -> NDC as ndc = world * scale + offset (matches the vertex shader).
inline void cam_scale_offset(const Camera& c, float fbW, float fbH,
                             float worldW, float worldH,
                             float outScale[2], float outOffset[2]) {
    const float pw = cam_px_per_world(c, fbW, fbH, worldW, worldH);
    outScale[0] = pw * 2.0f / fbW;
    outScale[1] = -pw * 2.0f / fbH;  // y grows downward in world space
    outOffset[0] = -c.cx * outScale[0];
    outOffset[1] = -c.cy * outScale[1];
}

// Keep the view inside the world: clamp zoom so you cannot zoom out past the
// full room, and clamp the centre so the visible rectangle never shows area
// outside [0,worldW] x [0,worldH]. When the view is wider than the world in an
// axis (letterboxed), that axis is locked to the world centre.
inline void cam_clamp_to_world(Camera& c, float fbW, float fbH,
                               float worldW, float worldH,
                               float minZoom = 1.0f, float maxZoom = 400.0f) {
    c.zoom = std::clamp(c.zoom, minZoom, maxZoom);
    const float pw = cam_px_per_world(c, fbW, fbH, worldW, worldH);
    const float halfVisW = (fbW * 0.5f) / pw;
    const float halfVisH = (fbH * 0.5f) / pw;
    if (halfVisW * 2.0f >= worldW) c.cx = worldW * 0.5f;
    else c.cx = std::clamp(c.cx, halfVisW, worldW - halfVisW);
    if (halfVisH * 2.0f >= worldH) c.cy = worldH * 0.5f;
    else c.cy = std::clamp(c.cy, halfVisH, worldH - halfVisH);
}

// Screen (window) pixel -> world position, accounting for framebuffer scaling.
inline void cam_screen_to_world(const Camera& c, double sx, double sy,
                                int winW, int winH, int fbW, int fbH,
                                float worldW, float worldH,
                                float& wx, float& wy) {
    const float fbx = static_cast<float>(sx) * fbW / (winW > 0 ? winW : 1);
    const float fby = static_cast<float>(sy) * fbH / (winH > 0 ? winH : 1);
    const float pw = cam_px_per_world(c, static_cast<float>(fbW),
                                      static_cast<float>(fbH), worldW, worldH);
    wx = (fbx - fbW * 0.5f) / pw + c.cx;
    wy = (fby - fbH * 0.5f) / pw + c.cy;
}

} // namespace ps
