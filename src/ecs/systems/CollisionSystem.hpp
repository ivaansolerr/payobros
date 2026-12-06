#pragma once

#include <entt/entt.hpp>

// Dueño: nivel y colisiones (pisotón, daño, impactos de balas)
class CollisionSystem {
public:
  void Update(entt::registry &registry, float deltaTime);
};
