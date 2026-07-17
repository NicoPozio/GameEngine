#include "raycast_callback.hpp"

// Costruttore: inizializza i valori di default
CameraRaycastCallback::CameraRaycastCallback() {
    playerCollider = nullptr;
    closestHitFraction = 1.0f;
}

// Implementazione della logica di filtraggio dell'impatto
rp3d::decimal CameraRaycastCallback::notifyRaycastHit(const rp3d::RaycastInfo& info) {
    // 1. Ignoriamo il corpo del giocatore
    if (info.collider == playerCollider) {
        return -1.0f; 
    }

    // 2. Se troviamo un ostacolo più vicino del precedente, aggiorniamo la frazione
    if (info.hitFraction < closestHitFraction) {
        closestHitFraction = info.hitFraction;
    }

    // Diciamo a ReactPhysics3D di accorciare il raggio fino a questo impatto
    return info.hitFraction; 
}