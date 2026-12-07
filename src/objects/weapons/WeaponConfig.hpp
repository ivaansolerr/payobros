#pragma once

#include "ecs/components/WeaponComponents.hpp"

struct WeaponConfig {
    ProjectileConfig projectile;
    ProjectileOwner owner = ProjectileOwner::Player;
    float fireCooldown = 0.0f;
    float reloadDuration = 1.0f;
    int magazineCapacity = 10;
};