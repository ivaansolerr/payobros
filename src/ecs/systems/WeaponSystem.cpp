#include "WeaponSystem.hpp"
#include "core/MathUtils.hpp"
#include "core/PhysicsUnits.hpp"
#include "ecs/components/Components.hpp"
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

void WeaponSystem::Update(entt::registry &, float) {}
