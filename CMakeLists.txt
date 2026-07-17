cmake_minimum_required(VERSION 3.15)
project(GameEngine VERSION 1.0 LANGUAGES CXX)

#Impostazione dello standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#comandi per generare il file compile_commands.json
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#Elenco dei file sorgenti da compilare
set(SOURCES
    src/game_loop.cpp
    src/engine.cpp
    src/glad.cpp
    src/gltf_impl.cpp
    src/input.cpp
    src/resource_manager.cpp
    src/scene_serializer.cpp
    src/stb_impl.cpp
    src/time.cpp
    src/window.cpp
    src/raycast_callback.cpp
    src/shader.cpp
    src/day_night_system.cpp
    src/player_controller_system.cpp
    src/camera_system.cpp
)

#Dear ImGui: core + backend di piattaforma (SDL3) e di rendering (OpenGL3)
set(IMGUI_SOURCES
    external/imgui/imgui.cpp
    external/imgui/imgui_draw.cpp
    external/imgui/imgui_tables.cpp
    external/imgui/imgui_widgets.cpp
    external/imgui/imgui_demo.cpp
    external/imgui/backends/imgui_impl_sdl3.cpp
    external/imgui/backends/imgui_impl_opengl3.cpp
)

add_subdirectory(external/reactphysics3d)

add_executable(game ${SOURCES} ${IMGUI_SOURCES})

target_include_directories(game PRIVATE 
                            ${CMAKE_SOURCE_DIR}/include
                            "C:/Librerie/SDL3_mingw/include"
                            ${CMAKE_SOURCE_DIR}/external/reactphysics3d/include
                            ${CMAKE_SOURCE_DIR}/external/imgui
                            ${CMAKE_SOURCE_DIR}/external/imgui/backends
)

target_link_directories(game PRIVATE "C:/Librerie/SDL3_mingw/lib")

target_link_libraries(game PRIVATE 
    SDL3
    reactphysics3d
    psapi
)
                            
