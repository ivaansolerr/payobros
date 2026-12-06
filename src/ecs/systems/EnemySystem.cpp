#include "EnemySystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/EnemyComponents.hpp"
#include <cmath>

// Intenta mover el rectángulo moveX píxeles en horizontal.
// No se mueve si hay una pared delante o si no hay suelo delante (un borde).
static bool tryWalk(Rectangle &rect, float moveX, const Level &level) {
  float probeX = (moveX > 0.0f) ? rect.x + rect.width + moveX : rect.x + moveX;

  Rectangle groundSensor = {probeX, rect.y + rect.height + 2.0f, 2.0f, 2.0f};
  Rectangle nextRect = {rect.x + moveX, rect.y, rect.width, rect.height};

  bool hasGroundAhead = (level.checkCollision(groundSensor) != nullptr);
  bool hitsWall = (level.checkCollision(nextRect) != nullptr);

  if (hasGroundAhead && !hitsWall) {
    rect.x += moveX;
    return true;
  }
  return false;
}

// El objetivo más cercano a un punto. Devuelve false si no hay ninguno.
static bool nearestTarget(const std::vector<Vector2> &targets, Vector2 from,
                          Vector2 &result) {
  if (targets.empty()) return false;

  float best = -1.0f;
  for (const Vector2 &t : targets) {
    float dx = t.x - from.x;
    float dy = t.y - from.y;
    float distance = dx * dx + dy * dy;
    if (best < 0.0f || distance < best) {
      best = distance;
      result = t;
    }
  }
  return true;
}

static Vector2 centerOf(const Rectangle &r) {
  return {r.x + r.width / 2.0f, r.y + r.height / 2.0f};
}

std::vector<EnemyShot> EnemySystem::Update(entt::registry &registry,
                                           float deltaTime, const Level &level,
                                           const std::vector<Vector2> &targets) {
  std::vector<EnemyShot> shots;   

  // Patrulla: todo lo que tenga Bounds + Patrol
  registry.view<Bounds, Patrol>().each([&](Bounds &bounds, Patrol &patrol) {
    float moveX = patrol.direction * patrol.speed * deltaTime;
    if (!tryWalk(bounds.rect, moveX, level)) {
      patrol.direction = -patrol.direction;   // pared o borde: media vuelta
    }
  });

  // Persecución: todo lo que tenga Bounds + Chase
  registry.view<Bounds, Chase>().each([&](Bounds &bounds, Chase &chase) {
    Vector2 center = centerOf(bounds.rect);
    Vector2 target = {0.0f, 0.0f};
    if (!nearestTarget(targets, center, target)) return;

    float dx = target.x - center.x;
    float dy = target.y - center.y;
    if (std::sqrt(dx * dx + dy * dy) > chase.detectionRadius) return;

    float moveX = 0.0f;
    if (dx > 0.0f) moveX = chase.speed * deltaTime;
    else if (dx < 0.0f) moveX = -chase.speed * deltaTime;

    if (moveX != 0.0f) tryWalk(bounds.rect, moveX, level);
  });

  registry.view<Bounds, Shooter>().each([&](Bounds &bounds, Shooter &shooter) {
    if (shooter.timer > 0.0f) shooter.timer -= deltaTime;
    if (shooter.timer > 0.0f) return;

    Vector2 center = centerOf(bounds.rect);
    Vector2 target = {0.0f, 0.0f};
    if (!nearestTarget(targets, center, target)) return;

    float dx = target.x - center.x;
    float dy = target.y - center.y;
    if (std::sqrt(dx * dx + dy * dy) > shooter.range) return;

    shooter.timer = shooter.cooldown;
    shots.push_back({center, {dx, dy}});
  });

  return shots;
}

void EnemySystem::Render(const entt::registry &registry) {
  registry.view<const Bounds, const EnemyKind>().each(
      [](const Bounds &bounds, const EnemyKind &kind) {
        Color color = (kind.type == EnemyType::Melee) ? BLACK : DARKPURPLE;
        DrawRectangleRec(bounds.rect, color);
      });
}
