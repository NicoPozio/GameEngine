#include "input.hpp"
#include <glad/glad.h>
#include <cmath>
#include <algorithm>
#include "imgui_impl_sdl3.h"

bool Input::quitRequested = false;
const bool* Input::keyboardState = nullptr;
float Input::mouseDeltaX = 0.0f;
float Input::mouseDeltaY = 0.0f;
SDL_Gamepad* Input::m_gamepad = nullptr;

void Input::init() {
    // Inizializzazione esplicita del sottosistema Gamepad in SDL3
    SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

void Input::cleanup() {
    if (m_gamepad) {
        SDL_CloseGamepad(m_gamepad);
        m_gamepad = nullptr;
    }
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void Input::handleGamepadConnect(SDL_JoystickID joystickID) {
    if (!m_gamepad) {
        m_gamepad = SDL_OpenGamepad(joystickID);
        if (m_gamepad) {
            SDL_Log("Gamepad inizializzato con successo: %s", SDL_GetGamepadName(m_gamepad));
        }
    }
}

void Input::handleGamepadDisconnect(SDL_JoystickID joystickID) {
    if (m_gamepad && SDL_GetGamepadID(m_gamepad) == joystickID) {
        SDL_Log("Gamepad disconnesso dall'hardware.");
        SDL_CloseGamepad(m_gamepad);
        m_gamepad = nullptr;
    }
}

void Input::update() {
    mouseDeltaX = 0.0f;
    mouseDeltaY = 0.0f;
    SDL_Event event;
    
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT) {
            quitRequested = true;
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            mouseDeltaX = event.motion.xrel;
            mouseDeltaY = event.motion.yrel;
        }
        else if (event.type == SDL_EVENT_WINDOW_RESIZED) {
            glViewport(0, 0, event.window.data1, event.window.data2);
        }
        // Intercettazione eventi controller
        else if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            handleGamepadConnect(event.gdevice.which);
        }
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            handleGamepadDisconnect(event.gdevice.which);
        }
    }
    int numkeys;
    keyboardState = SDL_GetKeyboardState(&numkeys);
}

float Input::getAxis(const std::string& axisName) {
    if (!keyboardState) return 0.0f;
    float value = 0.0f;

    // Mappatura Asse Z (Profondità / Avanti-Indietro)
    if (axisName == "MoveForward") {
        if (keyboardState[SDL_SCANCODE_W]) value += 1.0f;
        if (keyboardState[SDL_SCANCODE_S]) value -= 1.0f;
        
        if (m_gamepad) {
            Sint16 axisY = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_LEFTY);
            if (std::abs(axisY) > JOYSTICK_DEAD_ZONE) {
                // Normalizzazione scalare da intervallo intero a [-1.0, 1.0].
                // Inversione del segno: nei gamepad standard la Y è positiva verso il basso.
                value -= (float)axisY / 32767.0f; 
            }
        }
    }
    // Mappatura Asse X (Laterale / Destra-Sinistra)
    else if (axisName == "MoveRight") {
        if (keyboardState[SDL_SCANCODE_D]) value += 1.0f;
        if (keyboardState[SDL_SCANCODE_A]) value -= 1.0f;
        
        if (m_gamepad) {
            Sint16 axisX = SDL_GetGamepadAxis(m_gamepad, SDL_GAMEPAD_AXIS_LEFTX);
            if (std::abs(axisX) > JOYSTICK_DEAD_ZONE) {
                value += (float)axisX / 32767.0f;
            }
        }
    }

    // La funzione clamp impedisce che la combinazione simultanea di tastiera
    // e gamepad produca un vettore di magnitudo superiore a 1.0.
    return std::clamp(value, -1.0f, 1.0f);
}

bool Input::isActionPressed(const std::string& actionName) {
    if (!keyboardState) return false;

    if (actionName == "Jump") {
        bool kbd = keyboardState[SDL_SCANCODE_SPACE];
        // Bottone SUD (A su Xbox, Croce su PlayStation)
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_SOUTH) : false;
        return kbd || pad;
    }
    else if (actionName == "Sprint") {
        bool kbd = keyboardState[SDL_SCANCODE_LSHIFT];
        // Pressione della levetta analogica sinistra (L3)
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_LEFT_STICK) : false;
        return kbd || pad;
    }
    else if (actionName == "Crouch") {
        bool kbd = keyboardState[SDL_SCANCODE_LCTRL];
        // Bottone EST (B su Xbox, Cerchio su PlayStation)
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_EAST) : false;
        return kbd || pad;
    }
    else if (actionName == "CameraToggle") { 
        bool kbd = keyboardState[SDL_SCANCODE_V];
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP) : false;
        return kbd || pad;
    }
    else if (actionName == "Pause") {
        bool kbd = keyboardState[SDL_SCANCODE_ESCAPE];
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_START) : false;
        return kbd || pad;
    }
    else if (actionName == "Attack") {
        // Lettura del click sinistro del mouse
        float mouseX, mouseY;
        Uint32 mouseState = SDL_GetMouseState(&mouseX, &mouseY);
        bool mouseClick = (mouseState & SDL_BUTTON_MASK(SDL_BUTTON_LEFT)) != 0;

        // Pulsante di attacco sul Gamepad: Bottone OVEST (X su Xbox, Quadrato su PlayStation)
        // Oppure potresti usare il grilletto destro (RT), ma il bottone frontale è più semplice per ora.
        bool pad = m_gamepad ? SDL_GetGamepadButton(m_gamepad, SDL_GAMEPAD_BUTTON_WEST) : false;
        
        return mouseClick || pad;
    }

    return false;
}

void Input::setRelativeMouseMode(SDL_Window* window, bool enable) {
    // Iniezione esplicita della dipendenza della finestra richiesta da SDL3
    if (window) {
        SDL_SetWindowRelativeMouseMode(window, enable);
    }
}

bool Input::isQuitRequested() { 
    return quitRequested; 
}

float Input::getMouseDeltaX() { 
    return mouseDeltaX; 
}

float Input::getMouseDeltaY() { 
    return mouseDeltaY; 
}