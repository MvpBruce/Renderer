#include "bloom.h"

#include <cstdio>
#include <utility>

namespace {
GLuint makeHDRColor(int w, int h) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return tex;
}
}  // namespace

Bloom::Bloom(const std::string& shaderDir, int width, int height)
    : width_(width), height_(height) {
    // HDR framebuffer (scene color + depth for skybox compositing).
    glGenFramebuffers(1, &hdrFBO_);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO_);
    hdrColor_ = makeHDRColor(width, height);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           hdrColor_, 0);
    glGenRenderbuffers(1, &hdrDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, hdrDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, hdrDepth_);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "Bloom HDR framebuffer incomplete\n");

    // Ping-pong framebuffers for the separable blur.
    for (int i = 0; i < 2; ++i) {
        glGenFramebuffers(1, &pingFBO_[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, pingFBO_[i]);
        pingColor_[i] = makeHDRColor(width, height);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, pingColor_[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::fprintf(stderr, "Bloom ping framebuffer %d incomplete\n", i);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Fullscreen quad.
    const float quad[] = {-1.0f, 1.0f,  0.0f, 1.0f, -1.0f, -1.0f, 0.0f, 0.0f,
                          1.0f,  1.0f,  1.0f, 1.0f, 1.0f,  -1.0f, 1.0f, 0.0f};
    glGenVertexArrays(1, &quadVAO_);
    glGenBuffers(1, &quadVBO_);
    glBindVertexArray(quadVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    bright_ = std::make_unique<Shader>(shaderDir + "/brdf.vert",
                                       shaderDir + "/bright.frag");
    blur_ = std::make_unique<Shader>(shaderDir + "/brdf.vert",
                                     shaderDir + "/blur.frag");
    composite_ = std::make_unique<Shader>(shaderDir + "/brdf.vert",
                                          shaderDir + "/composite.frag");
}

Bloom::~Bloom() {
    if (hdrColor_) glDeleteTextures(1, &hdrColor_);
    if (hdrDepth_) glDeleteRenderbuffers(1, &hdrDepth_);
    if (hdrFBO_) glDeleteFramebuffers(1, &hdrFBO_);
    for (int i = 0; i < 2; ++i) {
        if (pingColor_[i]) glDeleteTextures(1, &pingColor_[i]);
        if (pingFBO_[i]) glDeleteFramebuffers(1, &pingFBO_[i]);
    }
    if (quadVBO_) glDeleteBuffers(1, &quadVBO_);
    if (quadVAO_) glDeleteVertexArrays(1, &quadVAO_);
}

void Bloom::bindHDR() const {
    glViewport(0, 0, width_, height_);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Bloom::drawQuad() const {
    glBindVertexArray(quadVAO_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void Bloom::process(int screenWidth, int screenHeight) {
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, width_, height_);

    // 1. Bright-pass extract into pingColor_[0].
    glBindFramebuffer(GL_FRAMEBUFFER, pingFBO_[0]);
    glClear(GL_COLOR_BUFFER_BIT);
    bright_->use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrColor_);
    bright_->setInt("uScene", 0);
    bright_->setFloat("uThreshold", 1.0f);
    drawQuad();

    // 2. Separable Gaussian blur, ping-ponging between the two buffers.
    blur_->use();
    blur_->setInt("uImage", 0);
    int src = 0, dst = 1;
    bool horizontal = true;
    const int passes = 10;
    for (int i = 0; i < passes; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, pingFBO_[dst]);
        blur_->setInt("uHorizontal", horizontal ? 1 : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pingColor_[src]);
        drawQuad();
        horizontal = !horizontal;
        std::swap(src, dst);
    }

    // 3. Composite HDR scene + blurred bloom (in pingColor_[src]) to screen.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
    glClear(GL_COLOR_BUFFER_BIT);
    composite_->use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrColor_);
    composite_->setInt("uScene", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pingColor_[src]);
    composite_->setInt("uBloom", 1);
    composite_->setFloat("uBloomStrength", 1.0f);
    drawQuad();

    glEnable(GL_DEPTH_TEST);
}
