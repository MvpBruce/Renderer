#include "mesh.h"

#include <cmath>
#include <cstdint>

Mesh::Mesh(const std::vector<Vertex>& vertices,
           const std::vector<unsigned int>& indices)
    : indexCount_(indices.size()) {
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex),
                 vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 indices.size() * sizeof(unsigned int), indices.data(),
                 GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, position));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

Mesh::~Mesh() {
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
}

Mesh::Mesh(Mesh&& o) noexcept
    : vao_(o.vao_), vbo_(o.vbo_), ebo_(o.ebo_), indexCount_(o.indexCount_) {
    o.vao_ = o.vbo_ = o.ebo_ = 0;
    o.indexCount_ = 0;
}

void Mesh::draw() const {
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, (GLsizei)indexCount_, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

Mesh makeUVSphere(int stacks, int slices, float radius) {
    std::vector<Vertex> verts;
    std::vector<unsigned int> indices;
    const float pi = 3.14159265358979323846f;

    for (int i = 0; i <= stacks; ++i) {
        float v = (float)i / stacks;        // 0..1 top->bottom
        float phi = v * pi;                 // 0..pi
        for (int j = 0; j <= slices; ++j) {
            float u = (float)j / slices;    // 0..1 around
            float theta = u * 2.0f * pi;    // 0..2pi

            glm::vec3 n{std::sin(phi) * std::cos(theta), std::cos(phi),
                        std::sin(phi) * std::sin(theta)};
            verts.push_back({n * radius, n, {u, v}});
        }
    }

    int stride = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            unsigned int a = i * stride + j;
            unsigned int b = a + stride;
            indices.insert(indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return Mesh(verts, indices);
}

Mesh makeCube() {
    // 24 vertices (4 per face) so each face has correct normals + UVs.
    const glm::vec3 n[6] = {{0, 0, 1},  {0, 0, -1}, {-1, 0, 0},
                            {1, 0, 0},  {0, 1, 0},  {0, -1, 0}};
    const glm::vec3 faces[6][4] = {
        {{-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}},
        {{0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}},
        {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, -0.5f}},
        {{0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}},
        {{-0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}},
        {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, 0.5f}},
    };
    const glm::vec2 uv[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

    std::vector<Vertex> verts;
    std::vector<unsigned int> indices;
    for (int f = 0; f < 6; ++f) {
        unsigned int base = (unsigned int)verts.size();
        for (int k = 0; k < 4; ++k)
            verts.push_back({faces[f][k], n[f], uv[k]});
        indices.insert(indices.end(),
                       {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return Mesh(verts, indices);
}

Mesh makePlane(float size, float uvTiles) {
    float h = size * 0.5f;
    std::vector<Vertex> verts = {
        {{-h, 0.0f, -h}, {0, 1, 0}, {0.0f, 0.0f}},
        {{-h, 0.0f, h}, {0, 1, 0}, {0.0f, uvTiles}},
        {{h, 0.0f, h}, {0, 1, 0}, {uvTiles, uvTiles}},
        {{h, 0.0f, -h}, {0, 1, 0}, {uvTiles, 0.0f}},
    };
    std::vector<unsigned int> indices = {0, 1, 2, 0, 2, 3};
    return Mesh(verts, indices);
}

GLuint makeCheckerTexture() {
    const int N = 256;
    const int cell = 32;
    std::vector<uint8_t> pixels(N * N * 3);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            bool on = ((x / cell) + (y / cell)) % 2 == 0;
            uint8_t c = on ? 220 : 60;
            int i = (y * N + x) * 3;
            pixels[i + 0] = c;
            pixels[i + 1] = c;
            pixels[i + 2] = on ? 220 : 90;  // slight blue tint on dark cells
        }
    }

    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, N, N, 0, GL_RGB, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return tex;
}
