#include "PlayerSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include "ecs/systems/PlayerRenderSystem.hpp"

entt::entity PlayerSystem::Create(entt::registry &registry, float x, float y, float width,
                                  float height, PlayerKeys keys, Color color,
                                  CharacterSkin character) {
  entt::entity player = registry.create();
  registry.emplace<PlayerTag>(player);
  registry.emplace<Bounds>(player, Bounds{{x, y, width, height}});
  registry.emplace<Health>(player, Health{PlayerPhysics::MAX_HEALTH, PlayerPhysics::MAX_HEALTH});
  registry.emplace<PlayerStatus>(player);
  registry.emplace<PlayerControls>(player, PlayerControls{keys});
  registry.emplace<PlayerInput>(player);
  registry.emplace<PlayerBody>(player);
  registry.emplace<PlayerSkin>(player, PlayerRenderSystem::LoadSkin(color, character));
  registry.emplace<PlayerAnimation>(player);
  return player;
}

bool PlayerSystem::TakeDamage(entt::registry &registry, entt::entity player, int amount,
                              float fromX) {
  using namespace PlayerPhysics;

  PlayerStatus &status = registry.get<PlayerStatus>(player);
  Health &life = registry.get<Health>(player);
  PlayerBody &body = registry.get<PlayerBody>(player);
  const Rectangle &bounds = registry.get<Bounds>(player).rect;

  if (!status.alive || status.invulnerableTimer > 0.0f) {
    return false;
  }

  life.current -= amount;

  if (life.current <= 0) {
    life.current = 0;
    status.alive = false;
    return true;
  }

  status.invulnerableTimer = INVULNERABLE_TIME;
  status.hurtTimer = HURT_TIME;

  const float centerX = bounds.x + bounds.width / 2.0f;
  body.knockbackX = centerX < fromX ? -KNOCKBACK_SPEED : KNOCKBACK_SPEED;
  body.velocityY = KNOCKBACK_JUMP;
  body.grounded = false;

  return true;
}

void PlayerSystem::BounceOnEnemy(entt::registry &registry, entt::entity player,
                                 float enemyTopY, bool extraJumpImpulse) {
  Rectangle &bounds = registry.get<Bounds>(player).rect;
  PlayerBody &body = registry.get<PlayerBody>(player);

  bounds.y = enemyTopY - bounds.height;
  if (extraJumpImpulse) {
    body.velocityY = PlayerPhysics::JUMP_FORCE * 0.75f;  // Rebote hacia arriba estilo Mario
  } else {
    body.velocityY = 0.0f;  // Se queda apoyado como un bloque normal
    body.grounded = true;
  }
}

void PlayerSystem::KillFallen(entt::registry &registry, int mapHeight) {
  registry.view<const Bounds, PlayerStatus>().each(
      [&](const Bounds &bounds, PlayerStatus &status) {
        if (status.alive && bounds.rect.y > mapHeight) status.alive = false;
      });
}

void PlayerSystem::Update(entt::registry &registry, float deltaTime, const Level &level,
                          int screenWidth) {
  using namespace PlayerPhysics;

  registry.view<PlayerStatus>().each([&](PlayerStatus &status) {
    if (!status.alive) return;

    if (status.invulnerableTimer > 0.0f) status.invulnerableTimer -= deltaTime;
    if (status.hurtTimer > 0.0f) status.hurtTimer -= deltaTime;
    if (status.ropeDetachTimer > 0.0f) status.ropeDetachTimer -= deltaTime;
  });

  registry.view<Bounds, PlayerBody, PlayerInput, const PlayerStatus>(
      entt::exclude<Climbing>).each(
      [&](Bounds &boundsComponent, PlayerBody &body, PlayerInput &input,
          const PlayerStatus &status) {
        if (!status.alive) return;

        Rectangle &bounds = boundsComponent.rect;

        if (body.sliding &&
            !level.overlapsHoneyAtSurface(bounds, body.slideSurfaceY)) {
          body.sliding = false;
        }
        const auto startSliding = [&]() {
          if (body.sliding || !body.grounded) return;
          const float honeySurfaceY = level.getHoneySurfaceY(bounds);
          if (honeySurfaceY >= 0.0f) {
            body.sliding = true;
            body.slideSurfaceY = honeySurfaceY;
            body.slideDirectionX = input.dirX != 0.0f
                                       ? (input.dirX > 0.0f ? 1.0f : -1.0f)
                                       : input.facingX;
          }
        };
        startSliding();

        if (body.knockbackX > 0.0f) {
          body.knockbackX -= KNOCKBACK_DECAY * deltaTime;
          if (body.knockbackX < 0.0f) body.knockbackX = 0.0f;
        } else if (body.knockbackX < 0.0f) {
          body.knockbackX += KNOCKBACK_DECAY * deltaTime;
          if (body.knockbackX > 0.0f) body.knockbackX = 0.0f;
        }

        float moveX = (input.dirX * MOVE_SPEED + body.knockbackX) * deltaTime;
        if (body.airSlideVelocityX != 0.0f && !body.grounded) {
          // Salto desde la miel: soltar o pulsar hacia delante conserva el impulso;
          // pulsar hacia atrás frena a la velocidad normal
          const bool backwards = input.dirX != 0.0f &&
                                 (input.dirX > 0.0f) != (body.airSlideVelocityX > 0.0f);
          moveX = backwards ? input.dirX * MOVE_SPEED * deltaTime
                            : body.airSlideVelocityX * deltaTime;
          input.facingX = input.dirX != 0.0f
                              ? (input.dirX > 0.0f ? 1.0f : -1.0f)
                              : (body.airSlideVelocityX > 0.0f ? 1.0f : -1.0f);
        } else if (body.sliding) {
          if (body.grounded || input.dirX == 0.0f) {
            moveX = body.slideDirectionX * HONEY_SLIDE_SPEED * deltaTime;
            input.facingX = body.slideDirectionX;
          } else {
            input.facingX = input.dirX > 0.0f ? 1.0f : -1.0f;
          }
        }
        bounds.x += moveX;

        bool bouncedOffWall = false;
        const auto bounceOffWall = [&]() {
          if (!body.sliding || moveX == 0.0f) return;
          body.slideDirectionX = moveX > 0.0f ? -1.0f : 1.0f;
          if (body.airSlideVelocityX != 0.0f) {
            body.airSlideVelocityX = body.slideDirectionX * HONEY_SLIDE_SPEED;
          }
          input.facingX = body.slideDirectionX;
          bouncedOffWall = true;
        };
        if (const Rectangle *hit = level.checkCollision(bounds)) {
          if (moveX > 0.0f) {
            bounds.x = hit->x - bounds.width;
            bounceOffWall();
          } else if (moveX < 0.0f) {
            bounds.x = hit->x + hit->width;
            bounceOffWall();
          }
        }

        if (bounds.x < 0) {
          bounds.x = 0;
          if (!bouncedOffWall && moveX < 0.0f) bounceOffWall();
        }
        if (bounds.x + bounds.width > screenWidth) {
          bounds.x = screenWidth - bounds.width;
          if (!bouncedOffWall && moveX > 0.0f) bounceOffWall();
        }

        if (input.jumpRequested && body.grounded) {
          if (body.sliding) {
            body.airSlideVelocityX = body.slideDirectionX * HONEY_SLIDE_SPEED;
          }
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

        if (body.grounded) {
          body.airSlideVelocityX = 0.0f;
        }
        startSliding();
      });
}
