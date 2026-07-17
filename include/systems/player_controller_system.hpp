#pragma once
#include <entt/entt.hpp>
#include <reactphysics3d/reactphysics3d.h>

class PlayerControllerSystem {
public:
    // per frame: rotazione camera (mouse) + macchina a stati animazioni
    void handleInput(entt::registry& registry, rp3d::PhysicsWorld* world);
    // per passo fisico: movimento, salto, rotazione del modello
    void fixedUpdate(entt::registry& registry, rp3d::PhysicsWorld* world, float dt);

};