#pragma once

#include <entt/entt.hpp>

// Dueño: armas (Weapon, Projectile, MeleeWeapon, cajas de munición)
class WeaponSystem {
public:
  static void ConnectCleanup(entt::registry &registry);
  void Update(entt::registry &registry, float deltaTime);
};
