#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>

// Compiles a vertex+fragment GLSL program from files and exposes
// typed uniform setters.
class Shader {
public:
    Shader(const std::string& vertPath, const std::string& fragPath);
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const;
    GLuint id() const { return id_; }

    void setInt(const std::string& name, int v) const;
    void setFloat(const std::string& name, float v) const;
    void setVec3(const std::string& name, const glm::vec3& v) const;
    void setMat4(const std::string& name, const glm::mat4& m) const;

private:
    GLint loc(const std::string& name) const;
    GLuint id_ = 0;
};
