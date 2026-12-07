#include "WeaponSystem.hpp"
#include "ecs/components/WeaponComponents.hpp"

static void destroyBody(entt::registry &registry, entt::entity entity) {
  PhysicsBody &physics = registry.get<PhysicsBody>(entity);
  if (physics.body != nullptr) {
    physics.world->DestroyBody(physics.body);
    physics.body = nullptr;
  }
}

void WeaponSystem::ConnectCleanup(entt::registry &registry) {
  registry.on_destroy<PhysicsBody>().connect<&destroyBody>();
}

void WeaponSystem::Update(entt::registry &, float) {}
