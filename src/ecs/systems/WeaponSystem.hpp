#pragma once

#include "ecs/components/WeaponComponents.hpp"
#include "levels/Level.hpp"
#include <entt/entt.hpp>
#include <raylib.h>

// Dueño: armas (Weapon, Projectile, MeleeWeapon, cajas de munición)
class WeaponSystem {
public:
  static void ConnectCleanup(entt::registry &registry);
  static entt::entity Spawn(entt::registry &registry, b2World &world,
                            Vector2 origin, Vector2 direction,
                            const ProjectileConfig &config,
                            ProjectileOwner owner);
  void Update(entt::registry &registry, float deltaTime, const Level &level, Rectangle cameraView);
  void Render(const entt::registry &registry);
  void RenderPickups(const entt::registry &registry, const Level &level);
  void UpdateMelee(entt::registry &registry, float deltaTime, Rectangle ownerBounds, float ownerFacingX);
  void RenderMelee(const entt::registry &registry);
};
