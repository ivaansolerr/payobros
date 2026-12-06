#pragma once

#include <entt/entt.hpp>

// Dueño: enemigos (Enemy: patrulla, persecución, disparo)
class EnemySystem {
public:
  void Update(entt::registry &registry, float deltaTime);
};
