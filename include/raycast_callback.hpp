/**
 * @file raycast_callback.hpp
 * @brief Gestore delle collisioni per il raycasting della telecamera (Spring Arm).
 */
#pragma once

// Import fondamentale per estendere le classi della libreria fisica
#include <reactphysics3d/reactphysics3d.h>

class CameraRaycastCallback : public rp3d::RaycastCallback {
public:
    rp3d::Collider* playerCollider;
    float closestHitFraction;

    // Costruttore
    CameraRaycastCallback();

    // Metodo override richiamato dal motore fisico ad ogni impatto
    virtual rp3d::decimal notifyRaycastHit(const rp3d::RaycastInfo& info) override;
};