#include "systems/day_night_system.hpp"
#include "components.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <cmath>
#include <entt/entt.hpp>


void DayNightSystem::update(entt::registry& registry, float dt){
    auto& clock = registry.ctx().get<WorldClock>();
    if(!clock.enabled){
        return;
    }

    auto& env = registry.ctx().get<Environment>();

    if(clock.autoTime){
        /*Dividi la durata di un giorno, 24h, per quanto dura un secondo
        e poi moltiplichi per dt, cosi aumenti ogni frame della giusta quantita di tempo*/
        clock.timeOfDay += (24.0f/ clock.dayLength)*dt;
        if (clock.timeOfDay >= 24.0f) { clock.timeOfDay -= 24.0f;}
    }

    const float PI = 3.14159265f;
    float h = (clock.timeOfDay -6.0f) /12.0f * PI;
    glm::vec3 sunPos = glm::vec3(std::cos(h), std::sin(h), 0.35f);


    float elev = glm::normalize(sunPos).y;
        if (elev > 0.0f) {
        env.sunDirection = -glm::normalize(sunPos);
        float d = glm::clamp(elev, 0.0f, 1.0f);
        env.sunColor     = glm::mix(glm::vec3(1.0f,0.55f,0.30f), glm::vec3(1.0f,0.95f,0.85f), d);
        env.sunIntensity = glm::mix(0.3f, 1.0f, d);
        env.ambientColor = glm::vec3(glm::mix(0.06f, 0.20f, d));
        env.fogColor     = glm::mix(glm::vec3(0.70f,0.50f,0.40f), glm::vec3(0.60f,0.65f,0.70f), d);
    } else {
        env.sunDirection = glm::normalize(sunPos);
        env.sunColor     = glm::vec3(0.4f, 0.5f, 0.8f);
        env.sunIntensity = 0.20f * clock.moonPhase;
        env.ambientColor = glm::vec3(0.03f + 0.05f * clock.moonPhase);
        env.fogColor     = glm::vec3(0.05f, 0.06f, 0.10f);
    }

}