#include <filesystem>
#include "scene_serializer.hpp"
#include "resource_manager.hpp"
#include "components.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <SDL3/SDL.h>

using json = nlohmann::json;


void SceneSerializer::saveScene(entt::registry& registry, const std::string& filepath) {
    json scene;

    // Ambiente (dal contesto)
    auto& env   = registry.ctx().get<Environment>();
    auto& clock = registry.ctx().get<WorldClock>();
    scene["environment"] = {
        {"dynamicTimeOfDay", clock.enabled},
        {"ambientColor", {env.ambientColor.r, env.ambientColor.g, env.ambientColor.b}},
        {"fogEnabled",   env.fogEnabled},
        {"fogColor",     {env.fogColor.r, env.fogColor.g, env.fogColor.b}},
        {"fogDensity",   env.fogDensity}
    };

    // Entità: prefab + trasformazione corrente
    scene["entities"] = json::array();
    for (auto e : registry.view<PrefabSource, Transform>()) {
        const auto& src = registry.get<PrefabSource>(e);
        const auto& t   = registry.get<Transform>(e);
        scene["entities"].push_back({
            {"prefab",   src.path},
            {"position", {t.position.x, t.position.y, t.position.z}},
            {"rotation", {t.rotation.x, t.rotation.y, t.rotation.z}},
            {"scale",    {t.scale.x, t.scale.y, t.scale.z}}
        });
    }

    std::ofstream file(filepath);
    if (!file.is_open()) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Impossibile salvare la scena: %s", filepath.c_str());
        return;
    }
    file << scene.dump(4);   // JSON leggibile e indentato
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Scena salvata: %s", filepath.c_str());
}

entt::entity SceneSerializer::loadPrefab(entt::registry& registry, rp3d::PhysicsCommon& physicsCommon, rp3d::PhysicsWorld* physicsWorld, const std::string& filepath) {
    //Apertura e validazione del file stream
    //Stampa la directory di lavoro corrente sul terminale
    SDL_Log("La directory di lavoro attuale e': %s", std::filesystem::current_path().string().c_str());
    std::ifstream file(filepath);
    if (!file.is_open()) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Impossibile aprire il prefab: %s", filepath.c_str());
        return entt::null;
    }

    //Parsing del JSON
    json data;
    try {
        file >> data;
    } catch (json::parse_error& e) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Errore di sintassi JSON in %s: %s", filepath.c_str(), e.what());
        return entt::null;
    }

    //Istanziazione dell'entità
    entt::entity entity = registry.create();

    //Mappatura dinamica dei componenti
    
    //Tag Component, estremamente utile per trovare il giocatore rapidamente
    if (data.contains("tag") && data["tag"] == "Player") {
        registry.emplace<PlayerTag>(entity);
    }

    if(data.contains("name")){
        registry.emplace<NameComponent>(entity, data["name"].get<std::string>());
    }

    Transform t; 
    if (data.contains("transform")) {
        auto& tData = data["transform"];
        t.position = glm::vec3(tData["position"][0], tData["position"][1], tData["position"][2]);
        t.rotation = glm::vec3(tData["rotation"][0], tData["rotation"][1], tData["rotation"][2]);
        t.scale = glm::vec3(tData["scale"][0], tData["scale"][1], tData["scale"][2]);
        registry.emplace<Transform>(entity, t);
    }

    //Inizializzazione della Trasformazione Fisica (ReactPhysics3D)
    //Utilizziamo i dati appena estratti (t.position) come punto di partenza nello spazio fisico.
    rp3d::Vector3 initPos(t.position.x, t.position.y, t.position.z);
    
    // Conversione rigorosa degli angoli di Eulero (GLM) in Quaternione (RP3D)
    glm::quat glmRot(t.rotation); // Costruisce un quaternione partendo da vec3(pitch, yaw, roll)
    rp3d::Quaternion initRot(glmRot.x, glmRot.y, glmRot.z, glmRot.w);
    
    rp3d::Transform physicsTransform(initPos, initRot);





    //Costruzione della Geometria di Collisione (Sostituisce il vecchio componente Collider)
    rp3d::RigidBody* body = nullptr;
    rp3d::Collider* rp3dCollider = nullptr;
    rp3d::CollisionShape* shape = nullptr;

    if (data.contains("collider")) {
        rp3d::Transform physicsTransform(initPos, initRot);
        body = physicsWorld->createRigidBody(physicsTransform);
        body->setIsDebugEnabled(true);

        if (data.contains("velocity") && data["velocity"] == true) {
            body->setType(rp3d::BodyType::DYNAMIC);
            
            // Se è il giocatore, vincoliamo le rotazioni fisiche sugli assi X e Z 
            // per evitare che il cilindro/capsula cada lateralmente come un oggetto inanimato.
            if (data.contains("tag") && data["tag"] == "Player") {
                body->setAngularLockAxisFactor(rp3d::Vector3(0.0f, 0.0f, 0.0f));
            }
        } else {
            body->setType(rp3d::BodyType::STATIC);
        }
    
        auto& colData = data["collider"]["half_extents"];
        float hx = colData[0];
        float hy = colData[1];
        float hz = colData[2];

        if (data.contains("tag") && data["tag"] == "Player") {
            // Fabbricazione Capsula: raggio (hx) e altezza totale (hy * 2)
            // physicsCommon deve essere passato come parametro alla funzione loadPrefab
            shape = physicsCommon.createCapsuleShape(hx, hy * 2.0f);
        } else {
            // Fabbricazione Box (AABB fisico) per terreni e muri
            shape = physicsCommon.createBoxShape(rp3d::Vector3(hx, hy, hz));
        }

        // Fissaggio della forma geometrica al corpo rigido senza offset locale
        rp3dCollider = body->addCollider(shape, rp3d::Transform::identity());
        
        rp3d::Material& material = rp3dCollider->getMaterial();
        // Impostazione del coefficiente di attrito per evitare scivolamenti inerziali infiniti
        material.setFrictionCoefficient(0.4f);
        material.setBounciness(0.0f);
        registry.emplace<RigidBodyComponent>(entity, body, rp3dCollider, shape);
    }

    // 5. Inserimento nell'Entity-Component-System
    // Attenzione: stiamo aggiungendo il nuovo componente fisico, non il vecchio "Collider"

    // Camera Component
    // Camera Component
    if (data.contains("camera")) {
        auto& camData = data["camera"];
        CameraComponent cam;
        cam.isFirstPerson = camData["is_first_person"];
        cam.orbitDistance = camData["orbit_distance"];
        cam.fov = camData["fov"];
        
        // Lettura del nuovo offset se presente nel file
        if (camData.contains("target_offset")) {
            cam.targetOffset = glm::vec3(
                camData["target_offset"][0], 
                camData["target_offset"][1], 
                camData["target_offset"][2]
            );
        }
        registry.emplace<CameraComponent>(entity, cam);

        if(!cam.isFirstPerson){
            SpringArmComponent springArm;
            springArm.targetLength = cam.orbitDistance;
            springArm.currentLength = cam.orbitDistance;
            springArm.offset = cam.targetOffset;
            registry.emplace<SpringArmComponent>(entity, springArm);
        }
    }

    // Mesh Component (Integrazione con Resource Manager)
    if (data.contains("mesh")) {
        MeshComponent mc;
        auto& meshData = data["mesh"];
        std::shared_ptr<Mesh> loadedMesh =nullptr;


        if (meshData.is_object()){
            std::string meshPath = meshData["path"];
            loadedMesh = ResourceManager::getMesh(meshPath);

            if (meshData.contains("pivot_offset")){
                mc.pivotOffset= glm::vec3(
                    meshData["pivot_offset"][0],
                    meshData["pivot_offset"][1],
                    meshData["pivot_offset"][2]
                );
            }
        }else if (meshData.is_string()){
            std::string meshPath = meshData;
            loadedMesh = ResourceManager::getMesh(meshPath);
        }

        if (loadedMesh) {
            mc.meshReference = loadedMesh;
            registry.emplace<MeshComponent>(entity, mc);

            auto material = std::make_shared<Material>();

            if (data.contains("texture")) {
                std::string texPath = data["texture"];
                material->diffuse = ResourceManager::getTexture(texPath);
            }

            if (data.contains("color")) {
                material->color = glm::vec3(data["color"][0], data["color"][1], data["color"][2]);
            }

            registry.emplace<MaterialComponent>(entity, material);
        }
    }

    if (data.contains("point_light")) {
        PointLightComponent pl;
        pl.color     = glm::vec3(data["point_light"]["color"][0], data["point_light"]["color"][1], data["point_light"]["color"][2]);
        pl.intensity = data["point_light"]["intensity"];

        if (data["point_light"].contains("constant"))  pl.constant  = data["point_light"]["constant"];
        if (data["point_light"].contains("linear"))    pl.linear    = data["point_light"]["linear"];
        if (data["point_light"].contains("quadratic")) pl.quadratic = data["point_light"]["quadratic"];

        registry.emplace<PointLightComponent>(entity, pl);
    }

    
    if (data.contains("animator")) {
        auto& animComp = registry.emplace<AnimatorComponent>(entity);
        
        // Se il JSON contiene la mappa delle animazioni, la salviamo nel componente
        if (data["animator"].contains("mapping")) {
            for (auto& [logicalState, actualName] : data["animator"]["mapping"].items()) {
                animComp.stateMap[logicalState] = actualName.get<std::string>();
            }
        }
    }
    

    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Prefab caricato con successo: %s", filepath.c_str());
    return entity;
}


void SceneSerializer::loadScene(entt::registry& registry, rp3d::PhysicsCommon& physicsCommon, 
    rp3d::PhysicsWorld* physicsWorld, const std::string& filepath){
        auto& env = registry.ctx().get<Environment>();
        auto& clock = registry.ctx().get<WorldClock>();
        /*dallo standard namespace prendi la classe ifstream
        (input file stream) e creaiamo l'oggetto file, che ha bisogno
        come parametro un filepath, è un canale unidirezionale in lettura*/
        std::ifstream file(filepath);
        if(!file.is_open()){
            SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Impossibile trovare il percorso della scena: %s", filepath.c_str());
            return;
        }
        //crei variabile json,
        json data;
        // >> è operatore di estrazione di flusso.
        // prende il testo in file, si assicura sia in formato json
        //e lo mette in data, non è nativo del C++ ma viene da una delle 
        //librerie standard del c++ 
        try { file >> data; }
        catch (json::parse_error& e) {
            SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Errore JSON scena %s: %s ", filepath.c_str(), e.what());
            return;
        }

        //Configurazione ambiente della scena:
        if(data.contains("environment")){
            auto& e = data["environment"];
            if (e.contains("dynamicTimeOfDay")) { clock.autoTime = e["dynamicTimeOfDay"];}
            if (e.contains("ambientColor")) {env.ambientColor = glm::vec3(e["ambientColor"][0], e["ambientColor"][1], e["ambientColor"][2]);}
            if (e.contains("fogEnabled")) {env.fogEnabled = e["fogEnabled"];}
            if (e.contains("fogColor")) {env.fogColor = glm::vec3(e["fogColor"][0], e["fogColor"][1],e["fogColor"][2]);}
            if (e.contains("fogDensity")) {env.fogDensity = e["fogDensity"];}
        }

        if(data.contains("entities")){
            for(auto& ent: data["entities"]) {
                std::string prefabPath = ent["prefab"];
                entt::entity e = loadPrefab(registry, physicsCommon, physicsWorld, prefabPath);
                if(e == entt::null) continue;

                registry.emplace<PrefabSource>(e, prefabPath);  

                
                /*registry.all_of<Transform> prende l'array sparso della componente Transform,
                lo indicizza usando e, accede all'uint32 verifcando che non sia NULL, tornando True o False
                */
                if(ent.contains("position") && registry.all_of<Transform>(e)){
                    glm::vec3 pos(ent["position"][0], ent["position"][1], ent["position"][2]);
                    /*.get accede invece proprio all'array denso, quello composto dalle struct della component vere e proprie*/
                    registry.get<Transform>(e).position = pos;
                    if(registry.all_of<RigidBodyComponent>(e)){
                        auto& rb = registry.get<RigidBodyComponent>(e);
                        if(rb.body){
                            rp3d::Transform t = rb.body->getTransform();
                            t.setPosition(rp3d::Vector3(pos.x, pos.y, pos.z));
                            rb.body->setTransform(t);
                        }
                    }
                }
                
            }
        }
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "SCENA CARICATA: %s", filepath.c_str());
    }