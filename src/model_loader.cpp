#include "model_loader.h"

// Implementation lives in the linked tinyobjloader library; just use the API.
#include <tiny_obj_loader.h>

#include <cstdio>

std::unique_ptr<Mesh> loadOBJ(const std::string& path) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    bool ok = tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err,
                               path.c_str());
    if (!warn.empty()) std::fprintf(stderr, "OBJ warn: %s\n", warn.c_str());
    if (!err.empty()) std::fprintf(stderr, "OBJ err: %s\n", err.c_str());
    if (!ok || shapes.empty()) {
        std::fprintf(stderr, "Failed to load OBJ: %s\n", path.c_str());
        return nullptr;
    }

    std::vector<Vertex> verts;
    std::vector<unsigned int> indices;

    // Expand each face vertex (no dedup — simple and robust).
    for (const auto& shape : shapes) {
        size_t indexOffset = 0;
        for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); ++f) {
            int fv = shape.mesh.num_face_vertices[f];
            // Compute a flat normal in case the file lacks normals.
            glm::vec3 facePos[3];
            for (int v = 0; v < fv && v < 3; ++v) {
                auto idx = shape.mesh.indices[indexOffset + v];
                facePos[v] = {attrib.vertices[3 * idx.vertex_index + 0],
                              attrib.vertices[3 * idx.vertex_index + 1],
                              attrib.vertices[3 * idx.vertex_index + 2]};
            }
            glm::vec3 flatN = glm::normalize(
                glm::cross(facePos[1] - facePos[0], facePos[2] - facePos[0]));

            for (int v = 0; v < fv; ++v) {
                auto idx = shape.mesh.indices[indexOffset + v];
                Vertex vert{};
                vert.position = {attrib.vertices[3 * idx.vertex_index + 0],
                                 attrib.vertices[3 * idx.vertex_index + 1],
                                 attrib.vertices[3 * idx.vertex_index + 2]};
                if (idx.normal_index >= 0) {
                    vert.normal = {attrib.normals[3 * idx.normal_index + 0],
                                   attrib.normals[3 * idx.normal_index + 1],
                                   attrib.normals[3 * idx.normal_index + 2]};
                } else {
                    vert.normal = flatN;
                }
                if (idx.texcoord_index >= 0) {
                    vert.uv = {attrib.texcoords[2 * idx.texcoord_index + 0],
                               attrib.texcoords[2 * idx.texcoord_index + 1]};
                } else {
                    vert.uv = {0.0f, 0.0f};
                }
                indices.push_back((unsigned int)verts.size());
                verts.push_back(vert);
            }
            indexOffset += fv;
        }
    }

    std::printf("Loaded OBJ '%s': %zu vertices\n", path.c_str(), verts.size());
    return std::make_unique<Mesh>(verts, indices);
}
