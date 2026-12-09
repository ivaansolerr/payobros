#pragma once

#include <entt/entt.hpp>

// Dueño: jugador (cuerdas y escalada)
class ClimbSystem {
public:
  void Attach(entt::registry &registry);
  void Update(entt::registry &registry, float deltaTime);
};
