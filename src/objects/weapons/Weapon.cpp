#include "Weapon.hpp"
#include "ecs/systems/WeaponSystem.hpp"

using namespace std;

Weapon::Weapon(WeaponConfig config){
  this->config = config;
  this->ammoInMagazine = config.magazineCapacity;
}

void Weapon::handleInput(Vector2 origin, Vector2 direction, entt::registry &registry, b2World &world) {
  if (!isReloading() && cooldownRemaining <= 0.0f &&
      IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      shoot(origin, direction, registry, world)) {
    cooldownRemaining = config.fireCooldown;
  }
}

bool Weapon::shoot(Vector2 origin, Vector2 direction, entt::registry &registry, b2World &world) {
  if (ammoInMagazine <= 0 || isReloading()) {
    return false;
  }

  WeaponSystem::Spawn(registry, world, origin, direction, config.projectile, config.owner);
  --ammoInMagazine;
  return true;
}

void Weapon::update(float deltaTime) {
  cooldownRemaining -= deltaTime;

  if (reloadRemaining > 0.0f) {
    reloadRemaining -= deltaTime;
    if (reloadRemaining <= 0.0f) {
      reloadRemaining = 0.0f;
      ammoInMagazine = config.magazineCapacity;
    }
  }
}

void Weapon::setConfig(WeaponConfig config) {
  this->config = config;
  ammoInMagazine = config.magazineCapacity;
  reloadRemaining = 0.0f;
}

void Weapon::reload() {
  if (ammoInMagazine >= config.magazineCapacity || isReloading()) {
    return;
  }

  if (config.reloadDuration <= 0.0f) {
    ammoInMagazine = config.magazineCapacity;
    return;
  }

  reloadRemaining = config.reloadDuration;
}

void Weapon::clear() {
  cooldownRemaining = 0.0f;
  reloadRemaining = 0.0f;
  ammoInMagazine = config.magazineCapacity;
}

void Weapon::refillAmmo() {
    ammoInMagazine = config.magazineCapacity;
    reloadRemaining = 0.0f;
}