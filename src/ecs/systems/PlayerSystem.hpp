#pragma once

#include <entt/entt.hpp>

// Dueño: jugador, lógica (Player: input, movimiento, vida, cuerdas)
class PlayerSystem {
public:
  void Update(entt::registry &registry, float deltaTime);
};
