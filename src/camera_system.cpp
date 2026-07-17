#include "systems/camera_system.hpp"
#include "components.hpp"
#include "raycast_callback.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

void CameraSystem::update(entt::registry& registry, rp3d::PhysicsWorld* world) {
    auto& renderCam = registry.ctx().get<RenderCamera>();

    for (auto e : registry.view<Transform, CameraComponent>()) {
        auto& t   = registry.get<Transform>(e);
        auto& cam = registry.get<CameraComponent>(e);
        glm::vec3 target = t.position + cam.targetOffset;

        if (cam.isFirstPerson) {
            renderCam.view     = glm::lookAt(target, target + cam.front, cam.up);
            renderCam.position = target;
        } else {
            float dist = cam.orbitDistance;

            // Spring arm: raycast anti-clipping (spostato qui dall'engine)
            if (registry.all_of<SpringArmComponent>(e)) {
                auto& arm = registry.get<SpringArmComponent>(e);
                glm::vec3 start = t.position + arm.offset;
                glm::vec3 end   = start + (-cam.front * arm.targetLength);

                rp3d::Ray ray(rp3d::Vector3(start.x, start.y, start.z),
                              rp3d::Vector3(end.x, end.y, end.z));
                CameraRaycastCallback cb;
                cb.playerCollider = registry.all_of<RigidBodyComponent>(e)
                                    ? registry.get<RigidBodyComponent>(e).collider : nullptr;
                world->raycast(ray, &cb);

                float finalDist = arm.targetLength * cb.closestHitFraction;
                if (cb.closestHitFraction < 1.0f) finalDist = std::max(0.1f, finalDist - 0.2f);
                arm.currentLength = finalDist;
                dist = finalDist;
            }

            renderCam.position = target - cam.front * dist;
            renderCam.view     = glm::lookAt(renderCam.position, target, cam.up);
        }

        renderCam.fov = cam.fov;
        break; // una sola camera attiva per ora
    }
}