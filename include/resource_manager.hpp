/**
 * @file resource_manager.hpp
 * @brief Gestore centralizzato delle risorse hardware (Asset Management).
 * Implementa il pattern Flyweight per evitare duplicazioni in memoria video.
 */
#pragma once
#include <glad/glad.h>
#include <string>
#include <unordered_map>
#include <memory>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

struct BoneAnimationTrack {
    std::vector<float> positionTimes;
    std::vector<glm::vec3> positions;
    std::vector<float> rotationTimes;
    std::vector<glm::quat> rotations;
    std::vector<float> scaleTimes;
    std::vector<glm::vec3> scales;
};

struct AnimationClip {
    std::vector<BoneAnimationTrack> tracks;
    float duration = 0.0f;
};

class Texture {
public:
    Texture(const std::string& filepath);
    Texture(const unsigned char* data, int width, int height, int channels); // glTF embedded
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    void bind(unsigned int slot = 0) const;

private:
    unsigned int m_ID;
    int m_width, m_height, m_channels;
};

// Aspetto di una superficie: sta qui perche' referenzia Texture (risorsa di rendering)
struct Material {
    std::shared_ptr<Texture> diffuse;
    glm::vec3 color = glm::vec3(1.0f);
    // futuro (PBR): float roughness, metallic; ...
};

struct SubMesh {
    unsigned int VAO = 0, VBO = 0;
    int vertexCount = 0;
    int materialIndex = 0;   // indice nel vettore m_materials della Mesh
};

class Mesh {
public:
    Mesh(const std::string& filepath);           // OBJ
    ~Mesh();
    static std::shared_ptr<Mesh> loadGLTF(const std::string& filepath);

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    glm::vec3 boundsCenter() const { return m_boundsCenter; }
    float     boundsRadius() const { return m_boundsRadius; }

    const std::vector<SubMesh>&                   subMeshes() const { return m_subMeshes; }
    const std::vector<std::shared_ptr<Material>>& materials() const { return m_materials; }
    void drawSubMesh(size_t i) const;

    std::unordered_map<std::string, AnimationClip> m_animations;
    std::vector<glm::mat4> m_inverseBindMatrices;
    std::vector<int> m_boneParents;

private:
    Mesh() = default;
    std::vector<SubMesh> m_subMeshes;
    std::vector<std::shared_ptr<Material>> m_materials;
    glm::vec3 m_boundsCenter = glm::vec3(0.0f);
    float     m_boundsRadius = 0.0f;
};

class ResourceManager {
public:
    static std::shared_ptr<Mesh> getMesh(const std::string& filepath);
    static std::shared_ptr<Texture> getTexture(const std::string& filepath);
    static void clear();

private:
    static std::unordered_map<std::string, std::shared_ptr<Mesh>> m_meshCache;
    static std::unordered_map<std::string, std::shared_ptr<Texture>> m_textureCache;
};