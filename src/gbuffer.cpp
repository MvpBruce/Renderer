#include "gbuffer.h"

#include <cstdio>

namespace {
GLuint makeColorTarget(GLenum internalFormat, GLenum format, GLenum type,
                       int w, int h, int attachment) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + attachment,
                           GL_TEXTURE_2D, tex, 0);
    return tex;
}
}  // namespace

GBuffer::GBuffer(int width, int height) : width_(width), height_(height) {
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

    gPosition_ =
        makeColorTarget(GL_RGB16F, GL_RGB, GL_FLOAT, width, height, 0);
    gNormal_ = makeColorTarget(GL_RGB16F, GL_RGB, GL_FLOAT, width, height, 1);
    gAlbedo_ =
        makeColorTarget(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, width, height, 2);
    gMaterial_ =
        makeColorTarget(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, width, height, 3);

    const GLenum drawBuffers[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1,
                                   GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    glDrawBuffers(4, drawBuffers);

    glGenRenderbuffers(1, &depthRBO_);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRBO_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, depthRBO_);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "GBuffer framebuffer incomplete\n");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

GBuffer::~GBuffer() {
    if (gPosition_) glDeleteTextures(1, &gPosition_);
    if (gNormal_) glDeleteTextures(1, &gNormal_);
    if (gAlbedo_) glDeleteTextures(1, &gAlbedo_);
    if (gMaterial_) glDeleteTextures(1, &gMaterial_);
    if (depthRBO_) glDeleteRenderbuffers(1, &depthRBO_);
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
}

void GBuffer::bindForWriting() const {
    glViewport(0, 0, width_, height_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void GBuffer::bindTextures(GLenum posUnit, GLenum normalUnit,
                           GLenum albedoUnit, GLenum materialUnit) const {
    glActiveTexture(posUnit);
    glBindTexture(GL_TEXTURE_2D, gPosition_);
    glActiveTexture(normalUnit);
    glBindTexture(GL_TEXTURE_2D, gNormal_);
    glActiveTexture(albedoUnit);
    glBindTexture(GL_TEXTURE_2D, gAlbedo_);
    glActiveTexture(materialUnit);
    glBindTexture(GL_TEXTURE_2D, gMaterial_);
}

void GBuffer::blitDepthTo(GLuint targetFBO, int targetWidth,
                          int targetHeight) const {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targetFBO);
    glBlitFramebuffer(0, 0, width_, height_, 0, 0, targetWidth, targetHeight,
                      GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

GLuint GBuffer::debugTexture(int mode) const {
    switch (mode) {
        case 2: return gNormal_;
        case 3: return gPosition_;
        default: return gAlbedo_;
    }
}
