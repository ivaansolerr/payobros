#include "PlayerSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"

void PlayerSystem::Update(entt::registry &registry, float deltaTime, const Level &level,
                          int screenWidth) {
  using namespace PlayerPhysics;

  registry.view<Bounds, PlayerBody, const PlayerInput, const PlayerStatus>(
      entt::exclude<Climbing>).each(
      [&](Bounds &boundsComponent, PlayerBody &body, const PlayerInput &input,
          const PlayerStatus &status) {
        if (!status.alive) return;

        Rectangle &bounds = boundsComponent.rect;

        if (body.knockbackX > 0.0f) {
          body.knockbackX -= KNOCKBACK_DECAY * deltaTime;
          if (body.knockbackX < 0.0f) body.knockbackX = 0.0f;
        } else if (body.knockbackX < 0.0f) {
          body.knockbackX += KNOCKBACK_DECAY * deltaTime;
          if (body.knockbackX > 0.0f) body.knockbackX = 0.0f;
        }

        float moveX = (input.dirX * MOVE_SPEED + body.knockbackX) * deltaTime;
        bounds.x += moveX;

        if (const Rectangle *hit = level.checkCollision(bounds)) {
          if (moveX > 0.0f) {
            bounds.x = hit->x - bounds.width;
          } else if (moveX < 0.0f) {
            bounds.x = hit->x + hit->width;
          }
        }

        if (bounds.x < 0) {
          bounds.x = 0;
        }
        if (bounds.x + bounds.width > screenWidth) {
          bounds.x = screenWidth - bounds.width;
        }

        if (input.jumpRequested && body.grounded) {
          body.velocityY = JUMP_FORCE;
          body.grounded = false;
        }

        body.velocityY += GRAVITY * deltaTime;
        bounds.y += body.velocityY * deltaTime;
        body.grounded = false;

        if (const Rectangle *hit = level.checkCollision(bounds)) {
          if (body.velocityY > 0.0f) {
            bounds.y = hit->y - bounds.height;
            body.velocityY = 0.0f;
            body.grounded = true;
          } else if (body.velocityY < 0.0f) {
            bounds.y = hit->y + hit->height;
            body.velocityY = 0.0f;
          }
        }

        if (bounds.y < 0) {
          bounds.y = 0;
          body.velocityY = 0.0f;
        }
      });
}
