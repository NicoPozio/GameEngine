/**
 * @file window.hpp
 * @brief Astrazione del sistema di finestre e del contesto OpenGL.
 */
#pragma once
#include <string>
#include "sdl_utils.hpp"

class Window {
public:
    Window(const std::string& title, int width, int height);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    SDL_Window* getNativeWindow() const { return m_window.get(); }
    SDL_GLContext getGLContext() const {return m_glContext;}
    void swapBuffers();

private:
    SDL_UniquePtr<SDL_Window> m_window;
    SDL_GLContext m_glContext = nullptr;
};