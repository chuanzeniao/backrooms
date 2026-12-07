#include "Shader.h"

#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>

namespace {

std::string readFile(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open())
        throw std::runtime_error("Shader: cannot open file: " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

} // namespace

Shader::Shader(const std::string& vertPath, const std::string& fragPath)
{
    std::string vertSrc;
    std::string fragSrc;
    try {
        vertSrc = readFile(vertPath);
        fragSrc = readFile(fragPath);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        throw;
    }

    const char* vCode = vertSrc.c_str();
    const char* fCode = fragSrc.c_str();

    unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex, 1, &vCode, nullptr);
    glCompileShader(vertex);
    checkCompile(vertex, "VERTEX", vertPath);

    unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment, 1, &fCode, nullptr);
    glCompileShader(fragment);
    checkCompile(fragment, "FRAGMENT", fragPath);

    ID = glCreateProgram();
    glAttachShader(ID, vertex);
    glAttachShader(ID, fragment);
    glLinkProgram(ID);

    int success = 0;
    glGetProgramiv(ID, GL_LINK_STATUS, &success);
    if (!success) {
        char info[1024];
        glGetProgramInfoLog(ID, 1024, nullptr, info);
        std::cerr << "Shader program link error:\n" << info << "\n";
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);
}

Shader::Shader(Shader&& other) noexcept : ID(other.ID) { other.ID = 0; }

Shader& Shader::operator=(Shader&& other) noexcept
{
    if (this != &other) { glDeleteProgram(ID); ID = other.ID; other.ID = 0; }
    return *this;
}

Shader::~Shader() { if (ID) glDeleteProgram(ID); }

void Shader::use() const { glUseProgram(ID); }

void Shader::setBool(const std::string& name, bool value) const
{ glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value); }

void Shader::setInt(const std::string& name, int value) const
{ glUniform1i(glGetUniformLocation(ID, name.c_str()), value); }

void Shader::setFloat(const std::string& name, float value) const
{ glUniform1f(glGetUniformLocation(ID, name.c_str()), value); }

void Shader::setVec3(const std::string& name, const glm::vec3& value) const
{ glUniform3f(glGetUniformLocation(ID, name.c_str()), value.x, value.y, value.z); }

void Shader::setVec3(const std::string& name, float x, float y, float z) const
{ glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z); }

void Shader::setMat4(const std::string& name, const glm::mat4& value) const
{ glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &value[0][0]); }

void Shader::setVec3Array(const std::string& name, int count, const float* data) const
{ glUniform3fv(glGetUniformLocation(ID, name.c_str()), count, data); }

void Shader::setFloatArray(const std::string& name, int count, const float* data) const
{ glUniform1fv(glGetUniformLocation(ID, name.c_str()), count, data); }

void Shader::checkCompile(unsigned int shader, const std::string& type, const std::string& path) const
{
    int success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char info[1024];
        glGetShaderInfoLog(shader, 1024, nullptr, info);
        std::cerr << "Shader (" << type << ") compile error in " << path << ":\n" << info << "\n";
    }
}
