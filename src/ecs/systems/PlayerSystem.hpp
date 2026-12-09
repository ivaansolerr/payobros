#pragma once

#include "ecs/components/PlayerComponents.hpp"
#include "levels/Level.hpp"
#include <entt/entt.hpp>
#include <raylib.h>

// Dueño: jugador, lógica (creación, movimiento, daño, temporizadores)
class PlayerSystem {
public:
  static entt::entity Create(entt::registry &registry, float x, float y, float width,
                             float height, PlayerKeys keys, Color color,
                             CharacterSkin character);

  // Devuelve false si no ha hecho daño (jugador muerto o invulnerable)
  static bool TakeDamage(entt::registry &registry, entt::entity player, int amount, float fromX);
  static void BounceOnEnemy(entt::registry &registry, entt::entity player, float enemyTopY,
                            bool extraJumpImpulse = true);

  void Update(entt::registry &registry, float deltaTime, const Level &level, int screenWidth);
  void KillFallen(entt::registry &registry, int mapHeight);
};
