#pragma once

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
};
