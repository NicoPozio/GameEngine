#include <glad/glad.h>
#include "window.hpp"
#include "error.hpp"

Window::Window(const std::string& title, int width, int height) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    m_window.reset(SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE));
    
    m_glContext = SDL_GL_CreateContext(m_window.get());
    SDL_GL_SetSwapInterval(1);   //1 = sincronizza col refresh (di solito 60). Metti 2 per ~30 fps
    
    if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        GE_FATAL("Inizializzazione di GLAD fallita: contesto OpenGL non disponibile");
    }      
}

Window::~Window() {
    if (m_glContext) SDL_GL_DestroyContext(m_glContext);
}

void Window::swapBuffers() {
    SDL_GL_SwapWindow(m_window.get());
}