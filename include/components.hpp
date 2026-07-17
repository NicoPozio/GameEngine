/**
 * @file components.hpp
 * @brief Definizione delle strutture dati ECS per lo spazio tridimensionale.
 * Implementa il paradigma Data-Oriented Design (DOD) separando i dati dalla logica.
 */
#pragma once
#include <glm/glm.hpp>
#include <memory>
#include <vector>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <unordered_map>
#include <reactphysics3d/reactphysics3d.h>



struct AnimatorComponent {
    // Il nostro dizionario di traduzione (Stato -> Nome Reale)
    std::unordered_map<std::string, std::string> stateMap; 

    std::string currentAnimation = ""; 
    float currentTime = 0.0f;
    bool isPlaying = true;
    std::vector<glm::mat4> finalBoneMatrices = std::vector<glm::mat4>(100, glm::mat4(1.0f));
    bool lockAnimation=false;
    enum class JumpPhase { NONE, START, LOOP, LAND };
    JumpPhase jumpPhase = JumpPhase::NONE;

    // Nuova funzione: Chiede lo Stato ("walk"), non il nome reale
    void playState(const std::string& logicalState) {
        // Cerca se abbiamo mappato questo stato nel JSON
        if (stateMap.find(logicalState) != stateMap.end()) {
            std::string actualName = stateMap[logicalState];
            
            // Cambia animazione solo se è diversa da quella corrente
            if (currentAnimation != actualName) {
                currentAnimation = actualName;
                currentTime = 0.0f; // Riavvolge
            }
        }
    }
};


struct SpringArmComponent {
    float targetLength = 8.0f; 
    float currentLength = 8.0f; 
    float probeRadius = 0.5f; 
    glm::vec3 offset = glm::vec3(0.0f, 1.5f, 0.0f);
};

class Mesh;      // gia' presenti
class Texture;
struct Material; // <-- nuova forward declaration (Material vive ora in resource_manager.hpp)

struct MeshComponent {
    std::shared_ptr<Mesh> meshReference;
    glm::vec3 pivotOffset = glm::vec3(0.0f);
};
//Componente ECS di Material, grazie allo shared_ptr, piu componenti
//punteranno allo stesso material senza dover caricare in memoria la stessa texture
struct MaterialComponent{
    std::shared_ptr<Material> material;
};

struct Transform {
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 rotation = glm::vec3(0.0f);
    glm::vec3 scale = glm::vec3(1.0f);
};

//Velocity e Collider sono praticamente deprecati attualmente
// in favore di RigidBodyComponent
struct RigidBodyComponent{
    rp3d::RigidBody* body = nullptr;
    rp3d::Collider* collider = nullptr;
    rp3d::CollisionShape* shape = nullptr;

};

struct CameraComponent {
    bool isFirstPerson = false;
    float orbitDistance = 8.0f;
    float fov = 60.0f;
    float yaw = -90.0f;
    float pitch = 0.0f;
    glm::vec3 targetOffset = glm::vec3(0.0f, 1.5f, 0.0f);
    
    // QUESTI SONO FONDAMENTALI
    glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f); // Indica che il cielo è in alto sull'asse Y
    glm::vec3 right = glm::vec3(1.0f, 0.0f, 0.0f);
    float mouseSensitivity = 0.1f;
};

struct PointLightComponent {
    glm::vec3 color = glm::vec3(1.0f, 1.0f, 1.0f); // Luce bianca di default
    float intensity = 1.0f;
    
    // Attenuazione (decadimento quadratico della luce in base alla distanza)
    float constant = 1.0f;
    float linear = 0.09f;
    float quadratic = 0.032f;
};

struct Environment {
    // Luce direzionale (il sole): niente posizione, solo direzione
    glm::vec3 sunDirection = glm::vec3(-0.3f, -1.0f, -0.4f); // punta verso il basso
    glm::vec3 sunColor     = glm::vec3(1.0f, 0.95f, 0.85f);  // bianco caldo
    float     sunIntensity = 1.0f;

    // Ambiente (luce di riempimento uniforme)
    glm::vec3 ambientColor = glm::vec3(0.15f);

    // Fog
    bool      fogEnabled = true;
    glm::vec3 fogColor   = glm::vec3(0.5f, 0.55f, 0.6f);
    float     fogDensity = 0.02f;
};

struct PlayerTag {};

struct WorldClock{
    bool autoTime = true;
    bool enabled = true;
    float dayLength = 600.0f;
    float timeOfDay = 9.0f; //da 0 a 24
    float moonPhase = 1.0f; //0=nuova, 1= piena
};

struct PlayerInputState {
    bool jumpHeld = false;   // il salto era premuto il frame scorso?
};

struct RenderCamera {
    glm::mat4 view     = glm::mat4(1.0f);
    glm::vec3 position = glm::vec3(0.0f);
    float     fov      = 60.0f;
};


struct NameComponent {
    std::string name;
};

struct PrefabSource {
    std::string path;   // percorso del prefab da cui e' nata questa entita'
};