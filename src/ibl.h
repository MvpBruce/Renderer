#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <memory>
#include <string>

#include "mesh.h"
#include "shader.h"

// Builds and owns the image-based-lighting resources from a procedural sky:
//   - environment cubemap (HDR)
//   - diffuse irradiance cubemap
//   - prefiltered specular cubemap (roughness across mips)
//   - BRDF integration LUT (2D)
// Everything is baked once in the constructor.
class IBL {
public:
    // `shaderDir` is the folder holding the IBL shaders; `sunDir` points toward
    // the sun (typically the negation of the directional light's direction).
    IBL(const std::string& shaderDir, const glm::vec3& sunDir);
    ~IBL();

    IBL(const IBL&) = delete;
    IBL& operator=(const IBL&) = delete;

    void bindForPBR(GLenum irradianceUnit, GLenum prefilterUnit,
                    GLenum brdfUnit) const;

    // Draws the environment as a background. Pass the camera view matrix;
    // translation is stripped internally. Set `tonemap` false to output linear
    // HDR (for the bloom path).
    void renderSkybox(const glm::mat4& view, const glm::mat4& projection,
                      bool tonemap = true) const;

    float maxReflectionLod() const { return maxMipLevels_ - 1.0f; }

private:
    void captureEnvironment(const glm::vec3& sunDir);
    void buildIrradiance();
    void buildPrefilter();
    void buildBRDF();

    Mesh cube_;
    GLuint envCubemap_ = 0;
    GLuint irradianceMap_ = 0;
    GLuint prefilterMap_ = 0;
    GLuint brdfLUT_ = 0;

    GLuint captureFBO_ = 0;
    GLuint captureRBO_ = 0;

    int envSize_ = 512;
    int irradianceSize_ = 32;
    int prefilterSize_ = 128;
    int brdfSize_ = 512;
    float maxMipLevels_ = 5.0f;

    std::string shaderDir_;
    std::unique_ptr<Shader> skyboxShader_;
};
