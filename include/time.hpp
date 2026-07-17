#pragma once
#include <cstdint>

/**
 * @file time.hpp
 * @brief Astrazione dell'High-Resolution Performance Counter.
 *
 * Modulo responsabile del campionamento temporale ad alta precisione.
 * Calcola il differenziale temporale (Delta Time) trascorso tra i cicli del processore. 
 * I dati scalari forniti da questa classe sono il fondamento per l'integrazione numerica 
 * delle equazioni del moto nei sistemi fisici del motore.
 */


class Time {
public:
    static void update();
    static float getDeltaTime();

private:
    static uint64_t lastTime;
    static float deltaTime;
};