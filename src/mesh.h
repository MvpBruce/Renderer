#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

// Owns a VAO/VBO/EBO for an indexed triangle mesh.
class Mesh {
public:
    Mesh(const std::vector<Vertex>& vertices,
         const std::vector<unsigned int>& indices);
    ~Mesh();

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;

    void draw() const;
    size_t indexCount() const { return indexCount_; }

private:
    GLuint vao_ = 0, vbo_ = 0, ebo_ = 0;
    size_t indexCount_ = 0;
};

// Procedural geometry (no asset files required).
Mesh makeUVSphere(int stacks = 32, int slices = 64, float radius = 1.0f);
Mesh makeCube();
// A flat ground plane on the XZ axis (normal +Y), centered at the origin.
// `uvTiles` repeats the texture across the surface.
Mesh makePlane(float size = 20.0f, float uvTiles = 10.0f);

// Generates an 8x8 checkerboard RGB texture; returns the GL texture id.
GLuint makeCheckerTexture();
