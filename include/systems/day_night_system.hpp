#pragma once
#include <entt/entt.hpp>


/*Esempio di sistema all'interno di ECS*/
class DayNightSystem{
public:
    void update(entt::registry& registry, float dt);
};