#pragma once

#include <entt/entt.hpp>

// Dueño: compartido (base de ECS)
// Dibuja las entidades del mundo. Debe llamarse dentro de BeginMode2D/EndMode2D.
class RenderSystem {
public:
  void Render(const entt::registry &registry);
};
