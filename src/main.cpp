// Renderer — Stage 4a: Cook-Torrance PBR (metallic-roughness workflow) with
// HDR tone mapping + gamma, on top of the Stage 3 shadow mapping.
//
// The default scene is the classic PBR demo grid: rows vary metallic, columns
// vary roughness. Pass an OBJ to render it instead of the grid.
//
// Usage:  renderer [path/to/model.obj]
// Controls: WASD move, Q/E down/up, mouse look, Esc quit.

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "bloom.h"
#include "camera.h"
#include "gbuffer.h"
#include "ibl.h"
#include "mesh.h"
#include "model_loader.h"
#include "shader.h"
#include "shadow_map.h"

namespace {

int gWidth = 1280;
int gHeight = 720;
Camera gCamera(glm::vec3(0.0f, 3.0f, 11.0f));

float gLastX = gWidth / 2.0f;
float gLastY = gHeight / 2.0f;
bool gFirstMouse = true;

// G-buffer debug view: 0=normal render, 1=albedo, 2=normal, 3=position.
int gDebugMode = 0;

void framebufferSizeCallback(GLFWwindow*, int w, int h) {
    gWidth = w;
    gHeight = h;
    glViewport(0, 0, w, h);
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (gFirstMouse) {
        gLastX = (float)xpos;
        gLastY = (float)ypos;
        gFirstMouse = false;
    }
    float dx = (float)xpos - gLastX;
    float dy = gLastY - (float)ypos;
    gLastX = (float)xpos;
    gLastY = (float)ypos;
    gCamera.processMouse(dx, dy);
}

void processInput(GLFWwindow* w, float dt) {
    if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(w, true);
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Forward, dt);
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Backward, dt);
    if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Left, dt);
    if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Right, dt);
    if (glfwGetKey(w, GLFW_KEY_E) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Up, dt);
    if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS)
        gCamera.processKeyboard(Camera::Move::Down, dt);

    // Render modes: 0=forward, 1/2/3=G-buffer albedo/normal/position,
    // 4=deferred shading.
    if (glfwGetKey(w, GLFW_KEY_0) == GLFW_PRESS) gDebugMode = 0;
    if (glfwGetKey(w, GLFW_KEY_1) == GLFW_PRESS) gDebugMode = 1;
    if (glfwGetKey(w, GLFW_KEY_2) == GLFW_PRESS) gDebugMode = 2;
    if (glfwGetKey(w, GLFW_KEY_3) == GLFW_PRESS) gDebugMode = 3;
    if (glfwGetKey(w, GLFW_KEY_4) == GLFW_PRESS) gDebugMode = 4;
    if (glfwGetKey(w, GLFW_KEY_5) == GLFW_PRESS) gDebugMode = 5;
}

struct Sphere {
    glm::mat4 model;
    float metallic;
    float roughness;
};

}  // namespace

int main(int argc, char** argv) {
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to init GLFW\n");
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window =
        glfwCreateWindow(gWidth, gHeight, "Renderer", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Failed to create window\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "Failed to load OpenGL via GLAD\n");
        return -1;
    }
    std::printf("OpenGL %s\n", glGetString(GL_VERSION));
    std::printf(
        "Render modes:  0=forward  1=albedo  2=normal  3=position  "
        "4=deferred  5=deferred+bloom\n");
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

    Shader pbr(std::string(SHADER_DIR) + "/pbr.vert",
               std::string(SHADER_DIR) + "/pbr.frag");
    Shader depthShader(std::string(SHADER_DIR) + "/depth.vert",
                       std::string(SHADER_DIR) + "/depth.frag");

    Mesh sphere = makeUVSphere(48, 96, 1.0f);
    Mesh ground = makePlane(30.0f, 12.0f);
    GLuint checker = makeCheckerTexture();
    ShadowMap shadowMap(2048);

    // Optional custom model (replaces the sphere grid).
    std::unique_ptr<Mesh> customModel;
    if (argc > 1) customModel = loadOBJ(argv[1]);

    // Build the metallic/roughness demo grid.
    const int rows = 5;     // metallic 0 -> 1
    const int cols = 7;     // roughness ~0 -> 1
    const float spacing = 1.4f;
    const float sphereScale = 0.55f;
    std::vector<Sphere> spheres;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            float x = (c - (cols - 1) * 0.5f) * spacing;
            float y = sphereScale + r * spacing;  // stack upward off the ground
            glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
            m = glm::scale(m, glm::vec3(sphereScale));
            spheres.push_back(
                {m, (float)r / (rows - 1),
                 glm::clamp((float)c / (cols - 1), 0.05f, 1.0f)});
        }
    }

    const glm::vec3 sceneCenter(0.0f, rows * spacing * 0.5f, 0.0f);
    const glm::vec3 sphereAlbedo(0.62f, 0.12f, 0.12f);
    const glm::vec3 groundAlbedo(0.85f);

    // Lights
    const glm::vec3 dirLightDir =
        glm::normalize(glm::vec3(-0.4f, -1.0f, -0.5f));
    const glm::vec3 dirLightColor(3.0f);

    // Bake image-based lighting from a procedural sky (sun = -light dir).
    std::printf("Baking IBL...\n");
    IBL ibl(SHADER_DIR, -dirLightDir);
    std::printf("IBL ready.\n");

    struct PointLight {
        glm::vec3 position, color;
    };
    PointLight points[3] = {
        {{4.0f, 5.0f, 5.0f}, {180.0f, 60.0f, 60.0f}},
        {{-5.0f, 6.0f, 4.0f}, {50.0f, 90.0f, 180.0f}},
        {{0.0f, 7.0f, -5.0f}, {60.0f, 180.0f, 80.0f}},
    };

    // Renders the whole scene with `s`; setMaterial applies PBR params per draw.
    auto renderScene = [&](Shader& s, bool setMaterial) {
        // Ground
        s.setMat4("uModel", glm::mat4(1.0f));
        if (setMaterial) {
            s.setVec3("uAlbedo", groundAlbedo);
            s.setFloat("uMetallic", 0.0f);
            s.setFloat("uRoughness", 0.95f);
            s.setFloat("uAO", 1.0f);
            s.setInt("uUseAlbedoTex", 1);
        }
        ground.draw();

        if (setMaterial) s.setInt("uUseAlbedoTex", 0);

        if (customModel) {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), sceneCenter);
            s.setMat4("uModel", m);
            if (setMaterial) {
                s.setVec3("uAlbedo", sphereAlbedo);
                s.setFloat("uMetallic", 0.1f);
                s.setFloat("uRoughness", 0.45f);
                s.setFloat("uAO", 1.0f);
            }
            customModel->draw();
        } else {
            for (const auto& sp : spheres) {
                s.setMat4("uModel", sp.model);
                if (setMaterial) {
                    s.setVec3("uAlbedo", sphereAlbedo);
                    s.setFloat("uMetallic", sp.metallic);
                    s.setFloat("uRoughness", sp.roughness);
                    s.setFloat("uAO", 1.0f);
                }
                sphere.draw();
            }
        }
    };

    // Deferred-shading G-buffer. Verification step: the geometry pass fills it
    // and we visualize a target fullscreen (keys 1-3); key 0 is normal render.
    GBuffer gbuffer(gWidth, gHeight);
    Shader gbufferShader(std::string(SHADER_DIR) + "/gbuffer.vert",
                         std::string(SHADER_DIR) + "/gbuffer.frag");
    Shader debugShader(std::string(SHADER_DIR) + "/brdf.vert",
                       std::string(SHADER_DIR) + "/gbuffer_debug.frag");
    Shader deferredShader(std::string(SHADER_DIR) + "/brdf.vert",
                          std::string(SHADER_DIR) + "/deferred_lighting.frag");
    Bloom bloom(SHADER_DIR, gWidth, gHeight);

    const float quadVerts[] = {-1.0f, 1.0f,  0.0f, 1.0f, -1.0f, -1.0f,
                               0.0f,  0.0f,  1.0f, 1.0f, 1.0f,  1.0f,
                               1.0f,  -1.0f, 1.0f, 0.0f};
    GLuint quadVAO, quadVBO;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    float lastFrame = 0.0f;
    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;
        processInput(window, dt);

        // Light-space matrix sized to the scene.
        glm::vec3 lightPos = sceneCenter - dirLightDir * 20.0f;
        glm::mat4 lightView =
            glm::lookAt(lightPos, sceneCenter, glm::vec3(0, 1, 0));
        glm::mat4 lightProj =
            glm::ortho(-12.0f, 12.0f, -12.0f, 12.0f, 1.0f, 45.0f);
        glm::mat4 lightSpaceMatrix = lightProj * lightView;

        // ---- Pass 1: depth from the light ----
        depthShader.use();
        depthShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
        shadowMap.bindForWriting();
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        renderScene(depthShader, /*setMaterial=*/false);
        glCullFace(GL_BACK);
        glDisable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // ---- Pass 2: shaded PBR render ----
        glViewport(0, 0, gWidth, gHeight);
        glClearColor(0.02f, 0.03f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        pbr.use();
        glm::mat4 view = gCamera.viewMatrix();
        glm::mat4 proj = glm::perspective(glm::radians(45.0f),
                                          (float)gWidth / (float)gHeight, 0.1f,
                                          100.0f);
        pbr.setMat4("uView", view);
        pbr.setMat4("uProjection", proj);
        pbr.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
        pbr.setVec3("uViewPos", gCamera.position());

        pbr.setVec3("uDirLight.direction", dirLightDir);
        pbr.setVec3("uDirLight.color", dirLightColor);

        pbr.setInt("uNumPointLights", 3);
        for (int i = 0; i < 3; ++i) {
            std::string p = "uPointLights[" + std::to_string(i) + "].";
            pbr.setVec3(p + "position", points[i].position);
            pbr.setVec3(p + "color", points[i].color);
        }

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, checker);
        pbr.setInt("uAlbedoTex", 0);
        shadowMap.bindDepthTexture(GL_TEXTURE1);
        pbr.setInt("uShadowMap", 1);

        // Image-based lighting maps on units 2/3/4.
        ibl.bindForPBR(GL_TEXTURE2, GL_TEXTURE3, GL_TEXTURE4);
        pbr.setInt("uIrradianceMap", 2);
        pbr.setInt("uPrefilterMap", 3);
        pbr.setInt("uBrdfLUT", 4);
        pbr.setFloat("uMaxReflectionLod", ibl.maxReflectionLod());
        pbr.setInt("uUseIBL", 1);

        renderScene(pbr, /*setMaterial=*/true);

        // Environment background (drawn last, depth = far plane).
        ibl.renderSkybox(view, proj);

        // G-buffer verification: fill the MRT and blit a target fullscreen.
        if (gDebugMode != 0) {
            gbufferShader.use();
            gbufferShader.setMat4("uView", view);
            gbufferShader.setMat4("uProjection", proj);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, checker);
            gbufferShader.setInt("uAlbedoTex", 0);
            gbuffer.bindForWriting();
            renderScene(gbufferShader, /*setMaterial=*/true);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, gWidth, gHeight);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            if (gDebugMode <= 3) {
                // Visualize a single G-buffer target fullscreen.
                debugShader.use();
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, gbuffer.debugTexture(gDebugMode));
                debugShader.setInt("uTex", 0);
                debugShader.setInt("uMode", gDebugMode);
                glDisable(GL_DEPTH_TEST);
                glBindVertexArray(quadVAO);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                glBindVertexArray(0);
                glEnable(GL_DEPTH_TEST);
            } else {
                // Deferred shading. Mode 4 = direct to screen; mode 5 routes
                // through the HDR buffer for bloom post-processing.
                bool useBloom = (gDebugMode == 5);
                if (useBloom) bloom.bindHDR();  // render the scene into HDR

                deferredShader.use();
                gbuffer.bindTextures(GL_TEXTURE0, GL_TEXTURE1, GL_TEXTURE2,
                                     GL_TEXTURE3);
                deferredShader.setInt("gPosition", 0);
                deferredShader.setInt("gNormal", 1);
                deferredShader.setInt("gAlbedo", 2);
                deferredShader.setInt("gMaterial", 3);

                shadowMap.bindDepthTexture(GL_TEXTURE4);
                deferredShader.setInt("uShadowMap", 4);
                deferredShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);

                ibl.bindForPBR(GL_TEXTURE5, GL_TEXTURE6, GL_TEXTURE7);
                deferredShader.setInt("uIrradianceMap", 5);
                deferredShader.setInt("uPrefilterMap", 6);
                deferredShader.setInt("uBrdfLUT", 7);
                deferredShader.setFloat("uMaxReflectionLod",
                                        ibl.maxReflectionLod());

                deferredShader.setVec3("uViewPos", gCamera.position());
                deferredShader.setVec3("uDirLight.direction", dirLightDir);
                deferredShader.setVec3("uDirLight.color", dirLightColor);
                deferredShader.setInt("uNumPointLights", 3);
                for (int i = 0; i < 3; ++i) {
                    std::string p = "uPointLights[" + std::to_string(i) + "].";
                    deferredShader.setVec3(p + "position", points[i].position);
                    deferredShader.setVec3(p + "color", points[i].color);
                }
                deferredShader.setInt("uTonemap", useBloom ? 0 : 1);

                glDisable(GL_DEPTH_TEST);
                glBindVertexArray(quadVAO);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                glBindVertexArray(0);
                glEnable(GL_DEPTH_TEST);

                // Composite the environment over background pixels: bring the
                // G-buffer depth across, then draw the skybox where depth = far.
                GLuint sceneFBO = useBloom ? bloom.hdrFBO() : 0;
                gbuffer.blitDepthTo(sceneFBO, gWidth, gHeight);
                if (useBloom) {
                    glBindFramebuffer(GL_FRAMEBUFFER, bloom.hdrFBO());
                    glViewport(0, 0, gWidth, gHeight);
                }
                ibl.renderSkybox(view, proj, /*tonemap=*/!useBloom);

                // Post-process: extract bright, blur, composite + tone map.
                if (useBloom) bloom.process(gWidth, gHeight);
            }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteTextures(1, &checker);
    glfwTerminate();
    return 0;
}
