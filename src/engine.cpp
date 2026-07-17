#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <iterator>
#include "scene_serializer.hpp"
#include "resource_manager.hpp"
#include "raycast_callback.hpp"
#include <glad/glad.h>
#include "engine.hpp"
#include <SDL3/SDL.h>
#include "time.hpp"
#include "input.hpp"
#include "components.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "error.hpp"


struct Frustum {
    glm::vec4 planes[6];
    void extract(const glm::mat4& m) {
        glm::vec4 r0(m[0][0], m[1][0], m[2][0], m[3][0]);
        glm::vec4 r1(m[0][1], m[1][1], m[2][1], m[3][1]);
        glm::vec4 r2(m[0][2], m[1][2], m[2][2], m[3][2]);
        glm::vec4 r3(m[0][3], m[1][3], m[2][3], m[3][3]);
        planes[0] = r3 + r0; planes[1] = r3 - r0;   // left/right
        planes[2] = r3 + r1; planes[3] = r3 - r1;   // bottom/top
        planes[4] = r3 + r2; planes[5] = r3 - r2;   // near/far
        for (auto& p : planes) p /= glm::length(glm::vec3(p));
    }
    bool sphereVisible(const glm::vec3& c, float radius) const {
        for (int i = 0; i < 6; i++)
            if (glm::dot(glm::vec3(planes[i]), c) + planes[i].w < -radius) return false;
        return true;
    }
};

void Engine::drawDebugPanel() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::Begin("Debug");
    auto& env   = m_registry.ctx().get<Environment>();
    auto& clock = m_registry.ctx().get<WorldClock>();

    // --- PRESTAZIONI ---
    if (ImGui::CollapsingHeader("Prestazioni", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("FPS: %.0f", io.Framerate);
        ImGui::Text("Frame time: %.3f ms", 1000.0f / io.Framerate);

        static float history[120] = {};
        static int offset = 0;
        history[offset] = 1000.0f / io.Framerate;
        offset = (offset + 1) % IM_ARRAYSIZE(history);
        ImGui::PlotLines("##frametime", history, IM_ARRAYSIZE(history), offset,
                         "Frame time (ms)", 0.0f, 33.0f, ImVec2(0, 60));
    }

    // --- RENDERING ---
    if (ImGui::CollapsingHeader("Rendering", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("Draw calls:        %d", m_statDrawCalls);
        ImGui::Text("Entita' disegnate: %d", m_statRenderedEntities);
        ImGui::Text("Culled (fuori vista): %d", m_statCulled);
        ImGui::Text("Triangoli:         %d", m_statTriangles);
        ImGui::Separator();
        ImGui::Checkbox("Mostra collision box", &m_showColliders);
        ImGui::Checkbox("Mostra griglia/assi",  &m_showGrid);
        ImGui::SliderInt("Dimensione griglia",  &m_gridSize, 10, 200);
    }

    // --- SCENA (ECS) ---
    if (ImGui::CollapsingHeader("Scena")) {
        auto count = [&](auto view) { int n = 0; for (auto e : view) { (void)e; ++n; } return n; };
        ImGui::Text("Mesh:         %d", count(m_registry.view<MeshComponent>()));
        ImGui::Text("Corpi fisici: %d", count(m_registry.view<RigidBodyComponent>()));
        ImGui::Text("Luci:         %d", count(m_registry.view<PointLightComponent>()));
    }

    // --- LUCI ---
    if (ImGui::CollapsingHeader("Luci")) {
        int idx = 0;
        for (auto e : m_registry.view<PointLightComponent>()) {
            auto& pl = m_registry.get<PointLightComponent>(e);
            ImGui::PushID(idx);
            ImGui::Text("Luce %d", idx);
            ImGui::ColorEdit3 ("Colore",     &pl.color.x);
            ImGui::SliderFloat("Intensita'", &pl.intensity, 0.0f, 10.0f);
            ImGui::SliderFloat("Linear",     &pl.linear,    0.0f, 1.0f);
            ImGui::SliderFloat("Quadratic",  &pl.quadratic, 0.0f, 2.0f);
            ImGui::Separator();
            ImGui::PopID();
            idx++;
        }
    }

    // --- AMBIENTE ---
    if (ImGui::CollapsingHeader("Ambiente", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat3("Direzione sole",  &env.sunDirection.x, -1.0f, 1.0f);
        ImGui::ColorEdit3  ("Colore sole",     &env.sunColor.x);
        ImGui::SliderFloat ("Intensita' sole", &env.sunIntensity, 0.0f, 3.0f);
        ImGui::ColorEdit3  ("Ambiente",        &env.ambientColor.x);
        ImGui::Separator();
        ImGui::Checkbox    ("Fog",             &env.fogEnabled);
        ImGui::ColorEdit3  ("Colore fog",      &env.fogColor.x);
        ImGui::SliderFloat ("Densita' fog",    &env.fogDensity, 0.0f, 0.2f);

        // --- Ciclo giorno/notte (dati dal WorldClock nel contesto) ---
        ImGui::Separator();
        ImGui::TextDisabled("Ciclo giorno/notte");
        ImGui::Checkbox    ("Ciclo attivo",      &clock.enabled);
        ImGui::Checkbox    ("Tempo automatico",  &clock.autoTime);
        ImGui::SliderFloat ("Ora del giorno",    &clock.timeOfDay, 0.0f, 24.0f);
        ImGui::SliderFloat ("Durata giorno (s)", &clock.dayLength, 10.0f, 600.0f);
        ImGui::SliderFloat ("Fase lunare",       &clock.moonPhase, 0.0f, 1.0f);
    }

    // --- MEMORIA ---
    if (ImGui::CollapsingHeader("Memoria", ImGuiTreeNodeFlags_DefaultOpen)) {
        PROCESS_MEMORY_COUNTERS pmc;
        if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
            ImGui::Text("RAM (working set): %.1f MB", pmc.WorkingSetSize / (1024.0f * 1024.0f));
        }
        ImGui::TextDisabled("Se sale di continuo -> possibile leak");
    }

    ImGui::End();
}

void Engine::drawEditorPanel() {
    ImGui::Begin("Editor");
    if (ImGui::Button("Salva scena")) {
        SceneSerializer::saveScene(m_registry, m_currentScenePath);
    }
    ImGui::Separator();

    // --- Lista delle entità piazzabili (quelle con Transform) ---
    ImGui::TextDisabled("Entita' nella scena");
    ImGui::BeginChild("lista_entita", ImVec2(0, 130), true);
    int idx = 0;
    for (auto e : m_registry.view<Transform>()) {
        std::string label = m_registry.all_of<NameComponent>(e)
            ? m_registry.get<NameComponent>(e).name
            : ("Entita' " + std::to_string(idx));
        ImGui::PushID(idx);
        if (ImGui::Selectable(label.c_str(), m_selectedEntity == e))
            m_selectedEntity = e;
        ImGui::PopID();
        idx++;
    }
    ImGui::EndChild();

    ImGui::Separator();

    // --- Editor della selezione ---
    if (m_registry.valid(m_selectedEntity) && m_registry.all_of<Transform>(m_selectedEntity)) {
        auto& t = m_registry.get<Transform>(m_selectedEntity);

        bool moved = false;
        moved |= ImGui::DragFloat3("Posizione", &t.position.x, 0.1f);
        moved |= ImGui::DragFloat3("Rotazione", &t.rotation.x, 0.01f);
        ImGui::DragFloat3("Scala", &t.scale.x, 0.05f);   // la scala e' solo grafica

        // Se ha un corpo fisico, sincronizzalo quando sposti/ruoti
        if (moved && m_registry.all_of<RigidBodyComponent>(m_selectedEntity)) {
            auto& rb = m_registry.get<RigidBodyComponent>(m_selectedEntity);
            if (rb.body) {
                glm::quat q(t.rotation);
                rb.body->setTransform(rp3d::Transform(
                    rp3d::Vector3(t.position.x, t.position.y, t.position.z),
                    rp3d::Quaternion(q.x, q.y, q.z, q.w)));
                // azzera la velocita' cosi' non "scappa" quando riprende la fisica
                rb.body->setLinearVelocity(rp3d::Vector3(0,0,0));
                rb.body->setAngularVelocity(rp3d::Vector3(0,0,0));
            }
        }
    } else {
        ImGui::TextDisabled("Nessuna entita' selezionata");
    }

    ImGui::End();
}



glm::vec3 CalcInterpolatedPosition(float animationTime, const BoneAnimationTrack& track) {
    if (track.positionTimes.empty()) return glm::vec3(0.0f);
    if (track.positionTimes.size() == 1) return track.positions[0];

    int p0 = -1, p1 = -1;
    for (size_t i = 0; i < track.positionTimes.size() - 1; ++i) {
        if (animationTime < track.positionTimes[i + 1]) {
            p0 = i; p1 = i + 1; break;
        }
    }
    if (p0 == -1) return track.positions.back();

    float t1 = track.positionTimes[p0];
    float t2 = track.positionTimes[p1];
    float factor = (animationTime - t1) / (t2 - t1);
    
    return glm::mix(track.positions[p0], track.positions[p1], factor); 
}

glm::quat CalcInterpolatedRotation(float animationTime, const BoneAnimationTrack& track) {
    if (track.rotationTimes.empty()) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    if (track.rotationTimes.size() == 1) return track.rotations[0];

    int p0 = -1, p1 = -1;
    for (size_t i = 0; i < track.rotationTimes.size() - 1; ++i) {
        if (animationTime < track.rotationTimes[i + 1]) {
            p0 = i; p1 = i + 1; break;
        }
    }
    if (p0 == -1) return track.rotations.back();

    float t1 = track.rotationTimes[p0];
    float t2 = track.rotationTimes[p1];
    float factor = (animationTime - t1) / (t2 - t1);
    
    return glm::normalize(glm::slerp(track.rotations[p0], track.rotations[p1], factor)); 
}

glm::vec3 CalcInterpolatedScale(float animationTime, const BoneAnimationTrack& track) {
    if (track.scaleTimes.empty()) return glm::vec3(1.0f);
    if (track.scaleTimes.size() == 1) return track.scales[0];

    int p0 = -1, p1 = -1;
    for (size_t i = 0; i < track.scaleTimes.size() - 1; ++i) {
        if (animationTime < track.scaleTimes[i + 1]) {
            p0 = i; p1 = i + 1; break;
        }
    }
    if (p0 == -1) return track.scales.back();

    float t1 = track.scaleTimes[p0];
    float t2 = track.scaleTimes[p1];
    float factor = (animationTime - t1) / (t2 - t1);
    
    return glm::mix(track.scales[p0], track.scales[p1], factor);
}

Engine::Engine() {
    Input::init(); 
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    m_window = std::make_unique<Window>("3D ECS Engine", 800, 600);
    
    glEnable(GL_DEPTH_TEST);

    //Blocco DearImGui (debug visivo)
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |=ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForOpenGL(m_window->getNativeWindow(), m_window->getGLContext());
    ImGui_ImplOpenGL3_Init("#version 330");

    glDepthFunc(GL_LESS); 
    Input::setRelativeMouseMode(m_window->getNativeWindow(), true);

    rp3d::PhysicsWorld::WorldSettings settings;
    settings.gravity = rp3d::Vector3(0.0f, -9.81f, 0.0f);
    m_physicsWorld = m_physicsCommon.createPhysicsWorld(settings);
    GE_ASSERT(m_physicsWorld != nullptr, "PhysicsWorld non creato");


    m_physicsWorld->setIsDebugRenderingEnabled(true);
    rp3d::DebugRenderer& debugRenderer = m_physicsWorld->getDebugRenderer();
    debugRenderer.setIsDebugItemDisplayed(rp3d::DebugRenderer::DebugItem::COLLISION_SHAPE, true);

    glGenVertexArrays(1, &m_debugVAO);
    glGenBuffers(1, &m_debugVBO);

    glBindVertexArray(m_debugVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_debugVBO);

    // Layout: 3 float per Posizione, 3 float per Colore
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    glBindVertexArray(0);



    initSystems(); 
}

Engine::~Engine() {

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    m_registry.clear();

    if (m_physicsWorld) {
        m_physicsCommon.destroyPhysicsWorld(m_physicsWorld);
        m_physicsWorld = nullptr;
    }


    ResourceManager::clear();
    
    //Pulisce le risorse del controller prima di chiudere SDL
    Input::cleanup(); 
    SDL_Quit();
}


void Engine::initSystems() {
    /*ctx è un container type-safe integrato dentro registry, invece di usare id come per le altre entita
    usiamo direttamente il tipo di dati, come indice, è molto simile all'idea del Singleton
    In questo caso stiamo piazzandoun oggetto Environment dentro al ctx e ce ne può essere solo uno, non ce 
    ne possono essere altri */
    m_registry.ctx().emplace<Environment>();
    m_registry.ctx().emplace<WorldClock>();
    m_registry.ctx().emplace<RenderCamera>();


    m_staticShader   = std::make_unique<Shader>("assets/shaders/static.vert",   "assets/shaders/lit.frag");
    m_animatedShader = std::make_unique<Shader>("assets/shaders/animated.vert", "assets/shaders/lit.frag");
    m_debugShader    = std::make_unique<Shader>("assets/shaders/debug.vert",    "assets/shaders/debug.frag");
    m_depthShader        = std::make_unique<Shader>("assets/shaders/shadow_depth.vert",        "assets/shaders/shadow_depth.frag");
    m_depthSkinnedShader = std::make_unique<Shader>("assets/shaders/shadow_depth_skinned.vert", "assets/shaders/shadow_depth.frag");

    glGenFramebuffers(1, &m_shadowFBO);
    glGenTextures(1, &m_shadowMap);
    glBindTexture(GL_TEXTURE_2D, m_shadowMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, m_shadowSize, m_shadowSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[] = {1.0f, 1.0f, 1.0f, 1.0f};   // fuori dalla mappa = "lontano" = niente ombra
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowMap, 0);
    glDrawBuffer(GL_NONE);   // niente colore, solo profondita'
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);


    // Uniform Buffer condiviso per le matrici di camera (binding point 0)
    glGenBuffers(1, &m_cameraUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, m_cameraUBO);
    glBufferData(GL_UNIFORM_BUFFER, 2 * sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, m_cameraUBO);   // il buffer vive sul punto 0
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // Diciamo a ogni shader che il suo blocco "Camera" legge dal punto 0
    m_staticShader->bindUniformBlock("Camera", 0);
    m_animatedShader->bindUniformBlock("Camera", 0);
    m_debugShader->bindUniformBlock("Camera", 0);




    m_currentScenePath = "assets/scenes/test.json";
    SceneSerializer::loadScene(m_registry, m_physicsCommon, m_physicsWorld, m_currentScenePath);
}

void Engine::drawDebugGrid() {
    std::vector<float> v;
    auto line = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        v.insert(v.end(), { a.x,a.y,a.z, c.r,c.g,c.b,  b.x,b.y,b.z, c.r,c.g,c.b });
    };

    int   N    = m_gridSize;       // <-- ora configurabile
    float half = (float)N;
    glm::vec3 grey(0.3f);
    for (int i = -N; i <= N; i++) {
        if (i == 0) continue;
        line({(float)i, 0, -half}, {(float)i, 0, half}, grey); // parallele a Z
        line({-half, 0, (float)i}, {half, 0, (float)i}, grey); // parallele a X
    }
    line({0,0,0}, {half,0,0}, {1,0,0}); // +X rosso
    line({0,0,0}, {0,half,0}, {0,1,0}); // +Y verde
    line({0,0,0}, {0,0,half}, {0,0,1}); // +Z blu

    m_debugShader->use();
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(m_debugVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_debugVBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)(v.size() / 6));
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
}

glm::mat4 Engine::computeModel(const Transform& t, const MeshComponent& m) {
    glm::mat4 model(1.0f);
    model = glm::translate(model, t.position + m.pivotOffset);
    model = glm::rotate(model, t.rotation.x, glm::vec3(1,0,0));
    model = glm::rotate(model, t.rotation.y, glm::vec3(0,1,0));
    model = glm::rotate(model, t.rotation.z, glm::vec3(0,0,1));
    model = glm::scale(model, t.scale);
    return model;
}

void Engine::renderShadowPass(const glm::mat4& lightSpaceMatrix) {
    glViewport(0, 0, m_shadowSize, m_shadowSize);
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFBO);
    glClear(GL_DEPTH_BUFFER_BIT);

    auto drawDepth = [&](Shader& sh, entt::entity e, Mesh& mesh) {
        const MaterialComponent* ov = m_registry.try_get<MaterialComponent>(e);
        for (size_t i = 0; i < mesh.subMeshes().size(); i++) {
            int mi = mesh.subMeshes()[i].materialIndex;
            if (mi < 0 || mi >= (int)mesh.materials().size()) mi = 0;
            const Material& m = ov ? *ov->material : *mesh.materials()[mi];
            if (m.diffuse) {
                sh.setInt("useAlphaCutout", 1);
                m.diffuse->bind(0);
                sh.setInt("diffuse", 0);
            } else {
                sh.setInt("useAlphaCutout", 0);
            }
            mesh.drawSubMesh(i);
        }
    };

    // Statici
    m_depthShader->use();
    m_depthShader->setMat4("lightSpaceMatrix", lightSpaceMatrix);
    for (auto e : m_registry.view<Transform, MeshComponent>(entt::exclude<AnimatorComponent>)) {
        const auto& t  = m_registry.get<Transform>(e);
        const auto& mc = m_registry.get<MeshComponent>(e);
        if (!mc.meshReference) continue;
        m_depthShader->setMat4("model", computeModel(t, mc));
        drawDepth(*m_depthShader, e, *mc.meshReference);
    }

    // Animati (skinned)
    m_depthSkinnedShader->use();
    m_depthSkinnedShader->setMat4("lightSpaceMatrix", lightSpaceMatrix);
    for (auto e : m_registry.view<Transform, MeshComponent, AnimatorComponent>()) {
        const auto& t  = m_registry.get<Transform>(e);
        const auto& mc = m_registry.get<MeshComponent>(e);
        const auto& an = m_registry.get<AnimatorComponent>(e);
        if (!mc.meshReference) continue;
        m_depthSkinnedShader->setMat4("model", computeModel(t, mc));
        m_depthSkinnedShader->setMat4v("finalBonesMatrices", an.finalBoneMatrices.size(), glm::value_ptr(an.finalBoneMatrices[0]));
        drawDepth(*m_depthSkinnedShader, e, *mc.meshReference);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Engine::handleInput() {
    Input::update();

    bool esc = Input::isActionPressed("Pause");
    if (esc && !m_escapeHeld) {
        m_isPaused = !m_isPaused;
        Input::setRelativeMouseMode(m_window->getNativeWindow(), !m_isPaused);
    }
    m_escapeHeld = esc;

    bool camToggle = Input::isActionPressed("CameraToggle");
    if (camToggle && !m_vHeld && !m_isPaused) {
        for (auto e : m_registry.view<CameraComponent>())
            m_registry.get<CameraComponent>(e).isFirstPerson = !m_registry.get<CameraComponent>(e).isFirstPerson;
    }
    m_vHeld = camToggle;

    if (m_isPaused) return;
    m_playerController.handleInput(m_registry, m_physicsWorld);   // <-- delega al sistema
}



void Engine::update(float dt) {
    if (m_isPaused) return;

     m_playerController.fixedUpdate(m_registry, m_physicsWorld, dt);   // <-- movimento/salto del player

    //Fase di Simulazione
    m_physicsWorld->update(dt);

    //Fase Post-Simulazione: Sincronizzazione pura 1:1 (SENZA CORREZIONI HARDCODED)
    auto syncView = m_registry.view<Transform, RigidBodyComponent>();
    for (auto entity : syncView) {
        auto& trans = syncView.get<Transform>(entity);
        const auto& rbComp = syncView.get<RigidBodyComponent>(entity);

        if (!rbComp.body) continue;

        rp3d::Transform physicsTransform = rbComp.body->getTransform();
        rp3d::Vector3 pos = physicsTransform.getPosition();
        rp3d::Quaternion rot = physicsTransform.getOrientation();

        //La coordinata grafica corrisponde esattamente al centro di massa fisico
        trans.position = glm::vec3(pos.x, pos.y, pos.z);
        
        if (!m_registry.all_of<PlayerTag>(entity)) {
            glm::quat glmQuat(rot.w, rot.x, rot.y, rot.z);
            trans.rotation = glm::eulerAngles(glmQuat);
        }
    }
}
    

void Engine::updateAnimations(float dt) {
    auto view = m_registry.view<AnimatorComponent, MeshComponent>();
    for (auto entity : view) {
        auto& anim = view.get<AnimatorComponent>(entity);
        auto& meshComp = view.get<MeshComponent>(entity);

        if (!meshComp.meshReference || !anim.isPlaying || meshComp.meshReference->m_animations.empty()) continue;

        auto mesh = meshComp.meshReference;

        if (anim.currentAnimation.empty() || mesh->m_animations.find(anim.currentAnimation) == mesh->m_animations.end()) {
            anim.currentAnimation = mesh->m_animations.begin()->first;
        }

        // Correzione: Accesso sicuro alla mappa per via referenziale 
        const AnimationClip& currentClip = mesh->m_animations.at(anim.currentAnimation);

        anim.currentTime += dt;
        if (anim.currentTime >= currentClip.duration && currentClip.duration > 0.0f) {
            
            if (anim.lockAnimation){
                anim.lockAnimation = false;
            }
            
            // Correzione: Specifica std:: per prevenire ambiguità
            anim.currentTime = std::fmod(anim.currentTime, currentClip.duration);
        }

        std::vector<glm::mat4> globalBoneTransforms(currentClip.tracks.size(), glm::mat4(1.0f));

        for (size_t i = 0; i < currentClip.tracks.size(); ++i) {
            const auto& track = currentClip.tracks[i];

            glm::vec3 pos   = CalcInterpolatedPosition(anim.currentTime, track);
            glm::quat rot   = CalcInterpolatedRotation(anim.currentTime, track);
            glm::vec3 scale = CalcInterpolatedScale(anim.currentTime, track);

            glm::mat4 localTransform = glm::translate(glm::mat4(1.0f), pos)
                                    * glm::mat4_cast(rot)
                                    * glm::scale(glm::mat4(1.0f), scale);

            int parentId = (i < mesh->m_boneParents.size()) ? mesh->m_boneParents[i] : -1;
            glm::mat4 parentGlobal = (parentId >= 0) ? globalBoneTransforms[parentId] : glm::mat4(1.0f);

            globalBoneTransforms[i] = parentGlobal * localTransform;

            if (i < mesh->m_inverseBindMatrices.size() && i < anim.finalBoneMatrices.size()) {
                anim.finalBoneMatrices[i] = globalBoneTransforms[i] * mesh->m_inverseBindMatrices[i];
            }
        }
    }
}

void Engine::render() {
    auto& env = m_registry.ctx().get<Environment>();

    if (env.fogEnabled)
        glClearColor(env.fogColor.r, env.fogColor.g, env.fogColor.b, 1.0f);
    else
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    m_statDrawCalls = 0;
    m_statTriangles = 0;
    m_statRenderedEntities = 0;
    m_statCulled = 0;

    // Camera: prodotta dal CameraSystem, letta dal contesto
    auto& renderCam = m_registry.ctx().get<RenderCamera>();
    glm::mat4 v = renderCam.view;
    glm::vec3 cameraPosition = renderCam.position;

    int fbW, fbH;
    SDL_GetWindowSizeInPixels(m_window->getNativeWindow(), &fbW, &fbH);
    float aspect = (fbH > 0) ? float(fbW) / float(fbH) : 1.0f;
    glm::mat4 p = glm::perspective(glm::radians(renderCam.fov), aspect, 0.1f, 100.0f);

    Frustum frustum;
    frustum.extract(p * v);

    // --- Matrice spazio-luce (ombre del sole, centrate sul player) ---
    glm::vec3 center = glm::vec3(0.0f);
    for (auto e : m_registry.view<PlayerTag, Transform>()) {
        center = m_registry.get<Transform>(e).position;
        break;
    }
    glm::vec3 sunDir   = glm::normalize(env.sunDirection);
    glm::vec3 up       = (glm::abs(sunDir.y) > 0.99f) ? glm::vec3(0,0,1) : glm::vec3(0,1,0);
    glm::vec3 lightPos = center - sunDir * 30.0f;
    glm::mat4 lightView = glm::lookAt(lightPos, center, up);
    glm::mat4 lightProj = glm::ortho(-25.0f, 25.0f, -25.0f, 25.0f, 1.0f, 60.0f);
    glm::mat4 lightSpaceMatrix = lightProj * lightView;

    renderShadowPass(lightSpaceMatrix);
    glViewport(0, 0, fbW, fbH);

    // --- UBO camera (view + projection condivise) ---
    glBindBuffer(GL_UNIFORM_BUFFER, m_cameraUBO);
    glBufferSubData(GL_UNIFORM_BUFFER, 0,                 sizeof(glm::mat4), glm::value_ptr(v));
    glBufferSubData(GL_UNIFORM_BUFFER, sizeof(glm::mat4), sizeof(glm::mat4), glm::value_ptr(p));
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // --- Raccolta luci puntiformi ---
    const int MAX_LIGHTS = 8;
    struct LightData { glm::vec3 pos, color; float c, l, q; };
    std::vector<LightData> lights;
    for (auto e : m_registry.view<Transform, PointLightComponent>()) {
        if ((int)lights.size() >= MAX_LIGHTS) break;
        const auto& lt = m_registry.get<Transform>(e);
        const auto& pl = m_registry.get<PointLightComponent>(e);
        lights.push_back({ lt.position, pl.color * pl.intensity, pl.constant, pl.linear, pl.quadratic });
    }

    auto applyEnvironment = [&](Shader& sh) {
        sh.setVec3("viewPos", cameraPosition);
        sh.setVec3("ambientColor",      env.ambientColor);
        sh.setVec3("dirLightDirection", env.sunDirection);
        sh.setVec3("dirLightColor",     env.sunColor * env.sunIntensity);
        sh.setInt  ("fogEnabled", env.fogEnabled ? 1 : 0);
        sh.setVec3 ("fogColor",   env.fogColor);
        sh.setFloat("fogDensity", env.fogDensity);
        sh.setInt("numLights", (int)lights.size());
        for (size_t i = 0; i < lights.size(); i++) {
            std::string b = "lights[" + std::to_string(i) + "].";
            sh.setVec3 (b + "position",  lights[i].pos);
            sh.setVec3 (b + "color",     lights[i].color);
            sh.setFloat(b + "constant",  lights[i].c);
            sh.setFloat(b + "linear",    lights[i].l);
            sh.setFloat(b + "quadratic", lights[i].q);
        }
        sh.setMat4("lightSpaceMatrix", lightSpaceMatrix);
        sh.setInt ("shadowMap", 1);
    };

    // La shadow map vive sulla texture unit 1 (la 0 e' la diffuse)
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_shadowMap);

    // helper per applicare un materiale sullo shader corrente
    auto applyMaterial = [](Shader& sh, const Material& m) {
        sh.setVec3("objectColor", m.color);
        if (m.diffuse) {
            sh.setInt("useTexture", 1);
            m.diffuse->bind(0);
            sh.setInt("texture_diffuse", 0);
        } else {
            sh.setInt("useTexture", 0);
        }
    };

    // --- MESH STATICHE ---
    m_staticShader->use();
    applyEnvironment(*m_staticShader);

    auto staticView = m_registry.view<Transform, MeshComponent>(entt::exclude<AnimatorComponent>);
    for (auto entity : staticView) {
        if (m_registry.all_of<CameraComponent>(entity) && m_registry.get<CameraComponent>(entity).isFirstPerson) continue;

        const auto& t        = staticView.get<Transform>(entity);
        const auto& meshComp = staticView.get<MeshComponent>(entity);
        auto mesh = meshComp.meshReference;
        if (!mesh) continue;

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, t.position + meshComp.pivotOffset);
        model = glm::rotate(model, t.rotation.x, glm::vec3(1,0,0));
        model = glm::rotate(model, t.rotation.y, glm::vec3(0,1,0));
        model = glm::rotate(model, t.rotation.z, glm::vec3(0,0,1));
        model = glm::scale(model, t.scale);

        glm::vec3 wc = glm::vec3(model * glm::vec4(mesh->boundsCenter(), 1.0f));
        float maxScale = glm::max(t.scale.x, glm::max(t.scale.y, t.scale.z));
        float wr = mesh->boundsRadius() * maxScale;
        if (!frustum.sphereVisible(wc, wr)) { m_statCulled++; continue; }

        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));



        m_staticShader->setMat4("model", model);
        m_staticShader->setMat3("normalMatrix", normalMatrix);

        const MaterialComponent* ov = m_registry.try_get<MaterialComponent>(entity);
        for (size_t i = 0; i < mesh->subMeshes().size(); i++) {
            int mi = mesh->subMeshes()[i].materialIndex;
            if (mi < 0 || mi >= (int)mesh->materials().size()) mi = 0;
            applyMaterial(*m_staticShader, ov ? *ov->material : *mesh->materials()[mi]);
            mesh->drawSubMesh(i);
            m_statDrawCalls++;
            m_statTriangles += mesh->subMeshes()[i].vertexCount / 3;
        }
        m_statRenderedEntities++;
    }

    // --- MESH ANIMATE ---
    m_animatedShader->use();                 // <-- FIX: attiva lo shader animato
    applyEnvironment(*m_animatedShader);      // <-- FIX: e caricagli ambiente/luci/ombra

    auto animView = m_registry.view<Transform, MeshComponent, AnimatorComponent>();
    for (auto entity : animView) {
        if (m_registry.all_of<CameraComponent>(entity) && m_registry.get<CameraComponent>(entity).isFirstPerson) continue;

        const auto& t        = animView.get<Transform>(entity);
        const auto& meshComp = animView.get<MeshComponent>(entity);
        const auto& animComp = animView.get<AnimatorComponent>(entity);
        auto mesh = meshComp.meshReference;
        if (!mesh) continue;

        GE_ASSERT(!animComp.finalBoneMatrices.empty(), "finalBoneMatrices vuoto per una mesh animata");

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, t.position + meshComp.pivotOffset);
        model = glm::rotate(model, t.rotation.x, glm::vec3(1,0,0));
        model = glm::rotate(model, t.rotation.y, glm::vec3(0,1,0));
        model = glm::rotate(model, t.rotation.z, glm::vec3(0,0,1));
        model = glm::scale(model, t.scale);


        glm::vec3 wc = glm::vec3(model * glm::vec4(mesh->boundsCenter(), 1.0f));
        float maxScale = glm::max(t.scale.x, glm::max(t.scale.y, t.scale.z));
        float wr = mesh->boundsRadius() * maxScale;
        if (!frustum.sphereVisible(wc, wr)) { m_statCulled++; continue; }

        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
        m_animatedShader->setMat4("model", model);
        m_animatedShader->setMat3("normalMatrix", normalMatrix);
        m_animatedShader->setMat4v("finalBonesMatrices",
                                   animComp.finalBoneMatrices.size(),
                                   glm::value_ptr(animComp.finalBoneMatrices[0]));

        const MaterialComponent* ov = m_registry.try_get<MaterialComponent>(entity);
        for (size_t i = 0; i < mesh->subMeshes().size(); i++) {
            int mi = mesh->subMeshes()[i].materialIndex;
            if (mi < 0 || mi >= (int)mesh->materials().size()) mi = 0;
            applyMaterial(*m_animatedShader, ov ? *ov->material : *mesh->materials()[mi]);
            mesh->drawSubMesh(i);
            m_statDrawCalls++;
            m_statTriangles += mesh->subMeshes()[i].vertexCount / 3;
        }
        m_statRenderedEntities++;
    }

    // --- DEBUG: griglia + collision box ---
    if (m_showGrid) drawDebugGrid();
    if (m_showColliders) {
        rp3d::DebugRenderer& debugRenderer = m_physicsWorld->getDebugRenderer();
        debugRenderer.computeDebugRenderingPrimitives(*m_physicsWorld);
        uint32_t nbTriangles = debugRenderer.getNbTriangles();
        if (nbTriangles > 0) {
            const rp3d::DebugRenderer::DebugTriangle* triangles = debugRenderer.getTrianglesArray();
            std::vector<float> vertexData;
            vertexData.reserve(nbTriangles * 18);
            for (uint32_t i = 0; i < nbTriangles; ++i) {
                float r1 = (float)((triangles[i].color1 >> 16) & 0xFF)/255.0f, g1 = (float)((triangles[i].color1 >> 8) & 0xFF)/255.0f, b1 = (float)(triangles[i].color1 & 0xFF)/255.0f;
                vertexData.insert(vertexData.end(), {triangles[i].point1.x, triangles[i].point1.y, triangles[i].point1.z, r1, g1, b1});
                float r2 = (float)((triangles[i].color2 >> 16) & 0xFF)/255.0f, g2 = (float)((triangles[i].color2 >> 8) & 0xFF)/255.0f, b2 = (float)(triangles[i].color2 & 0xFF)/255.0f;
                vertexData.insert(vertexData.end(), {triangles[i].point2.x, triangles[i].point2.y, triangles[i].point2.z, r2, g2, b2});
                float r3 = (float)((triangles[i].color3 >> 16) & 0xFF)/255.0f, g3 = (float)((triangles[i].color3 >> 8) & 0xFF)/255.0f, b3 = (float)(triangles[i].color3 & 0xFF)/255.0f;
                vertexData.insert(vertexData.end(), {triangles[i].point3.x, triangles[i].point3.y, triangles[i].point3.z, r3, g3, b3});
            }
            m_debugShader->use();
            glDisable(GL_DEPTH_TEST);
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glLineWidth(2.0f);
            glBindVertexArray(m_debugVAO);
            glBindBuffer(GL_ARRAY_BUFFER, m_debugVBO);
            glBufferData(GL_ARRAY_BUFFER, vertexData.size() * sizeof(float), vertexData.data(), GL_DYNAMIC_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, nbTriangles * 3);
            glBindVertexArray(0);
            glEnable(GL_DEPTH_TEST);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glLineWidth(1.0f);
        }
    }

    drawDebugPanel();
    drawEditorPanel();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    m_window->swapBuffers();
}

void Engine::run() {
    float acc = 0.0f;
    const float maxFrame = 0.25f;
    
    while (m_isRunning) {
        Time::update(); 
        float dt = Time::getDeltaTime();
        if (dt >  maxFrame) dt=maxFrame;
        acc += dt;
        
        handleInput();

        while(acc>=m_physicsTimeStep){
            if(!m_isPaused) update(m_physicsTimeStep);
            acc -= m_physicsTimeStep;
        }
        
        if (!m_isPaused) {
            m_dayNight.update(m_registry, dt);
            updateAnimations(dt);
        }
        m_cameraSystem.update(m_registry, m_physicsWorld);
        render();
                
        if (Input::isQuitRequested()) m_isRunning = false;
    }
}