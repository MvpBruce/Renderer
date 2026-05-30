// Renderer — Stage 2: fly camera, textured meshes, multiple lights, and
// optional OBJ model loading.
//
// Usage:  renderer [path/to/model.obj]
//   No argument -> renders a procedural UV sphere with a checker texture.
//
// Controls: WASD move, Q/E down/up, mouse look, Esc quit.

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
#include <memory>
#include <string>

#include "camera.h"
#include "mesh.h"
#include "model_loader.h"
#include "shader.h"

namespace {

int gWidth = 1280;
int gHeight = 720;
Camera gCamera(glm::vec3(0.0f, 0.0f, 4.0f));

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

    // Either load an OBJ from argv[1], or fall back to a procedural sphere.
    std::unique_ptr<Mesh> mesh;
    if (argc > 1) {
        mesh = loadOBJ(argv[1]);
    }
    if (!mesh) {
        mesh = std::make_unique<Mesh>(makeUVSphere());
        std::printf("Rendering procedural UV sphere.\n");
    }

    GLuint texture = makeCheckerTexture();

    // Lights
    const glm::vec3 dirLightDir = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.5f));
    const glm::vec3 dirLightColor(0.45f);

    struct PointLight {
        glm::vec3 position, color;
    };
    PointLight points[3] = {
        {{2.0f, 1.0f, 2.0f}, {0.9f, 0.2f, 0.2f}},
        {{-2.0f, 1.5f, 1.0f}, {0.2f, 0.4f, 0.9f}},
        {{0.0f, -2.0f, 2.0f}, {0.2f, 0.9f, 0.3f}},
    };

    float lastFrame = 0.0f;
    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        processInput(window, dt);

        glClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();

        glm::mat4 model(1.0f);
        glm::mat4 view = gCamera.viewMatrix();
        glm::mat4 proj = glm::perspective(glm::radians(45.0f),
                                          (float)gWidth / (float)gHeight, 0.1f,
                                          100.0f);
        shader.setMat4("uModel", model);
        shader.setMat4("uView", view);
        shader.setMat4("uProjection", proj);
        shader.setVec3("uViewPos", gCamera.position());

        shader.setVec3("uDirLight.direction", dirLightDir);
        shader.setVec3("uDirLight.color", dirLightColor);

        shader.setInt("uNumPointLights", 3);
        for (int i = 0; i < 3; ++i) {
            std::string p = "uPointLights[" + std::to_string(i) + "].";
            // Make the point lights orbit so the lighting is obviously dynamic.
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

        mesh->draw();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteTextures(1, &texture);
    glfwTerminate();
    return 0;
}
