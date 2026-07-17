/**
 * @file scene_serializer.hpp
 * @brief Sottosistema di deserializzazione Data-Driven.
 * Converte i file JSON in entità ECS e ne popola i componenti.
 */
#pragma once
#include <entt/entt.hpp>
#include <string>
#include <reactphysics3d/reactphysics3d.h>
#include "components.hpp"


class SceneSerializer {
public:
    static entt::entity loadPrefab(entt::registry& registry, 
                                   rp3d::PhysicsCommon& physicsCommon, 
                                   rp3d::PhysicsWorld* physicsWorld, 
                                   const std::string& filepath);

    static void loadScene(entt::registry& registry,
                        rp3d::PhysicsCommon& physicsCommon,
                        rp3d::PhysicsWorld* physicsWorld,
                        const std::string& filepath);

    static void saveScene(entt::registry& registry, const std::string& filepath);

};


