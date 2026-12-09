#pragma once

#include <entt/entt.hpp>
#include "entities/Rope.hpp"
#include <raylib.h>

// Dueño: mundo (cuerdas). Dibuja las entidades del mundo; llamar dentro de BeginMode2D.
// Las cuerdas se ven como utensilios colgados: gancho + mango repetido + cabeza.
class RenderSystem {
public:
  void LoadTextures();
  void UnloadTextures();
  void Render(const entt::registry &registry);

private:
  struct UtensilSprite {
    Texture2D hook = {};
    Texture2D handle = {};
    Texture2D head = {};
  };
  static constexpr int UTENSIL_COUNT = 4;
  UtensilSprite utensils[UTENSIL_COUNT];

  void drawRope(const Rope &rope) const;
};
