// Renderer — Stage 3: directional shadow mapping (depth pass + PCF), on top of
// the Stage 2 fly camera, textures, and multiple lights.
//
// Usage:  renderer [path/to/model.obj]
//   No argument -> renders a procedural UV sphere above a ground plane.
//
// Controls: WASD move, Q/E down/up, mouse look, Esc quit.

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
#include <functional>
#include <memory>
#include <string>

#include "camera.h"
#include "mesh.h"
#include "model_loader.h"
#include "shader.h"
#include "shadow_map.h"

namespace {

int gWidth = 1280;
int gHeight = 720;
Camera gCamera(glm::vec3(0.0f, 2.5f, 6.0f));

float gLastX = gWidth / 2.0f;
float gLastY = gHeight / 2.0f;
bool gFirstMouse = true;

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
    float dy = gLastY - (float)ypos;  // reversed: y goes bottom->top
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
}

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
    glEnable(GL_DEPTH_TEST);

    Shader shader(std::string(SHADER_DIR) + "/basic.vert",
                  std::string(SHADER_DIR) + "/basic.frag");
    Shader depthShader(std::string(SHADER_DIR) + "/depth.vert",
                       std::string(SHADER_DIR) + "/depth.frag");

    // The shadow-caster object: an OBJ if given, else a procedural sphere.
    std::unique_ptr<Mesh> object;
    if (argc > 1) object = loadOBJ(argv[1]);
    if (!object) {
        object = std::make_unique<Mesh>(makeUVSphere());
        std::printf("Rendering procedural UV sphere.\n");
    }
    Mesh ground = makePlane(20.0f, 10.0f);

    GLuint texture = makeCheckerTexture();
    ShadowMap shadowMap(2048);

    // Transforms for the two scene objects (reused by both passes).
    const glm::vec3 objectCenter(0.0f, 1.5f, 0.0f);
    glm::mat4 objectModel = glm::translate(glm::mat4(1.0f), objectCenter);
    glm::mat4 groundModel(1.0f);

    // Draws the whole scene with whatever shader is bound (sets uModel only).
    auto renderScene = [&](Shader& s) {
        s.setMat4("uModel", groundModel);
        ground.draw();
        s.setMat4("uModel", objectModel);
        object->draw();
    };

    // Directional light + its orthographic light-space matrix.
    const glm::vec3 dirLightDir =
        glm::normalize(glm::vec3(-0.4f, -1.0f, -0.5f));
    const glm::vec3 dirLightColor(0.6f);

    struct PointLight {
        glm::vec3 position, color;
    };
    PointLight points[3] = {
        {{2.0f, 2.0f, 2.0f}, {0.9f, 0.2f, 0.2f}},
        {{-2.0f, 2.5f, 1.0f}, {0.2f, 0.4f, 0.9f}},
        {{0.0f, 2.0f, -2.0f}, {0.2f, 0.9f, 0.3f}},
    };

    float lastFrame = 0.0f;
    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;
        processInput(window, dt);

        // Build the light-space matrix (ortho frustum aimed at the scene).
        glm::vec3 lightPos = objectCenter - dirLightDir * 12.0f;
        glm::mat4 lightView =
            glm::lookAt(lightPos, objectCenter, glm::vec3(0, 1, 0));
        glm::mat4 lightProj =
            glm::ortho(-12.0f, 12.0f, -12.0f, 12.0f, 1.0f, 30.0f);
        glm::mat4 lightSpaceMatrix = lightProj * lightView;

        // ---- Pass 1: render scene depth from the light's POV ----
        depthShader.use();
        depthShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
        shadowMap.bindForWriting();
        // Cull front faces during the depth pass to reduce peter-panning.
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        renderScene(depthShader);
        glCullFace(GL_BACK);
        glDisable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // ---- Pass 2: shaded render from the camera, sampling the shadow map ----
        glViewport(0, 0, gWidth, gHeight);
        glClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();
        glm::mat4 view = gCamera.viewMatrix();
        glm::mat4 proj = glm::perspective(glm::radians(45.0f),
                                          (float)gWidth / (float)gHeight, 0.1f,
                                          100.0f);
        shader.setMat4("uView", view);
        shader.setMat4("uProjection", proj);
        shader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
        shader.setVec3("uViewPos", gCamera.position());

        shader.setVec3("uDirLight.direction", dirLightDir);
        shader.setVec3("uDirLight.color", dirLightColor);

        shader.setInt("uNumPointLights", 3);
        for (int i = 0; i < 3; ++i) {
            std::string p = "uPointLights[" + std::to_string(i) + "].";
            glm::vec3 pos = points[i].position;
            float a = now * 0.6f + i * 2.094f;
            pos = glm::vec3(pos.x * cos(a) - pos.z * sin(a), pos.y,
                            pos.x * sin(a) + pos.z * cos(a));
            shader.setVec3(p + "position", pos);
            shader.setVec3(p + "color", points[i].color);
            shader.setFloat(p + "constant", 1.0f);
            shader.setFloat(p + "linear", 0.09f);
            shader.setFloat(p + "quadratic", 0.032f);
        }

        shader.setFloat("uSpecularStrength", 0.5f);
        shader.setFloat("uShininess", 64.0f);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        shader.setInt("uAlbedo", 0);

        shadowMap.bindDepthTexture(GL_TEXTURE1);
        shader.setInt("uShadowMap", 1);

        renderScene(shader);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteTextures(1, &texture);
    glfwTerminate();
    return 0;
}
