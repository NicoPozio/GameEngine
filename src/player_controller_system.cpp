#include "systems/player_controller_system.hpp"
#include "components.hpp"
#include "input.hpp"
#include "raycast_callback.hpp"
#include <glm/glm.hpp>
#include <cmath>

// Ground check via raycast (spostato qui dall'engine: e' logica del player)
static bool checkGrounded(rp3d::PhysicsWorld* world, const RigidBodyComponent& rb) {
    if (!rb.body || !rb.shape) return false;
    float capsuleHalf = 0.0f;
    if (rb.shape->getName() == rp3d::CollisionShapeName::CAPSULE) {
        const auto* capsule = static_cast<const rp3d::CapsuleShape*>(rb.shape);
        capsuleHalf = capsule->getHeight() * 0.5f + capsule->getRadius();
    } else return false;

    float probe = capsuleHalf + 0.15f;
    rp3d::Vector3 pos = rb.body->getTransform().getPosition();
    rp3d::Ray ray(pos, rp3d::Vector3(pos.x, pos.y - probe, pos.z));
    CameraRaycastCallback cb;
    cb.playerCollider = rb.collider;
    world->raycast(ray, &cb);
    return cb.closestHitFraction < 1.0f;
}

void PlayerControllerSystem::handleInput(entt::registry& registry, rp3d::PhysicsWorld* world) {
    for (auto entity : registry.view<PlayerTag, CameraComponent, Transform, RigidBodyComponent>()) {
        auto& cam    = registry.get<CameraComponent>(entity);
        auto& rbComp = registry.get<RigidBodyComponent>(entity);

        // Rotazione telecamera
        cam.yaw   += Input::getMouseDeltaX() * cam.mouseSensitivity;
        cam.pitch -= Input::getMouseDeltaY() * cam.mouseSensitivity;
        if (cam.pitch >  89.0f) cam.pitch =  89.0f;
        if (cam.pitch < -89.0f) cam.pitch = -89.0f;
        glm::vec3 dir;
        dir.x = std::cos(glm::radians(cam.yaw)) * std::cos(glm::radians(cam.pitch));
        dir.y = std::sin(glm::radians(cam.pitch));
        dir.z = std::sin(glm::radians(cam.yaw)) * std::cos(glm::radians(cam.pitch));
        cam.front = glm::normalize(dir);
        cam.right = glm::normalize(glm::cross(cam.front, glm::vec3(0,1,0)));
        cam.up    = glm::normalize(glm::cross(cam.right, cam.front));

        // Macchina a stati delle animazioni
        if (registry.all_of<AnimatorComponent>(entity)) {
            auto& animator = registry.get<AnimatorComponent>(entity);
            rp3d::Vector3 vel = rbComp.body->getLinearVelocity();
            bool isMoving    = (std::abs(vel.x) > 0.1f || std::abs(vel.z) > 0.1f);
            bool isGrounded  = checkGrounded(world, rbComp);
            bool isCrouching = Input::isActionPressed("Crouch");
            bool isSprinting = Input::isActionPressed("Sprint");
            bool isAttacking = Input::isActionPressed("Attack");

            if (isAttacking || animator.lockAnimation) {
                animator.playState("attack");
                animator.lockAnimation = true;
            } else if (!isGrounded) {
                if (vel.y > 0.5f) animator.playState("jump_start");
                else              animator.playState("jump_loop");
            } else {
                if (isMoving) {
                    if (isCrouching)      animator.playState("crouch_walk");
                    else if (isSprinting) animator.playState("sprint");
                    else                  animator.playState("walk");
                } else {
                    if (isCrouching) animator.playState("crouch_idle");
                    else             animator.playState("idle");
                }
            }
        }
    }
}

void PlayerControllerSystem::fixedUpdate(entt::registry& registry, rp3d::PhysicsWorld* world, float dt) {
    for (auto entity : registry.view<PlayerTag, RigidBodyComponent, CameraComponent>()) {
        auto& rbComp = registry.get<RigidBodyComponent>(entity);
        auto& cam    = registry.get<CameraComponent>(entity);
        if (!rbComp.body) continue;

        auto& state = registry.get_or_emplace<PlayerInputState>(entity);

        float moveForward = Input::getAxis("MoveForward");
        float moveRight   = Input::getAxis("MoveRight");
        glm::vec3 fFront = glm::normalize(glm::vec3(cam.front.x, 0.0f, cam.front.z));
        float speed = Input::isActionPressed("Sprint") ? 9.0f : (Input::isActionPressed("Crouch") ? 2.0f : 5.0f);
        glm::vec3 targetVel = (fFront * moveForward + cam.right * moveRight) * speed;

        rp3d::Vector3 curVel = rbComp.body->getLinearVelocity();
        rbComp.body->setLinearVelocity(rp3d::Vector3(targetVel.x, curVel.y, targetVel.z));

        bool jumpPressed = Input::isActionPressed("Jump");
        bool grounded    = checkGrounded(world, rbComp);
        if (jumpPressed && !state.jumpHeld && grounded) {
            rp3d::Vector3 v = rbComp.body->getLinearVelocity();
            rbComp.body->setLinearVelocity(rp3d::Vector3(v.x, 5.0f, v.z));
        }
        state.jumpHeld = jumpPressed;

        if (std::abs(targetVel.x) > 0.1f || std::abs(targetVel.z) > 0.1f) {
            auto& trans = registry.get<Transform>(entity);
            trans.rotation.y = std::atan2(targetVel.x, targetVel.z);
        }
    }
}