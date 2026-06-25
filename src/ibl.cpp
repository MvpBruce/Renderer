#include "ibl.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <vector>

namespace {

const glm::mat4 kCaptureProj =
    glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);

// The 6 views looking down each cube axis from the origin.
glm::mat4 captureView(int face) {
    static const glm::mat4 views[6] = {
        glm::lookAt(glm::vec3(0), glm::vec3(1, 0, 0), glm::vec3(0, -1, 0)),
        glm::lookAt(glm::vec3(0), glm::vec3(-1, 0, 0), glm::vec3(0, -1, 0)),
        glm::lookAt(glm::vec3(0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)),
        glm::lookAt(glm::vec3(0), glm::vec3(0, -1, 0), glm::vec3(0, 0, -1)),
        glm::lookAt(glm::vec3(0), glm::vec3(0, 0, 1), glm::vec3(0, -1, 0)),
        glm::lookAt(glm::vec3(0), glm::vec3(0, 0, -1), glm::vec3(0, -1, 0)),
    };
    return views[face];
}

GLuint makeCubemap(int size, bool mipmapped) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_CUBE_MAP, tex);
    for (int i = 0; i < 6; ++i)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, size,
                     size, 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(
        GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER,
        mipmapped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    if (mipmapped) glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    return tex;
}

}  // namespace

IBL::IBL(const std::string& shaderDir, const glm::vec3& sunDir)
    : cube_(makeCube()), shaderDir_(shaderDir) {
    glGenFramebuffers(1, &captureFBO_);
    glGenRenderbuffers(1, &captureRBO_);

    captureEnvironment(glm::normalize(sunDir));
    buildIrradiance();
    buildPrefilter();
    buildBRDF();

    skyboxShader_ = std::make_unique<Shader>(shaderDir_ + "/skybox.vert",
                                             shaderDir_ + "/skybox.frag");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

IBL::~IBL() {
    if (envCubemap_) glDeleteTextures(1, &envCubemap_);
    if (irradianceMap_) glDeleteTextures(1, &irradianceMap_);
    if (prefilterMap_) glDeleteTextures(1, &prefilterMap_);
    if (brdfLUT_) glDeleteTextures(1, &brdfLUT_);
    if (captureRBO_) glDeleteRenderbuffers(1, &captureRBO_);
    if (captureFBO_) glDeleteFramebuffers(1, &captureFBO_);
}

void IBL::captureEnvironment(const glm::vec3& sunDir) {
    envCubemap_ = makeCubemap(envSize_, /*mipmapped=*/true);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO_);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, envSize_,
                          envSize_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, captureRBO_);

    Shader sky(shaderDir_ + "/cubemap.vert", shaderDir_ + "/sky.frag");
    sky.use();
    sky.setMat4("uProjection", kCaptureProj);
    sky.setVec3("uSunDir", sunDir);

    glViewport(0, 0, envSize_, envSize_);
    for (int i = 0; i < 6; ++i) {
        sky.setMat4("uView", captureView(i));
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, envCubemap_,
                               0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        cube_.draw();
    }

    // Mip chain is sampled by the prefilter pass to reduce aliasing.
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap_);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
}

void IBL::buildIrradiance() {
    irradianceMap_ = makeCubemap(irradianceSize_, /*mipmapped=*/false);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO_);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24,
                          irradianceSize_, irradianceSize_);

    Shader conv(shaderDir_ + "/cubemap.vert", shaderDir_ + "/irradiance.frag");
    conv.use();
    conv.setMat4("uProjection", kCaptureProj);
    conv.setInt("uEnvMap", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap_);

    glViewport(0, 0, irradianceSize_, irradianceSize_);
    for (int i = 0; i < 6; ++i) {
        conv.setMat4("uView", captureView(i));
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
                               irradianceMap_, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        cube_.draw();
    }
}

void IBL::buildPrefilter() {
    prefilterMap_ = makeCubemap(prefilterSize_, /*mipmapped=*/true);

    Shader pre(shaderDir_ + "/cubemap.vert", shaderDir_ + "/prefilter.frag");
    pre.use();
    pre.setMat4("uProjection", kCaptureProj);
    pre.setInt("uEnvMap", 0);
    pre.setFloat("uEnvResolution", (float)envSize_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap_);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO_);
    const int maxMip = (int)maxMipLevels_;
    for (int mip = 0; mip < maxMip; ++mip) {
        int mipSize = (int)(prefilterSize_ * std::pow(0.5f, mip));
        glBindRenderbuffer(GL_RENDERBUFFER, captureRBO_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mipSize,
                              mipSize);
        glViewport(0, 0, mipSize, mipSize);

        float roughness = (float)mip / (maxMipLevels_ - 1.0f);
        pre.setFloat("uRoughness", roughness);
        for (int i = 0; i < 6; ++i) {
            pre.setMat4("uView", captureView(i));
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
                                   prefilterMap_, mip);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            cube_.draw();
        }
    }
}

void IBL::buildBRDF() {
    glGenTextures(1, &brdfLUT_);
    glBindTexture(GL_TEXTURE_2D, brdfLUT_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, brdfSize_, brdfSize_, 0, GL_RG,
                 GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO_);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, brdfSize_,
                          brdfSize_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           brdfLUT_, 0);

    // Fullscreen quad (NDC pos + UV).
    const float quad[] = {
        -1.0f, 1.0f, 0.0f, 1.0f, -1.0f, -1.0f, 0.0f, 0.0f,
        1.0f,  1.0f, 1.0f, 1.0f, 1.0f,  -1.0f, 1.0f, 0.0f,
    };
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)(2 * sizeof(float)));

    Shader brdf(shaderDir_ + "/brdf.vert", shaderDir_ + "/brdf.frag");
    brdf.use();
    glViewport(0, 0, brdfSize_, brdfSize_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);

    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
}

void IBL::bindForPBR(GLenum irradianceUnit, GLenum prefilterUnit,
                     GLenum brdfUnit) const {
    glActiveTexture(irradianceUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap_);
    glActiveTexture(prefilterUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap_);
    glActiveTexture(brdfUnit);
    glBindTexture(GL_TEXTURE_2D, brdfLUT_);
}

void IBL::renderSkybox(const glm::mat4& view, const glm::mat4& projection,
                       bool tonemap) const {
    skyboxShader_->use();
    // Strip translation so the skybox is centered on the camera.
    skyboxShader_->setMat4("uView", glm::mat4(glm::mat3(view)));
    skyboxShader_->setMat4("uProjection", projection);
    skyboxShader_->setInt("uEnvMap", 0);
    skyboxShader_->setInt("uTonemap", tonemap ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap_);

    glDepthFunc(GL_LEQUAL);
    cube_.draw();
    glDepthFunc(GL_LESS);
}
