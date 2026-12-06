#pragma once

#include <entt/entt.hpp>

// Dueño: jugador, visual (skins, animaciones, armas colgadas, HUD)
class PlayerRenderSystem {
public:
  void Render(const entt::registry &registry);
};
