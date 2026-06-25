#pragma once

#include <glad/gl.h>

// A geometry buffer: an FBO with multiple render targets (MRT) that the geometry
// pass writes per-pixel surface data into. This is the foundation of deferred
// shading — for now it is used to visualize its contents.
class GBuffer {
public:
    GBuffer(int width, int height);
    ~GBuffer();

    GBuffer(const GBuffer&) = delete;
    GBuffer& operator=(const GBuffer&) = delete;

    // Bind for the geometry pass: sets the viewport to the G-buffer size,
    // binds the FBO, and clears it.
    void bindForWriting() const;

    // Bind the four G-buffer targets to consecutive texture units for the
    // deferred lighting pass.
    void bindTextures(GLenum posUnit, GLenum normalUnit, GLenum albedoUnit,
                      GLenum materialUnit) const;

    // Copy the G-buffer depth into a target framebuffer (so a forward skybox can
    // be composited over the deferred result). `targetFBO` 0 = default screen.
    void blitDepthTo(GLuint targetFBO, int targetWidth, int targetHeight) const;

    // Returns the texture for a debug view: 1=albedo, 2=normal, 3=position.
    GLuint debugTexture(int mode) const;

    int width() const { return width_; }
    int height() const { return height_; }

private:
    GLuint fbo_ = 0;
    GLuint gPosition_ = 0;   // world-space position (RGB16F)
    GLuint gNormal_ = 0;     // world-space normal   (RGB16F)
    GLuint gAlbedo_ = 0;     // albedo               (RGBA8)
    GLuint gMaterial_ = 0;   // metallic, roughness, ao (RGBA8)
    GLuint depthRBO_ = 0;
    int width_;
    int height_;
};
