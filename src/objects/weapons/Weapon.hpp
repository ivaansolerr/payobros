#pragma once

#include "WeaponConfig.hpp"
#include <box2d/box2d.h>
#include <entt/entt.hpp>
#include <raylib.h>

using namespace std;

class Weapon {
public:
  explicit Weapon(WeaponConfig config = {});

  void handleInput(Vector2 origin, Vector2 direction, entt::registry &registry, b2World &world);
  void update(float deltaTime);

  bool shoot(Vector2 origin, Vector2 direction, entt::registry &registry, b2World &world);
  void setConfig(WeaponConfig config);
  void reload();
  void clear();

  int getAmmoInMagazine() const { return ammoInMagazine; }
  int getMagazineCapacity() const { return config.magazineCapacity; }
  bool isReloading() const { return reloadRemaining > 0.0f; }
  void refillAmmo();

private:
  WeaponConfig config;
  float cooldownRemaining = 0.0f;
  float reloadRemaining = 0.0f;
  int ammoInMagazine = 0;
};