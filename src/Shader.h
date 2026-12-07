#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>

// Thin wrapper around an OpenGL shader program.
// Vertex/fragment sources are ALWAYS read from external .vert/.frag files on
// disk at runtime and compiled from those strings — nothing is inlined here.
class Shader
{
public:
    unsigned int ID = 0;

    Shader() = default;
    Shader(const std::string& vertPath, const std::string& fragPath);

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // move support
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    ~Shader();

    void use() const;

    void setBool (const std::string& name, bool value) const;
    void setInt  (const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec3 (const std::string& name, const glm::vec3& value) const;
    void setVec3 (const std::string& name, float x, float y, float z) const;
    void setMat4 (const std::string& name, const glm::mat4& value) const;
    void setVec3Array(const std::string& name, int count, const float* data) const;
    void setFloatArray(const std::string& name, int count, const float* data) const;

private:
    void checkCompile(unsigned int shader, const std::string& type, const std::string& path) const;
};
