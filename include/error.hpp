#pragma once
#include <SDL3/SDL.h>
#include <cstdlib>

// GE_FATAL — errore irrecuperabile, ATTIVO ANCHE IN RELEASE.
// Per fallimenti profondi che non si possono gestire: logga e abortisce.
#define GE_FATAL(msg) \
    do { \
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, \
            "ERRORE FATALE: %s  (%s:%d)", (msg), __FILE__, __LINE__); \
        std::abort(); \
    } while (0)

// GE_ASSERT — invariante / bug del programmatore.
// Attivo in debug, COMPILATO VIA in release (quando NDEBUG e' definito).
#ifdef NDEBUG
    #define GE_ASSERT(cond, msg) ((void)0)
#else
    #define GE_ASSERT(cond, msg) \
        do { \
            if (!(cond)) { \
                SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, \
                    "ASSERT FALLITO: (%s)  %s  (%s:%d)", #cond, (msg), __FILE__, __LINE__); \
                std::abort(); \
            } \
        } while (0)
#endif

// GE_SLOW_ASSERT — controlli costosi (validazioni pesanti).
// Spenti sempre, tranne quando compili definendo GE_ENABLE_SLOW_ASSERTS.
#ifdef GE_ENABLE_SLOW_ASSERTS
    #define GE_SLOW_ASSERT(cond, msg) \
        do { \
            if (!(cond)) { \
                SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, \
                    "SLOW ASSERT FALLITO: (%s)  %s  (%s:%d)", #cond, (msg), __FILE__, __LINE__); \
                std::abort(); \
            } \
        } while (0)
#else
    #define GE_SLOW_ASSERT(cond, msg) ((void)0)
#endif