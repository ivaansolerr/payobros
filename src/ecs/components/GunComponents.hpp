#pragma once

#include "ecs/components/WeaponComponents.hpp"

struct WeaponConfig {
  ProjectileConfig projectile;
  ProjectileOwner owner = ProjectileOwner::Player;
  float fireCooldown = 0.0f;
  float reloadDuration = 1.0f;
  int magazineCapacity = 10;
};

// Arma de fuego: su config y su estado de cargador
struct Gun {
  WeaponConfig config;
  float cooldownRemaining = 0.0f;
  float reloadRemaining = 0.0f;
  int ammo = 0;     // balas en el cargador puesto
  int reserve = 0;  // balas del cargador extra (como mucho magazineCapacity)
};
