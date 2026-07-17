#include "resource_manager.hpp"
#include <SDL3/SDL.h>
#include <vector>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "error.hpp"
#include "tiny_obj_loader.h"
#include "stb_image.h"
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"

std::unordered_map<std::string, std::shared_ptr<Mesh>> ResourceManager::m_meshCache;
std::unordered_map<std::string, std::shared_ptr<Texture>> ResourceManager::m_textureCache;

// --- TEXTURE da file ---
Texture::Texture(const std::string& filepath) {
    glGenTextures(1, &m_ID);
    glBindTexture(GL_TEXTURE_2D, m_ID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(filepath.c_str(), &m_width, &m_height, &m_channels, 0);
    if (data) {
        GLenum format = (m_channels == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, m_width, m_height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    } else {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Errore caricamento texture: %s", filepath.c_str());
    }
    stbi_image_free(data);
}

// --- TEXTURE da dati grezzi (per le immagini incorporate nel glTF) ---
Texture::Texture(const unsigned char* data, int width, int height, int channels) {
    glGenTextures(1, &m_ID);
    glBindTexture(GL_TEXTURE_2D, m_ID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    GLenum format = (channels == 4) ? GL_RGBA : (channels == 3) ? GL_RGB : GL_RED;
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    m_width = width; m_height = height; m_channels = channels;
}

Texture::~Texture() { glDeleteTextures(1, &m_ID); }

void Texture::bind(unsigned int slot) const {
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, m_ID);
}

// --- MESH STATICA (.OBJ - 8 FLOAT) : una sola sotto-mesh ---
Mesh::Mesh(const std::string& filepath) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, filepath.c_str())) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Errore caricamento OBJ %s: %s", filepath.c_str(), err.c_str());
        return;
    }

    std::vector<float> vertices;
    glm::vec3 minB(1e9f), maxB(-1e9f);
    for (const auto& shape : shapes) {
        for (const auto& index : shape.mesh.indices) {
            float px = attrib.vertices[3*index.vertex_index+0];
            float py = attrib.vertices[3*index.vertex_index+1];
            float pz = attrib.vertices[3*index.vertex_index+2];
            vertices.push_back(px); vertices.push_back(py); vertices.push_back(pz);
            minB = glm::min(minB, glm::vec3(px,py,pz));
            maxB = glm::max(maxB, glm::vec3(px,py,pz));
            if (index.normal_index >= 0) {
                vertices.push_back(attrib.normals[3 * index.normal_index + 0]);
                vertices.push_back(attrib.normals[3 * index.normal_index + 1]);
                vertices.push_back(attrib.normals[3 * index.normal_index + 2]);
            } else { vertices.push_back(0.0f); vertices.push_back(1.0f); vertices.push_back(0.0f); }
            if (index.texcoord_index >= 0) {
                vertices.push_back(attrib.texcoords[2 * index.texcoord_index + 0]);
                vertices.push_back(attrib.texcoords[2 * index.texcoord_index + 1]);
            } else { vertices.push_back(0.0f); vertices.push_back(0.0f); }
        }
    }
    m_boundsCenter = (minB + maxB) * 0.5f;
    m_boundsRadius = glm::length(maxB - m_boundsCenter);

    SubMesh sm;
    sm.vertexCount   = vertices.size() / 8;
    sm.materialIndex = 0;
    glGenVertexArrays(1, &sm.VAO);
    glGenBuffers(1, &sm.VBO);
    glBindVertexArray(sm.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, sm.VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    int stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);                    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));  glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));  glEnableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    m_subMeshes.push_back(sm);
    m_materials.push_back(std::make_shared<Material>());
}

std::shared_ptr<Mesh> Mesh::loadGLTF(const std::string& filepath) {
    tinygltf::Model model;
    tinygltf::TinyGLTF loader;
    std::string err, warn;

    // Le texture del glTF hanno origine UV in alto: NON invertire in fase di decodifica
    stbi_set_flip_vertically_on_load(false);

    bool ret = false;
    if (filepath.length() >= 4 && filepath.substr(filepath.length() - 4) == ".glb")
        ret = loader.LoadBinaryFromFile(&model, &err, &warn, filepath);
    else
        ret = loader.LoadASCIIFromFile(&model, &err, &warn, filepath);

    if (!ret) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Errore GLTF %s: %s", filepath.c_str(), err.c_str());
        return nullptr;
    }

    auto meshPtr = std::shared_ptr<Mesh>(new Mesh());
    glm::vec3 minB(1e9f), maxB(-1e9f);


    std::function<void(int, glm::mat4)> processNode = [&](int nodeIndex, glm::mat4 parentMatrix) {
        const tinygltf::Node& node = model.nodes[nodeIndex];
        glm::mat4 localMatrix(1.0f);
        if (node.matrix.size() == 16) {
            localMatrix = glm::make_mat4(node.matrix.data());
        } else {
            glm::mat4 T(1.0f), R(1.0f), S(1.0f);
            if (node.translation.size() == 3) T = glm::translate(glm::mat4(1.0f), glm::vec3(node.translation[0], node.translation[1], node.translation[2]));
            if (node.rotation.size() == 4)    R = glm::mat4_cast(glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]));
            if (node.scale.size() == 3)       S = glm::scale(glm::mat4(1.0f), glm::vec3(node.scale[0], node.scale[1], node.scale[2]));
            localMatrix = T * R * S;
        }
        glm::mat4 globalMatrix = parentMatrix * localMatrix;

        if (node.mesh >= 0) {
            bool isSkinned = (node.skin >= 0);
            glm::mat4 meshMatrix = isSkinned ? glm::mat4(1.0f) : globalMatrix;
            glm::mat3 meshNormalMatrix = glm::transpose(glm::inverse(glm::mat3(meshMatrix)));

            const tinygltf::Mesh& gltfMesh = model.meshes[node.mesh];
            for (const auto& primitive : gltfMesh.primitives) {
                std::vector<float> vertices;   // <-- LOCALE alla primitiva

                auto getPtr = [&](const std::string& attrName, int index, int& compType) -> const unsigned char* {
                    if (primitive.attributes.find(attrName) == primitive.attributes.end()) return nullptr;
                    int accIdx = primitive.attributes.at(attrName);
                    const tinygltf::Accessor& acc = model.accessors[accIdx];
                    const tinygltf::BufferView& bv = model.bufferViews[acc.bufferView];
                    const tinygltf::Buffer& buf = model.buffers[bv.buffer];
                    compType = acc.componentType;
                    size_t stride = bv.byteStride;
                    if (stride == 0) {
                        int cSize = (acc.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT || acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) ? 4 :
                                    (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT || acc.componentType == TINYGLTF_COMPONENT_TYPE_SHORT) ? 2 : 1;
                        int tSize = (acc.type == TINYGLTF_TYPE_VEC2) ? 2 : (acc.type == TINYGLTF_TYPE_VEC3) ? 3 : (acc.type == TINYGLTF_TYPE_VEC4) ? 4 : 1;
                        stride = cSize * tSize;
                    }
                    return &buf.data[bv.byteOffset + acc.byteOffset + (index * stride)];
                };

                int vertexCount = 0;
                if (primitive.attributes.count("POSITION"))
                    vertexCount = model.accessors[primitive.attributes.at("POSITION")].count;
                else continue;

                std::vector<uint32_t> indices;
                if (primitive.indices >= 0) {
                    const tinygltf::Accessor& ia = model.accessors[primitive.indices];
                    const tinygltf::BufferView& ibv = model.bufferViews[ia.bufferView];
                    const tinygltf::Buffer& ib = model.buffers[ibv.buffer];
                    const unsigned char* data = &ib.data[ibv.byteOffset + ia.byteOffset];
                    if (ia.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
                        const uint16_t* b = reinterpret_cast<const uint16_t*>(data);
                        for (size_t i = 0; i < ia.count; ++i) indices.push_back(b[i]);
                    } else if (ia.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) {
                        const uint32_t* b = reinterpret_cast<const uint32_t*>(data);
                        for (size_t i = 0; i < ia.count; ++i) indices.push_back(b[i]);
                    } else if (ia.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
                        const uint8_t* b = reinterpret_cast<const uint8_t*>(data);
                        for (size_t i = 0; i < ia.count; ++i) indices.push_back(b[i]);
                    }
                } else {
                    for (int i = 0; i < vertexCount; ++i) indices.push_back(i);
                }

                int dummyType = 0, jointType = 0;
                for (uint32_t i : indices) {
                    const float* p = reinterpret_cast<const float*>(getPtr("POSITION", i, dummyType));
                    glm::vec4 worldPos = meshMatrix * glm::vec4(p[0], p[1], p[2], 1.0f);
                    minB = glm::min(minB, glm::vec3(worldPos));
                    maxB = glm::max(maxB, glm::vec3(worldPos));
                    vertices.push_back(worldPos.x); vertices.push_back(worldPos.y); vertices.push_back(worldPos.z);

                    const float* n = reinterpret_cast<const float*>(getPtr("NORMAL", i, dummyType));
                    if (n) { glm::vec3 wn = glm::normalize(meshNormalMatrix * glm::vec3(n[0], n[1], n[2]));
                             vertices.push_back(wn.x); vertices.push_back(wn.y); vertices.push_back(wn.z); }
                    else   { vertices.push_back(0.0f); vertices.push_back(1.0f); vertices.push_back(0.0f); }

                    const float* u = reinterpret_cast<const float*>(getPtr("TEXCOORD_0", i, dummyType));
                    if (u) { vertices.push_back(u[0]); vertices.push_back(u[1]); }
                    else   { vertices.push_back(0.0f); vertices.push_back(0.0f); }

                    const unsigned char* jPtr = getPtr("JOINTS_0", i, jointType);
                    if (jPtr) {
                        if (jointType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
                            const uint8_t* j = reinterpret_cast<const uint8_t*>(jPtr);
                            vertices.push_back((float)j[0]); vertices.push_back((float)j[1]); vertices.push_back((float)j[2]); vertices.push_back((float)j[3]);
                        } else if (jointType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
                            const uint16_t* j = reinterpret_cast<const uint16_t*>(jPtr);
                            vertices.push_back((float)j[0]); vertices.push_back((float)j[1]); vertices.push_back((float)j[2]); vertices.push_back((float)j[3]);
                        }
                    } else { vertices.push_back(0.0f); vertices.push_back(0.0f); vertices.push_back(0.0f); vertices.push_back(0.0f); }

                    const float* w = reinterpret_cast<const float*>(getPtr("WEIGHTS_0", i, dummyType));
                    if (w) { vertices.push_back(w[0]); vertices.push_back(w[1]); vertices.push_back(w[2]); vertices.push_back(w[3]); }
                    else   { vertices.push_back(1.0f); vertices.push_back(0.0f); vertices.push_back(0.0f); vertices.push_back(0.0f); }
                }

                // Crea la sotto-mesh per QUESTA primitiva
                SubMesh sm;
                sm.vertexCount   = vertices.size() / 16;
                sm.materialIndex = (primitive.material >= 0) ? primitive.material : 0;
                glGenVertexArrays(1, &sm.VAO);
                glGenBuffers(1, &sm.VBO);
                glBindVertexArray(sm.VAO);
                glBindBuffer(GL_ARRAY_BUFFER, sm.VBO);
                glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
                int stride = 16 * sizeof(float);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);                     glEnableVertexAttribArray(0);
                glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));   glEnableVertexAttribArray(1);
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));   glEnableVertexAttribArray(2);
                glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));   glEnableVertexAttribArray(3);
                glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, (void*)(12 * sizeof(float)));  glEnableVertexAttribArray(4);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
                glBindVertexArray(0);
                meshPtr->m_subMeshes.push_back(sm);
            }
        }
        for (int childIndex : node.children) processNode(childIndex, globalMatrix);
    };

    const tinygltf::Scene& scene = model.scenes[model.defaultScene > -1 ? model.defaultScene : 0];
    for (int nodeIndex : scene.nodes) processNode(nodeIndex, glm::mat4(1.0f));

    // --- Materiali dal glTF (colore base + texture base) ---
    for (const auto& gltfMat : model.materials) {
        auto material = std::make_shared<Material>();
        const auto& pbr = gltfMat.pbrMetallicRoughness;
        if (pbr.baseColorFactor.size() == 4)
            material->color = glm::vec3(pbr.baseColorFactor[0], pbr.baseColorFactor[1], pbr.baseColorFactor[2]);
        if (pbr.baseColorTexture.index >= 0) {
            int imgIndex = model.textures[pbr.baseColorTexture.index].source;
            if (imgIndex >= 0) {
                const tinygltf::Image& img = model.images[imgIndex];
                if (!img.image.empty())
                    material->diffuse = std::make_shared<Texture>(img.image.data(), img.width, img.height, img.component);
            }
        }
        meshPtr->m_materials.push_back(material);
    }
    if (meshPtr->m_materials.empty())
        meshPtr->m_materials.push_back(std::make_shared<Material>());

    // =========================================================================
    // ESTRAZIONE ANIMAZIONI  (identica a prima)
    // =========================================================================
    auto getRawData = [&](int accessorIndex, int& count, int& compType) -> const unsigned char* {
        if (accessorIndex < 0) return nullptr;
        const tinygltf::Accessor& acc = model.accessors[accessorIndex];
        const tinygltf::BufferView& bv = model.bufferViews[acc.bufferView];
        const tinygltf::Buffer& buf = model.buffers[bv.buffer];
        count = acc.count; compType = acc.componentType;
        return &buf.data[bv.byteOffset + acc.byteOffset];
    };

    std::unordered_map<int, int> nodeToBoneMap;
    if (!model.skins.empty()) {
        const tinygltf::Skin& skin = model.skins[0];
        for (size_t i = 0; i < skin.joints.size(); i++) nodeToBoneMap[skin.joints[i]] = i;
        meshPtr->m_boneParents.assign(skin.joints.size(), -1);
        for (size_t i = 0; i < skin.joints.size(); i++) {
            const tinygltf::Node& jointNode = model.nodes[skin.joints[i]];
            for (int childNodeIndex : jointNode.children) {
                auto it = nodeToBoneMap.find(childNodeIndex);
                if (it != nodeToBoneMap.end()) meshPtr->m_boneParents[it->second] = (int)i;
            }
        }
        int count, type;
        const float* ibmData = (const float*)getRawData(skin.inverseBindMatrices, count, type);
        if (ibmData)
            for (int i = 0; i < count; i++)
                meshPtr->m_inverseBindMatrices.push_back(glm::make_mat4(ibmData + (i * 16)));
    }

    if (!model.animations.empty() && !nodeToBoneMap.empty()) {
        for (size_t a = 0; a < model.animations.size(); ++a) {
            const tinygltf::Animation& anim = model.animations[a];
            std::string animName = anim.name.empty() ? "Anim_" + std::to_string(a) : anim.name;
            AnimationClip clip;
            clip.tracks.resize(nodeToBoneMap.size());
            clip.duration = 0.0f;
            for (const auto& channel : anim.channels) {
                int targetNode = channel.target_node;
                if (nodeToBoneMap.find(targetNode) == nodeToBoneMap.end()) continue;
                int boneId = nodeToBoneMap[targetNode];
                const tinygltf::AnimationSampler& sampler = anim.samplers[channel.sampler];
                int count, type;
                const float* timeData = (const float*)getRawData(sampler.input, count, type);
                std::vector<float> times(timeData, timeData + count);
                const float* valData = (const float*)getRawData(sampler.output, count, type);
                if (channel.target_path == "translation") {
                    clip.tracks[boneId].positionTimes = times;
                    for (int i = 0; i < count; i++) clip.tracks[boneId].positions.push_back(glm::vec3(valData[i*3], valData[i*3+1], valData[i*3+2]));
                } else if (channel.target_path == "rotation") {
                    clip.tracks[boneId].rotationTimes = times;
                    for (int i = 0; i < count; i++) clip.tracks[boneId].rotations.push_back(glm::quat(valData[i*4+3], valData[i*4], valData[i*4+1], valData[i*4+2]));
                } else if (channel.target_path == "scale") {
                    clip.tracks[boneId].scaleTimes = times;
                    for (int i = 0; i < count; i++) clip.tracks[boneId].scales.push_back(glm::vec3(valData[i*3], valData[i*3+1], valData[i*3+2]));
                }
                if (!times.empty() && times.back() > clip.duration) clip.duration = times.back();
            }
            meshPtr->m_animations[animName] = clip;
        }
    }
    meshPtr->m_boundsCenter = (minB + maxB) * 0.5f;
    meshPtr->m_boundsRadius = glm::length(maxB - meshPtr->m_boundsCenter);
    return meshPtr;
}

void Mesh::drawSubMesh(size_t i) const {
    GE_ASSERT(i < m_subMeshes.size(), "indice sotto-mesh fuori range");
    const SubMesh& sm = m_subMeshes[i];
    glBindVertexArray(sm.VAO);
    glDrawArrays(GL_TRIANGLES, 0, sm.vertexCount);
}

Mesh::~Mesh() {
    for (auto& sm : m_subMeshes) {
        glDeleteVertexArrays(1, &sm.VAO);
        glDeleteBuffers(1, &sm.VBO);
    }
}

// --- RESOURCE MANAGER ---
std::shared_ptr<Texture> ResourceManager::getTexture(const std::string& filepath) {
    auto it = m_textureCache.find(filepath);
    if (it != m_textureCache.end()) return it->second;
    auto texture = std::make_shared<Texture>(filepath);
    m_textureCache[filepath] = texture;
    return texture;
}

std::shared_ptr<Mesh> ResourceManager::getMesh(const std::string& filepath) {
    auto it = m_meshCache.find(filepath);
    if (it != m_meshCache.end()) return it->second;
    std::shared_ptr<Mesh> mesh = nullptr;
    if (filepath.length() >= 4 && (filepath.substr(filepath.length() - 4) == ".glb" ||
        (filepath.length() >= 5 && filepath.substr(filepath.length() - 5) == ".gltf")))
        mesh = Mesh::loadGLTF(filepath);
    else
        mesh = std::make_shared<Mesh>(filepath);
    if (mesh) m_meshCache[filepath] = mesh;
    return mesh;
}

void ResourceManager::clear() {
    m_meshCache.clear();
    m_textureCache.clear();
}