#pragma once

#include <entt/entt.hpp>

// Dueño: armas (Weapon, Projectile, MeleeWeapon, cajas de munición)
class WeaponSystem {
public:
  void Update(entt::registry &registry, float deltaTime);
};
