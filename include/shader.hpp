/**
 * @file shader.hpp
 * @brief Incapsula un programma shader OpenGL: caricamento da file, compilazione,
 *        link, error-checking e cache delle uniform location.
 */
#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

class Shader {
public:
    Shader(const std::string& vertexPath, const std::string& fragmentPath);
    ~Shader();

    // Una risorsa GPU non si copia (deallocherebbe il programma due volte)
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const;
    GLuint id() const { return m_id; }

    // Setter con cache interna delle location
    void setMat4 (const std::string& name, const glm::mat4& value);
    void setMat4v(const std::string& name, int count, const float* values);
    void setVec3 (const std::string& name, const glm::vec3& value);
    void setInt  (const std::string& name, int value);
    void setFloat(const std::string& name, float value);
    void setMat3(const std::string& name, const glm::mat3& value);
    void bindUniformBlock(const std::string& blockName, unsigned int bindingPoint) const;

private:
    GLuint m_id = 0;
    // mutable perché la cache si popola anche da metodi const (setter logicamente const)
    mutable std::unordered_map<std::string, GLint> m_uniformCache;

    GLint location(const std::string& name) const;
    static std::string readFile(const std::string& path);
    static GLuint compile(GLenum type, const std::string& src, const std::string& label);
};