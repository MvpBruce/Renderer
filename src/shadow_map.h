#pragma once

#include <glad/gl.h>

// A depth-only framebuffer used as a directional-light shadow map.
class ShadowMap {
public:
    explicit ShadowMap(int resolution = 2048);
    ~ShadowMap();

    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    // Bind the FBO and set the viewport for the depth pass.
    void bindForWriting() const;

    // Bind the depth texture to the given texture unit for sampling.
    void bindDepthTexture(GLenum unit) const;

    int resolution() const { return resolution_; }

private:
    GLuint fbo_ = 0;
    GLuint depthTex_ = 0;
    int resolution_;
};
