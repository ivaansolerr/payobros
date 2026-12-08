#include "HudSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include <raylib.h>

namespace {
void drawHealth(int x, int y, int health, int maxHealth, Color color) {
  for (int i = 0; i < maxHealth; i++) {
    Color heartColor = LIGHTGRAY;
    if (i < health) {
      heartColor = color;
    }

    const float hx = static_cast<float>(x + i * 22);
    const float hy = static_cast<float>(y);

    // dos círculos arriba y un triángulo hacia abajo
    DrawCircleV({hx + 5.0f, hy + 5.0f}, 5.0f, heartColor);
    DrawCircleV({hx + 13.0f, hy + 5.0f}, 5.0f, heartColor);
    DrawTriangle({hx, hy + 7.0f}, {hx + 9.0f, hy + 17.0f}, {hx + 18.0f, hy + 7.0f}, heartColor);
  }
}
}  // namespace

void HudSystem::Render(const entt::registry &registry, entt::entity player1,
                       entt::entity player2, int numPlayers, int screenWidth) {
  const Health &life1 = registry.get<Health>(player1);
  drawHealth(screenWidth - 80, 10, life1.current, life1.max, MAROON);
  if (numPlayers >= 2) {
    const Health &life2 = registry.get<Health>(player2);
    drawHealth(screenWidth - 80, 32, life2.current, life2.max, DARKBLUE);
  }

  const bool alive1 = registry.get<PlayerStatus>(player1).alive;
  const Rectangle &bounds1 = registry.get<Bounds>(player1).rect;

  if (numPlayers == 1) {
    DrawText(TextFormat("P1 X: %.0f | Y: %.0f", bounds1.x, bounds1.y), 10, 50, 16, MAROON);
    return;
  }

  if (alive1) {
    DrawText(TextFormat("P1 (Rojo) X: %.0f | Y: %.0f", bounds1.x, bounds1.y), 10, 50, 16,
             MAROON);
  } else {
    DrawText("P1 (Rojo): K.O.", 10, 50, 16, LIGHTGRAY);
  }

  if (registry.get<PlayerStatus>(player2).alive) {
    const Rectangle &bounds2 = registry.get<Bounds>(player2).rect;
    DrawText(TextFormat("P2 (Azul) X: %.0f | Y: %.0f", bounds2.x, bounds2.y), 10, 70, 16,
             DARKBLUE);
  } else {
    DrawText("P2 (Azul): K.O.", 10, 70, 16, LIGHTGRAY);
  }
}
