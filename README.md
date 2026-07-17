# Custom 3D Game Engine

Un motore di gioco 3D scritto **da zero in C++ e OpenGL**, come progetto personale.
Architettura Entity-Component-System, illuminazione dinamica con ombre, fisica,
animazioni scheletriche e strumenti di editing/debug integrati.

> ⚠️ **Piattaforma:** al momento compila e gira **solo su Windows** (toolchain MinGW-w64).
> Il codice usa alcune API Windows (statistiche di memoria) e il `CMakeLists.txt`
> punta a un percorso SDL3 locale. È costruito su tecnologie cross-platform,
> quindi un port a Linux/macOS è fattibile ma non ancora realizzato.

## Caratteristiche

- **ECS** con [EnTT](https://github.com/skypjack/entt): entità come ID, componenti-dato,
  sistemi stateless, risorse globali nel contesto del registry.
- **Rendering** OpenGL 3.3 core:
  - Classe `Shader` con caricamento da file e cache delle uniform.
  - Luci puntiformi multiple con attenuazione, luce direzionale (sole), ambiente.
  - **Shadow mapping** con PCF, **fog** esponenziale.
  - Materiali con texture, **multi-mesh / multi-material** per modello, **alpha cutout** per il fogliame.
  - **Frustum culling**, **UBO** condiviso per le matrici di camera.
  - Ciclo **giorno/notte** con luna e fasi lunari.
- **Fisica** con [ReactPhysics3D](https://github.com/DanielChappuis/reactphysics3d): corpi rigidi, collider capsula/box, raycast.
- **Animazioni scheletriche** da glTF: skinning, macchina a stati, interpolazione con quaternioni.
- **Sistema di scene** data-driven: prefab ed entità in JSON, con **editor in-engine** per posizionare gli oggetti e salvare la scena.
- **Debug tools** con [Dear ImGui](https://github.com/ocornut/imgui): FPS/frame-time, statistiche di render (draw call, triangoli, culled), visualizzazione collision box, griglia/assi, controlli live di luci e ambiente.
- **Input** tastiera + mouse + gamepad, con astrazione ad azioni/assi.
- Camera prima/terza persona con spring arm.

## Requisiti

- **Windows** 10/11
- **MinGW-w64** (testato con MSYS2, `g++` C++17)
- **CMake** ≥ 3.15

## Dipendenze

**Come git submodule** (si scaricano clonando):
- ReactPhysics3D **v0.10.2**
- Dear ImGui

**Da installare a sistema** (es. via MSYS2):
- SDL3 (build MinGW)
- GLM — `pacman -S mingw-w64-x86_64-glm`
- EnTT — `pacman -S mingw-w64-x86_64-entt`

**Incluse nel repo** (header-only, in `include/`): glad, stb_image, tiny_gltf, tiny_obj_loader.

## Build

1. Clona **con i submodule**:
```bash
   git clone --recurse-submodules https://github.com/tuo-utente/nome-repo.git
```
   (se hai già clonato senza: `git submodule update --init --recursive`)

2. Installa SDL3, GLM ed EnTT (vedi Dipendenze). Poi in `CMakeLists.txt` aggiorna i percorsi SDL3:
```cmake
   target_include_directories(game PRIVATE "C:/tuo/percorso/SDL3/include")
   target_link_directories(game PRIVATE   "C:/tuo/percorso/SDL3/lib")
```

3. Configura e compila:
```bash
   cmake -S . -B build -G "MinGW Makefiles"
   cmake --build build
```

4. Copia `SDL3.dll` accanto a `build/game.exe` e lancia (oppure usa VS Code + CMake Tools).

## Asset

I modelli 3D e le texture **non sono inclusi** nel repository, per rispettare le licenze
degli autori e mantenere il repo leggero. Le cartelle `assets/models/` e `assets/textures/`
sono ignorate da git. Per far girare l'engine con contenuti, aggiungi lì i tuoi modelli
glTF/GLB e texture, e aggiorna i prefab in `assets/prefabs/`.
(Shader, prefab e scene JSON sono inclusi.)

## Controlli

| Azione | Tasto |
|---|---|
| Movimento | WASD / levetta sinistra |
| Camera | Mouse / levetta destra |
| Salto | Spazio |
| Corsa / Accovacciato | Shift / Ctrl |
| Prima/terza persona | V |
| Pausa (libera il mouse per l'editor) | Esc |

## Licenza

© 2026 Niccolò Pozio. **Tutti i diritti riservati.**
Questo codice è pubblicato a scopo dimostrativo/portfolio.
Non è concesso alcun permesso di usarlo, copiarlo, modificarlo o distribuirlo.

Le librerie di terze parti mantengono le proprie licenze (ReactPhysics3D — zlib;
Dear ImGui, EnTT, GLM, tiny_gltf, tiny_obj_loader — MIT; stb — MIT/public domain).