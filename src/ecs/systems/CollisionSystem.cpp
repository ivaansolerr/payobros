#include "CollisionSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include "ecs/systems/PlayerSystem.hpp"
#include <raylib.h>

void CollisionSystem::PlayersVsEnemies(entt::registry &registry) {
  for (auto enemy : registry.view<Bounds, EnemyTag>()) {
    const Rectangle eb = registry.get<Bounds>(enemy).rect;
    const float enemyCenterX = eb.x + eb.width / 2.0f;
    bool stomped = false;

    for (auto player : registry.view<PlayerTag>()) {
      if (!registry.get<PlayerStatus>(player).alive) continue;
      const Rectangle pb = registry.get<Bounds>(player).rect;
      if (!CheckCollisionRecs(pb, eb)) continue;

      const bool falling = registry.get<PlayerBody>(player).velocityY > 0.0f;
      if (falling && (pb.y + pb.height <= eb.y + 14.0f)) {
        PlayerSystem::BounceOnEnemy(registry, player, eb.y, true);
        stomped = true;
      } else {
        PlayerSystem::TakeDamage(registry, player, 1, enemyCenterX);
      }
    }

    if (stomped) registry.destroy(enemy);
  }
}

void CollisionSystem::CollectAmmo(entt::registry &registry,
                                  const std::function<bool(entt::entity, AmmoType)> &take) {
  std::vector<entt::entity> collected;

  for (auto box : registry.view<Bounds, AmmoPickup>()) {
    const Rectangle &bounds = registry.get<Bounds>(box).rect;
    const AmmoType type = registry.get<AmmoPickup>(box).type;

    for (auto player : registry.view<PlayerTag>()) {
      if (registry.get<PlayerStatus>(player).alive &&
          CheckCollisionRecs(registry.get<Bounds>(player).rect, bounds) && take(player, type)) {
        collected.push_back(box);
        break;
      }
    }
  }

  for (entt::entity box : collected) registry.destroy(box);
}

void CollisionSystem::MeleeHits(entt::registry &registry) {
  std::vector<entt::entity> struck;

  for (auto knife : registry.view<Bounds, MeleeAttack>()) {
    if (registry.get<MeleeAttack>(knife).attackTimer <= 0.0f) continue;
    const Rectangle &hitbox = registry.get<Bounds>(knife).rect;

    for (auto enemy : registry.view<Bounds, EnemyTag>()) {
      if (CheckCollisionRecs(hitbox, registry.get<Bounds>(enemy).rect)) {
        struck.push_back(enemy);
      }
    }
  }

  for (entt::entity enemy : struck) {
    if (registry.valid(enemy)) registry.destroy(enemy);
  }
}

void CollisionSystem::ProjectileHits(entt::registry &registry) {
  std::vector<entt::entity> finished;

  for (auto bullet : registry.view<ProjectileData, Bounds>()) {
    const ProjectileData &data = registry.get<ProjectileData>(bullet);
    const Rectangle &box = registry.get<Bounds>(bullet).rect;
    const Vector2 center = {box.x + box.width / 2.0f, box.y + box.height / 2.0f};
    const float radius = data.config.radius;

    if (data.owner == ProjectileOwner::Player) {
      for (auto enemy : registry.view<Bounds, EnemyTag>()) {
        if (CheckCollisionCircleRec(center, radius, registry.get<Bounds>(enemy).rect)) {
          finished.push_back(bullet);
          finished.push_back(enemy);
          break;
        }
      }
      continue;
    }

    for (auto player : registry.view<PlayerTag>()) {
      if (!registry.get<PlayerStatus>(player).alive ||
          !CheckCollisionCircleRec(center, radius, registry.get<Bounds>(player).rect)) {
        continue;
      }
      PlayerSystem::TakeDamage(registry, player, 1, center.x);
      finished.push_back(bullet);
      break;
    }
  }

  for (entt::entity entity : finished) {
    if (registry.valid(entity)) registry.destroy(entity);
  }
}
