/**
 * @file game_loop.cpp
 * @brief Bootstrap dell'applicazione.
 */
#include <filesystem>
#include <iostream>
#include "engine.hpp"

int main(int argc, char* argv[]) {
    if(!std::filesystem::exists("assets")){
        if(std::filesystem::exists("../assets")){
            std::filesystem::current_path("..");
        }else{
            std::cerr << "ERRORE CRITICO: Directory 'assets' non trovata." << std::endl;
        }
    }

    Engine engine;
    engine.run();
    return 0;
}