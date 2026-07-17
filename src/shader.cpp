#include "shader.hpp"
#include <SDL3/SDL.h>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>

Shader::Shader(const std::string& vertexPath, const std::string& fragmentPath) {
    std::string vSrc = readFile(vertexPath);
    std::string fSrc = readFile(fragmentPath);

    GLuint vs = compile(GL_VERTEX_SHADER,   vSrc, vertexPath);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fSrc, fragmentPath);

    m_id = glCreateProgram();
    glAttachShader(m_id, vs);
    glAttachShader(m_id, fs);
    glLinkProgram(m_id);

    int ok; char log[512];
    glGetProgramiv(m_id, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(m_id, 512, nullptr, log);
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION,
            "LINK FALLITO (%s + %s): %s", vertexPath.c_str(), fragmentPath.c_str(), log);
    }

    // Gli shader object non servono più dopo il link
    glDeleteShader(vs);
    glDeleteShader(fs);
}

Shader::~Shader() {
    if (m_id) glDeleteProgram(m_id);
}

void Shader::use() const {
    glUseProgram(m_id);
}

std::string Shader::readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Shader non trovato: %s", path.c_str());
        return "";
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

GLuint Shader::compile(GLenum type, const std::string& src, const std::string& label) {
    GLuint shader = glCreateShader(type);
    const char* cstr = src.c_str();
    glShaderSource(shader, 1, &cstr, nullptr);
    glCompileShader(shader);

    int ok; char log[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glGetShaderInfoLog(shader, 512, nullptr, log);
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION,
            "COMPILE FALLITO (%s): %s", label.c_str(), log);
    }
    return shader;
}

// Cuore della classe: cerca la location in cache, altrimenti la risolve UNA volta.
GLint Shader::location(const std::string& name) const {
    auto it = m_uniformCache.find(name);
    if (it != m_uniformCache.end()) return it->second;

    GLint loc = glGetUniformLocation(m_id, name.c_str());
    if (loc == -1) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "Uniform '%s' non trovata nel programma %u", name.c_str(), m_id);
    }
    m_uniformCache[name] = loc;
    return loc;
}

void Shader::setMat4(const std::string& name, const glm::mat4& value) {
    glUniformMatrix4fv(location(name), 1, GL_FALSE, glm::value_ptr(value));
}
void Shader::setMat4v(const std::string& name, int count, const float* values) {
    glUniformMatrix4fv(location(name), count, GL_FALSE, values);
}
void Shader::setVec3(const std::string& name, const glm::vec3& value) {
    glUniform3fv(location(name), 1, glm::value_ptr(value));
}
void Shader::setInt(const std::string& name, int value) {
    glUniform1i(location(name), value);
}
void Shader::setFloat(const std::string& name, float value) {
    glUniform1f(location(name), value);
}

void Shader::setMat3(const std::string& name, const glm::mat3& value) {
    glUniformMatrix3fv(location(name), 1, GL_FALSE, glm::value_ptr(value));
}

void Shader::bindUniformBlock(const std::string& blockName, unsigned int bindingPoint) const {
    unsigned int index = glGetUniformBlockIndex(m_id, blockName.c_str());
    if (index != GL_INVALID_INDEX)
        glUniformBlockBinding(m_id, index, bindingPoint);
}