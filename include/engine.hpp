/**
 * @file engine.hpp
 * @brief Orchestratore del ciclo di vita del motore e dei sistemi ECS.
 */
#pragma once
#include <glad/glad.h>
#include <entt/entt.hpp>
#include <memory>
#include "window.hpp"
#include "shader.hpp"
#include <reactphysics3d/reactphysics3d.h>
#include "components.hpp"
#include "systems/day_night_system.hpp"
#include "systems/player_controller_system.hpp"
#include "systems/camera_system.hpp"


class Engine {
public:
    Engine();
    ~Engine();
    void run();

private:
    void initSystems();
    void handleInput();
    void update(float dt);
    void render();
    void updateAnimations(float dt);
    void drawDebugPanel();
    void drawDebugGrid();


    // Statistiche di rendering, azzerate a ogni frame
    int m_statDrawCalls = 0;
    int m_statTriangles = 0;
    int m_statRenderedEntities = 0;
    int m_gridSize = 50;

    bool m_showGrid = true;
    bool m_isRunning = true;
    bool m_isPaused = false;
    bool m_escapeHeld = false;
    bool m_jumpHeld = false;
    bool m_vHeld = false;
    bool m_showColliders = true;

    entt::registry m_registry;
    std::unique_ptr<Window> m_window;

    //Unico per tutto il gioco
    rp3d::PhysicsCommon m_physicsCommon;
    //Ce ne possono essere di piu, a seconda della fisica di una scena se è diversa o meno, sono gestiti da m_physicsCommon.
    rp3d::PhysicsWorld* m_physicsWorld = nullptr;

    const float m_physicsTimeStep = 1.0f / 60.0f;
    
    //variabili per visualizzazione collisionbox
    GLuint m_debugVAO;
    GLuint m_debugVBO;


    GLuint m_cameraUBO;
    GLuint m_shadowFBO = 0;


    //Sezione shadow-mapping
    GLuint m_shadowMap = 0;
    const int m_shadowSize = 2048;   // 1024 se vuoi alleggerire la GPU
    std::unique_ptr<Shader> m_depthShader;
    std::unique_ptr<Shader> m_depthSkinnedShader;

    void renderShadowPass(const glm::mat4& lightSpaceMatrix);
    glm::mat4 computeModel(const Transform& t, const MeshComponent& m); // helper anti-duplicazione
    
    std::unique_ptr<Shader> m_staticShader;
    std::unique_ptr<Shader> m_animatedShader;
    std::unique_ptr<Shader> m_debugShader;


    PlayerControllerSystem m_playerController;
    DayNightSystem m_dayNight;
    CameraSystem m_cameraSystem;


    //metodo e variabili per selezione e spostamento prefab nella scene
    void drawEditorPanel();
    entt::entity m_selectedEntity = entt::null;
    std::string m_currentScenePath;


    //FrustumCulling
    int m_statCulled;
};