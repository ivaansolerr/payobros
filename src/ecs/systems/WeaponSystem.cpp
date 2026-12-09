#include "WeaponSystem.hpp"
#include "core/MathUtils.hpp"
#include "core/PhysicsUnits.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/GunComponents.hpp"
#include "ecs/components/WeaponComponents.hpp"
#include <cmath>
#include <vector>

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

entt::entity WeaponSystem::Spawn(entt::registry &registry, b2World &world,
                                 Vector2 origin, Vector2 direction,
                                 const ProjectileConfig &config,
                                 ProjectileOwner owner) {
  const bool bouncing = config.behavior == ProjectileBehavior::Bouncing;

  b2BodyDef bodyDefinition;
  bodyDefinition.type = b2_dynamicBody;
  bodyDefinition.position = PhysicsUnits::ToMeters(origin);
  bodyDefinition.gravityScale =
      bouncing ? config.gravity / (PhysicsUnits::PIXELS_PER_METER * 9.8f) : 0.0f;
  bodyDefinition.bullet = true;
  bodyDefinition.fixedRotation = true;
  b2Body *body = world.CreateBody(&bodyDefinition);

  b2CircleShape shape;
  shape.m_radius = config.radius / PhysicsUnits::PIXELS_PER_METER;

  b2FixtureDef fixtureDefinition;
  fixtureDefinition.shape = &shape;
  fixtureDefinition.density = 1.0f;
  fixtureDefinition.friction = 0.0f;
  fixtureDefinition.restitution = bouncing ? config.bounceStrength : 0.0f;
  fixtureDefinition.filter.categoryBits = PhysicsUnits::PROJECTILE_CATEGORY;
  fixtureDefinition.filter.maskBits = bouncing ? PhysicsUnits::PLATFORM_CATEGORY : 0;
  body->CreateFixture(&fixtureDefinition);

  Vector2 dir = MathUtils::Normalize(direction);
  body->SetLinearVelocity(
      {dir.x * config.speed / PhysicsUnits::PIXELS_PER_METER,
       dir.y * config.speed / PhysicsUnits::PIXELS_PER_METER});

  entt::entity entity = registry.create();
  registry.emplace<ProjectileTag>(entity);
  registry.emplace<ProjectileData>(entity, ProjectileData{config, owner});
  registry.emplace<PhysicsBody>(entity, PhysicsBody{body, &world});
  registry.emplace<Bounds>(
      entity, Bounds{{origin.x - config.radius, origin.y - config.radius,
                      config.radius * 2.0f, config.radius * 2.0f}});
  return entity;
}

void WeaponSystem::Update(entt::registry &registry, float, const Level &level,
                          Rectangle cameraView) {
  std::vector<entt::entity> finished;

  registry.view<ProjectileData, PhysicsBody, Bounds>().each(
      [&](entt::entity entity, ProjectileData &data, PhysicsBody &physics, Bounds &bounds) {
        const ProjectileConfig &config = data.config;
        b2Body *body = physics.body;

        Vector2 position = PhysicsUnits::ToPixels(body->GetPosition());
        bounds.rect = {position.x - config.radius, position.y - config.radius,
                       config.radius * 2.0f, config.radius * 2.0f};

        if (config.behavior == ProjectileBehavior::Bouncing) {
          bool touchingPlatformNow = false;
          bool touchingGround = false;
          for (b2ContactEdge *edge = body->GetContactList(); edge != nullptr; edge = edge->next) {
            if (!edge->contact->IsTouching()) continue;

            b2Fixture *fixtureA = edge->contact->GetFixtureA();
            b2Fixture *fixtureB = edge->contact->GetFixtureB();
            const bool platformIsA = fixtureA->GetFilterData().categoryBits == PhysicsUnits::PLATFORM_CATEGORY;
            const bool platformIsB = fixtureB->GetFilterData().categoryBits == PhysicsUnits::PLATFORM_CATEGORY;
            if (!platformIsA && !platformIsB) continue;
            touchingPlatformNow = true;

            b2WorldManifold manifold;
            edge->contact->GetWorldManifold(&manifold);
            const float normalY = platformIsA ? manifold.normal.y : -manifold.normal.y;
            if (normalY < -0.7f) touchingGround = true;
          }

          if (touchingGround && config.minBounceSpeed > 0.0f) {
            b2Vec2 velocity = body->GetLinearVelocity();
            const float minUpSpeed = config.minBounceSpeed / PhysicsUnits::PIXELS_PER_METER;
            if (velocity.y > -minUpSpeed) {
              velocity.y = -minUpSpeed;
              body->SetLinearVelocity(velocity);
            }
          }

          if (touchingPlatformNow && !data.touchingPlatform) {
            ++data.bounceCount;
            if (config.maxBounces >= 0 && data.bounceCount > config.maxBounces) {
              finished.push_back(entity);
              return;
            }
          }
          data.touchingPlatform = touchingPlatformNow;
        } else if (level.checkCollision(bounds.rect)) {
          finished.push_back(entity);
          return;
        }

        const bool outOfMap = MathUtils::IsOutOfBounds(
            position, config.radius, static_cast<int>(level.getWidth()), GetScreenHeight());
        const bool outsideCamera =
            (bounds.rect.x + bounds.rect.width < cameraView.x) ||
            (bounds.rect.x > cameraView.x + cameraView.width) ||
            (bounds.rect.y + bounds.rect.height < cameraView.y) ||
            (bounds.rect.y > cameraView.y + cameraView.height);
        if (outOfMap || outsideCamera) finished.push_back(entity);
      });

  for (entt::entity entity : finished) {
    registry.destroy(entity);
  }
}

void WeaponSystem::Render(const entt::registry &registry) {
  registry.view<const ProjectileData, const PhysicsBody, const Bounds>().each(
      [](const ProjectileData &data, const PhysicsBody &physics, const Bounds &bounds) {
        const ProjectileConfig &config = data.config;
        Vector2 position = {bounds.rect.x + bounds.rect.width / 2.0f,
                            bounds.rect.y + bounds.rect.height / 2.0f};

        if (config.sprite != nullptr && config.sprite->id != 0) {
          float rotationDegrees = 0.0f;
          if (config.rotateWithVelocity) {
            const b2Vec2 velocity = physics.body->GetLinearVelocity();
            if (velocity.LengthSquared() > 0.0001f) {
              rotationDegrees = atan2f(velocity.y, velocity.x) * RAD2DEG;
            }
          }
          const float size = config.spriteSize;
          DrawTexturePro(*config.sprite,
                         {0.0f, 0.0f, static_cast<float>(config.sprite->width),
                          static_cast<float>(config.sprite->height)},
                         {position.x, position.y, size, size},
                         {size * 0.5f, size * 0.5f}, rotationDegrees, WHITE);
          return;
        }

        DrawCircleV(position, config.radius, config.color);
        DrawCircleLines(static_cast<int>(position.x), static_cast<int>(position.y),
                        config.radius, BLACK);
      });
}

void WeaponSystem::RenderPickups(const entt::registry &registry, const Level &level) {
  registry.view<const Bounds, const AmmoPickup>().each(
      [&](const Bounds &bounds, const AmmoPickup &pickup) {
        level.renderAmmoBox(bounds.rect, pickup.type, pickup.gid);
      });
}

void WeaponSystem::UpdateMelee(entt::registry &registry, entt::entity knife, float deltaTime,
                               Rectangle ownerBounds, float ownerFacingX) {
  if (!registry.valid(knife) || !registry.all_of<Bounds, MeleeAttack>(knife)) return;
  {
    Bounds &bounds = registry.get<Bounds>(knife);
    MeleeAttack &melee = registry.get<MeleeAttack>(knife);
    if (melee.cooldownTimer > 0.0f) melee.cooldownTimer -= deltaTime;
    if (melee.attackTimer > 0.0f) melee.attackTimer -= deltaTime;

    if (melee.attackRequested && melee.cooldownTimer <= 0.0f) {
      melee.attackTimer = melee.duration;
      melee.cooldownTimer = melee.cooldown;
    }
    melee.attackRequested = false;

    melee.facingX = ownerFacingX >= 0.0f ? 1.0f : -1.0f;

    const float x = melee.facingX > 0.0f ? ownerBounds.x + ownerBounds.width
                                          : ownerBounds.x - melee.range;
    const float y = ownerBounds.y + (ownerBounds.height - melee.height) / 2.0f;
    bounds.rect = {x, y, melee.range, melee.height};
  }
}

void WeaponSystem::RenderMelee(const entt::registry &registry) {
  registry.view<const Bounds, const MeleeAttack>().each(
      [](const Bounds &bounds, const MeleeAttack &melee) {
        if (melee.attackTimer <= 0.0f) return;

        const Rectangle &hitbox = bounds.rect;
        const float progress = 1.0f - melee.attackTimer / melee.duration;

        Vector2 center;
        center.y = hitbox.y + hitbox.height / 2.0f;
        center.x = melee.facingX > 0.0f ? hitbox.x : hitbox.x + hitbox.width;

        // La estela sale con el tajo del cuchillo, no mientras lo alza (primer tercio)
        if (progress < 0.33f) return;
        const float slash = (progress - 0.33f) / 0.67f;
        float sweep = slash * 1.5f;
        if (sweep > 1.0f) sweep = 1.0f;
        const float arcSize = 120.0f * sweep;

        float startAngle;
        float endAngle;
        if (melee.facingX > 0.0f) {
          startAngle = -60.0f;
          endAngle = startAngle + arcSize;
        } else {
          endAngle = 240.0f;
          startAngle = endAngle - arcSize;
        }

        const float alpha = 0.6f * (1.0f - slash);
        DrawRing(center, melee.range * 0.55f, melee.range, startAngle, endAngle, 16,
                 Fade(WHITE, alpha));
      });
}

namespace {
// Pasa del cargador extra al puesto solo las balas gastadas
void finishReload(Gun &gun) {
  const int missing = gun.config.magazineCapacity - gun.ammo;
  const int moved = missing < gun.reserve ? missing : gun.reserve;
  gun.ammo += moved;
  gun.reserve -= moved;
}
}  // namespace

entt::entity WeaponSystem::CreateGun(entt::registry &registry, const WeaponConfig &config) {
  entt::entity gun = registry.create();
  Gun &data = registry.emplace<Gun>(gun);
  data.config = config;
  // Empieza con el cargador lleno y un cargador extra lleno
  data.ammo = config.magazineCapacity;
  data.reserve = config.magazineCapacity;
  return gun;
}

bool WeaponSystem::Shoot(entt::registry &registry, entt::entity gun, b2World &world,
                         Vector2 origin, Vector2 direction) {
  Gun &data = registry.get<Gun>(gun);
  if (data.ammo <= 0 || data.reloadRemaining > 0.0f) {
    return false;
  }

  Spawn(registry, world, origin, direction, data.config.projectile, data.config.owner);
  --data.ammo;
  return true;
}

void WeaponSystem::TryFire(entt::registry &registry, entt::entity gun, b2World &world,
                           Vector2 origin, Vector2 direction, bool trigger) {
  Gun &data = registry.get<Gun>(gun);
  if (trigger && data.reloadRemaining <= 0.0f && data.cooldownRemaining <= 0.0f &&
      Shoot(registry, gun, world, origin, direction)) {
    registry.get<Gun>(gun).cooldownRemaining = data.config.fireCooldown;
  }
}

void WeaponSystem::Reload(entt::registry &registry, entt::entity gun) {
  Gun &data = registry.get<Gun>(gun);
  // No recarga si no ha gastado balas, si ya está recargando o si el extra está vacío
  if (data.ammo >= data.config.magazineCapacity || data.reloadRemaining > 0.0f ||
      data.reserve <= 0) {
    return;
  }

  if (data.config.reloadDuration <= 0.0f) {
    finishReload(data);
    return;
  }

  data.reloadRemaining = data.config.reloadDuration;
}

bool WeaponSystem::CanRefill(const entt::registry &registry, entt::entity gun) {
  const Gun &data = registry.get<Gun>(gun);
  return data.reserve < data.config.magazineCapacity;
}

void WeaponSystem::Refill(entt::registry &registry, entt::entity gun) {
  // Una caja llena el cargador extra
  Gun &data = registry.get<Gun>(gun);
  data.reserve = data.config.magazineCapacity;
}

void WeaponSystem::UpdateGuns(entt::registry &registry, float deltaTime) {
  registry.view<Gun>().each([&](Gun &gun) {
    gun.cooldownRemaining -= deltaTime;

    if (gun.reloadRemaining > 0.0f) {
      gun.reloadRemaining -= deltaTime;
      if (gun.reloadRemaining <= 0.0f) {
        gun.reloadRemaining = 0.0f;
        finishReload(gun);
      }
    }
  });
}

float WeaponSystem::KnifeSwingDegrees(const entt::registry &registry, entt::entity knife)
{
  // En reposo el cuchillo va algo levantado. Al atacar: lo alza, da el tajo hacia
  // abajo y vuelve despacio. Se mide desde el inicio del ataque con el enfriamiento.
  constexpr float REST = -25.0f;
  constexpr float RAISED = -80.0f;
  constexpr float SLASHED = 65.0f;
  constexpr float WIND_UP = 0.05f;   // segundos alzando
  constexpr float SLASH = 0.10f;     // segundos del tajo
  constexpr float RECOVER = 0.20f;   // segundos volviendo a reposo

  float angle = REST;
  if (!registry.valid(knife) || !registry.all_of<MeleeAttack>(knife)) return angle;
  {
    const MeleeAttack &melee = registry.get<MeleeAttack>(knife);
    if (melee.cooldownTimer <= 0.0f) return angle;
    const float elapsed = melee.cooldown - melee.cooldownTimer;
    const auto easeOut = [](float t) { return 1.0f - (1.0f - t) * (1.0f - t); };
    if (elapsed < WIND_UP) {
      angle = REST + (RAISED - REST) * easeOut(elapsed / WIND_UP);
    } else if (elapsed < WIND_UP + SLASH) {
      const float t = (elapsed - WIND_UP) / SLASH;
      angle = RAISED + (SLASHED - RAISED) * t * t;   // acelera hacia abajo
    } else if (elapsed < WIND_UP + SLASH + RECOVER) {
      const float t = (elapsed - WIND_UP - SLASH) / RECOVER;
      angle = SLASHED + (REST - SLASHED) * easeOut(t);
    }
  }
  return angle;
}
