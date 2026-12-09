#pragma once

#include <entt/entt.hpp>

// Dueño: jugador (lectura del teclado)
class PlayerInputSystem {
public:
  void Update(entt::registry &registry);
};
