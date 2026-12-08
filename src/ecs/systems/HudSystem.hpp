#pragma once

#include <entt/entt.hpp>

// Dueño: interfaz de los jugadores (corazones y posición). player2 es entt::null con un jugador.
class HudSystem {
public:
  void Render(const entt::registry &registry, entt::entity player1, entt::entity player2,
              int numPlayers, int screenWidth);
};
