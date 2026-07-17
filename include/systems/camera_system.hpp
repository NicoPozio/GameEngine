#pragma once
#include <entt/entt.hpp>
#include <reactphysics3d/reactphysics3d.h>

class CameraSystem {
public:
    void update(entt::registry& registry, rp3d::PhysicsWorld* world);
};