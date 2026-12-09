#include "ClimbSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include <cmath>
#include <vector>

namespace {
// Distancia euclídea mínima entre un punto y un segmento de línea
float pointToSegmentDistance(Vector2 p, Vector2 a, Vector2 b) {
  float dx = b.x - a.x;
  float dy = b.y - a.y;
  float l2 = dx * dx + dy * dy;
  if (l2 == 0.0f) {
    float px = p.x - a.x;
    float py = p.y - a.y;
    return std::sqrt(px * px + py * py);
  }
  float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
  if (t < 0.0f) t = 0.0f;
  else if (t > 1.0f) t = 1.0f;
  float projX = a.x + t * dx;
  float projY = a.y + t * dy;
  float diffX = p.x - projX;
  float diffY = p.y - projY;
  return std::sqrt(diffX * diffX + diffY * diffY);
}

// Proyección de un punto sobre el segmento de la cuerda (0.0 = top, 1.0 = bottom)
float calculateProgressAlongRope(Vector2 p, const Rope &rope) {
  float dx = rope.bottomPoint.x - rope.topPoint.x;
  float dy = rope.bottomPoint.y - rope.topPoint.y;
  float l2 = dx * dx + dy * dy;
  if (l2 == 0.0f) return 0.0f;
  float t = ((p.x - rope.topPoint.x) * dx + (p.y - rope.topPoint.y) * dy) / l2;
  if (t < 0.0f) t = 0.0f;
  else if (t > 1.0f) t = 1.0f;
  return t;
}
}  // namespace

void ClimbSystem::Attach(entt::registry &registry) {
  struct NewClimb {
    entt::entity player;
    Rope rope;
    float progress;
  };
  std::vector<NewClimb> attached;

  auto ropes = registry.view<Rope>();

  registry.view<Bounds, PlayerBody, const PlayerStatus>(entt::exclude<Climbing>).each(
      [&](entt::entity player, Bounds &boundsComponent, PlayerBody &body,
          const PlayerStatus &status) {
        if (!status.alive || status.ropeDetachTimer > 0.0f) return;

        Rectangle &bounds = boundsComponent.rect;
        Vector2 center = {bounds.x + bounds.width / 2.0f, bounds.y + bounds.height / 2.0f};

        for (entt::entity ropeEntity : ropes) {
          const Rope &rope = ropes.get<Rope>(ropeEntity);
          float dist = pointToSegmentDistance(center, rope.topPoint, rope.bottomPoint);
          // Si el cuerpo del jugador toca la cuerda (adhesión automática al entrar en contacto)
          if (dist <= bounds.width * 0.5f + 4.0f) {
            float progress = calculateProgressAlongRope(center, rope);

            // Centrar al jugador en la cuerda
            bounds.x = rope.topPoint.x + (rope.bottomPoint.x - rope.topPoint.x) * progress - bounds.width / 2.0f;
            bounds.y = rope.topPoint.y + (rope.bottomPoint.y - rope.topPoint.y) * progress - bounds.height / 2.0f;

            body.velocityY = 0.0f;
            body.knockbackX = 0.0f;
            body.grounded = false;
            attached.push_back({player, rope, progress});
            break;
          }
        }
      });

  for (const NewClimb &climb : attached) {
    registry.emplace<Climbing>(climb.player, Climbing{climb.rope, climb.progress});
  }
}

void ClimbSystem::Update(entt::registry &registry, float deltaTime) {
  using namespace PlayerPhysics;

  std::vector<entt::entity> detached;

  registry.view<Bounds, PlayerBody, PlayerStatus, Climbing, const PlayerInput>().each(
      [&](entt::entity player, Bounds &boundsComponent, PlayerBody &body, PlayerStatus &status,
          Climbing &climbing, const PlayerInput &input) {
        if (!status.alive) return;

        Rectangle &bounds = boundsComponent.rect;
        const Rope &rope = climbing.rope;
        float &progress = climbing.progress;

        // Saltar fuera de la cuerda
        if (input.jumpRequested) {
          detached.push_back(player);
          status.ropeDetachTimer = ROPE_DETACH_COOLDOWN;
          body.velocityY = JUMP_FORCE * 0.85f;
          float dirX = (input.dirX != 0.0f) ? input.dirX : (input.facingX * 0.5f);
          body.knockbackX = dirX * MOVE_SPEED * 0.85f;
          body.grounded = false;
          return;
        }

        // Movimiento sobre la cuerda
        if (rope.length > 0.0f) {
          if (input.dirY > 0.0f) {
            // Subir activamente
            progress -= (CLIMB_SPEED * deltaTime) / rope.length;
          } else if (input.dirY < 0.0f) {
            // Bajar activamente
            progress += (CLIMB_SPEED * deltaTime) / rope.length;
          } else {
            // Deslizamiento pasivo: cae poco a poco si no pulsa nada
            progress += (ROPE_SLIDE_SPEED * deltaTime) / rope.length;
          }
        }

        // extremos de la cuerda
        if (progress < 0.0f) {
          progress = 0.0f;
        } else if (progress >= 1.0f) {
          detached.push_back(player);
          status.ropeDetachTimer = 0.3f;
          body.velocityY = ROPE_SLIDE_SPEED;
          body.grounded = false;
          return;
        }

        // Interpolar posición exacta sobre la cuerda
        bounds.x = rope.topPoint.x + (rope.bottomPoint.x - rope.topPoint.x) * progress - bounds.width / 2.0f;
        bounds.y = rope.topPoint.y + (rope.bottomPoint.y - rope.topPoint.y) * progress - bounds.height / 2.0f;

        body.velocityY = 0.0f;
        body.grounded = false;
      });

  for (entt::entity player : detached) {
    registry.remove<Climbing>(player);
  }
}
