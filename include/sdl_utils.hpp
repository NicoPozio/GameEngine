/**
 * @file sdl_utils.hpp
 * @brief Wrapper RAII per le risorse SDL3.
 * Garantisce la deallocazione sicura tramite smart pointers e custom deleters.
 */
#pragma once
#include <SDL3/SDL.h>
#include <memory>

struct SDLDeleter {
    void operator()(SDL_Window* w) const { if (w) SDL_DestroyWindow(w); }
    void operator()(SDL_Renderer* r) const { if (r) SDL_DestroyRenderer(r); }
};

template<typename T>
using SDL_UniquePtr = std::unique_ptr<T, SDLDeleter>;