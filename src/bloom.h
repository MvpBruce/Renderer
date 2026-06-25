#pragma once

#include <glad/gl.h>

#include <memory>
#include <string>

#include "shader.h"

// HDR + bloom post-processing target. The deferred lighting and skybox render
// into the HDR framebuffer (linear, no tone mapping); process() then extracts
// bright pixels, blurs them, and composites + tone maps to the screen.
class Bloom {
public:
    Bloom(const std::string& shaderDir, int width, int height);
    ~Bloom();

    Bloom(const Bloom&) = delete;
    Bloom& operator=(const Bloom&) = delete;

    // Bind the HDR framebuffer for scene rendering (sets viewport, clears).
    void bindHDR() const;
    GLuint hdrFBO() const { return hdrFBO_; }

    // Run bright-extract -> gaussian blur -> composite, output to the default
    // framebuffer at the given screen size.
    void process(int screenWidth, int screenHeight);

private:
    int width_;
    int height_;

    GLuint hdrFBO_ = 0;
    GLuint hdrColor_ = 0;
    GLuint hdrDepth_ = 0;     // renderbuffer (for skybox depth compositing)

    GLuint pingFBO_[2] = {0, 0};
    GLuint pingColor_[2] = {0, 0};

    GLuint quadVAO_ = 0;
    GLuint quadVBO_ = 0;

    std::unique_ptr<Shader> bright_;
    std::unique_ptr<Shader> blur_;
    std::unique_ptr<Shader> composite_;

    void drawQuad() const;
};
