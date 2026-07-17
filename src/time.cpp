#include "time.hpp"
#include <SDL3/SDL.h>

uint64_t Time::lastTime = 0;
float Time::deltaTime = 0.0f;

void Time::update() {
    uint64_t currentTime = SDL_GetPerformanceCounter();
    
    if (lastTime == 0) {
        lastTime = currentTime;
    }

    // Calcolo preciso in secondi
    deltaTime = static_cast<float>(currentTime - lastTime) / SDL_GetPerformanceFrequency();
    lastTime = currentTime;
}

float Time::getDeltaTime() {
    return deltaTime;
}