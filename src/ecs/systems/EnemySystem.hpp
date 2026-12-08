#pragma once

#include "ecs/components/Components.hpp"
#include "ecs/components/EnemyComponents.hpp"
#include "levels/Level.hpp"
#include <entt/entt.hpp>
#include <raylib.h>
#include <vector>

struct EnemyShot {
  Vector2 origin;
  Vector2 direction;
};

class EnemySystem {
public:
  // targets: centro de cada jugador vivo
  std::vector<EnemyShot> Update(entt::registry &registry, float deltaTime,
                                const Level &level,
                                const std::vector<Vector2> &targets);

  void Render(const entt::registry &registry);

  // Texturas de la albóndiga soldado y el costillar. Cargar tras InitWindow; descargar al salir.
  void LoadTextures();
  void UnloadTextures();

private:
  void RenderRibs(const Bounds &bounds, const EnemySprite &sprite) const;

  static constexpr int MEATBALL_FRAMES = 3;   // idle, walk1, walk2
  static constexpr int RIBS_PARTS = 3;        // cuerpo y dos patas, que se animan por código
  Texture2D meatballTextures[MEATBALL_FRAMES] = {};
  Texture2D ribsTextures[RIBS_PARTS] = {};
};
