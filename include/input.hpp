/**
 * @file input.hpp
 * @brief Sottosistema di Polling per input multimodale (Tastiera, Mouse, Gamepad).
 * Implementa il pattern architetturale "Action-Based Routing".
 */
#pragma once
#include <string>
#include <SDL3/SDL.h>

class Input {
public:
    static void init();
    static void update();
    static void cleanup();

    static bool isQuitRequested();
    
    // --- INTERFACCIA ASTRATTA (LOGICA) ---
    static float getAxis(const std::string& axisName);
    static bool isActionPressed(const std::string& actionName);

    // --- INTERFACCIA HARDWARE DIRETTA (PUNTAMENTO) ---
    static float getMouseDeltaX();
    static float getMouseDeltaY();
    static void setRelativeMouseMode(SDL_Window* window, bool enable);

private:
    static bool quitRequested;
    static const bool* keyboardState;
    static float mouseDeltaX;
    static float mouseDeltaY;

    // --- GESTIONE HARDWARE CONTROLLER ---
    static SDL_Gamepad* m_gamepad;
    
    // Soglia matematica per filtrare il rumore meccanico delle levette analogiche (Stick Drift)
    static const int JOYSTICK_DEAD_ZONE = 8000; 

    static void handleGamepadConnect(SDL_JoystickID joystickID);
    static void handleGamepadDisconnect(SDL_JoystickID joystickID);
};