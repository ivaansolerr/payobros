#include "Projectile.hpp"
#include "core/MathUtils.hpp"
#include "core/PhysicsUnits.hpp"

using namespace std;

Projectile::Projectile(b2World &world, Vector2 startPos, Vector2 direction, ProjectileConfig config){
  this->position = startPos;
  this->config = config;
  this->world = &world;

  b2BodyDef bodyDefinition;
  bodyDefinition.type = b2_dynamicBody;
  bodyDefinition.position = PhysicsUnits::ToMeters(startPos);
  bodyDefinition.gravityScale =
      config.behavior == ProjectileBehavior::Bouncing
          ? config.gravity / (PhysicsUnits::PIXELS_PER_METER * 9.8f)
          : 0.0f;
  bodyDefinition.bullet = true;
  bodyDefinition.fixedRotation = true;
  body = world.CreateBody(&bodyDefinition);

  b2CircleShape shape;
  shape.m_radius = config.radius / PhysicsUnits::PIXELS_PER_METER;

  b2FixtureDef fixtureDefinition;
  fixtureDefinition.shape = &shape;
  fixtureDefinition.density = 1.0f;
  fixtureDefinition.friction = 0.0f;
  fixtureDefinition.restitution =
      config.behavior == ProjectileBehavior::Bouncing ? config.bounceStrength
                                                      : 0.0f;
  b2Filter filter = fixtureDefinition.filter;
  filter.categoryBits = PhysicsUnits::PROJECTILE_CATEGORY;
  filter.maskBits = config.behavior == ProjectileBehavior::Bouncing
                        ? PhysicsUnits::PLATFORM_CATEGORY
                        : 0;
  fixtureDefinition.filter = filter;
  body->CreateFixture(&fixtureDefinition);

  Vector2 normalizedDirection = MathUtils::Normalize(direction);
  body->SetLinearVelocity(
      {normalizedDirection.x * config.speed / PhysicsUnits::PIXELS_PER_METER,
       normalizedDirection.y * config.speed / PhysicsUnits::PIXELS_PER_METER});
}

Projectile::~Projectile() { deactivate(); }

void Projectile::update(float deltaTime, int mapWidth) {
  if (!active || body == nullptr) {
    return;
  }

  position = PhysicsUnits::ToPixels(body->GetPosition());

  if (config.behavior == ProjectileBehavior::Bouncing) {
    bool touchingPlatformNow = false;
    bool touchingGround = false;
    for (b2ContactEdge *edge = body->GetContactList(); edge != nullptr;
         edge = edge->next) {
      if (!edge->contact->IsTouching()) {
        continue;
      }

      b2Fixture *fixtureA = edge->contact->GetFixtureA();
      b2Fixture *fixtureB = edge->contact->GetFixtureB();
      const bool platformIsA = fixtureA->GetFilterData().categoryBits ==
                               PhysicsUnits::PLATFORM_CATEGORY;
      const bool platformIsB = fixtureB->GetFilterData().categoryBits ==
                               PhysicsUnits::PLATFORM_CATEGORY;
      if (!platformIsA && !platformIsB) {
        continue;
      }
      touchingPlatformNow = true;

      // La normal del manifold va de A a B. La orientamos de la plataforma
      // a la bala: si apunta hacia arriba (y negativa), es suelo.
      b2WorldManifold manifold;
      edge->contact->GetWorldManifold(&manifold);
      const float normalY =
          platformIsA ? manifold.normal.y : -manifold.normal.y;
      if (normalY < -0.7f) {
        touchingGround = true;
      }
    }

    if (touchingGround && config.minBounceSpeed > 0.0f) {
      b2Vec2 velocity = body->GetLinearVelocity();
      const float minUpSpeed =
          config.minBounceSpeed / PhysicsUnits::PIXELS_PER_METER;
      if (velocity.y > -minUpSpeed) {
        velocity.y = -minUpSpeed;
        body->SetLinearVelocity(velocity);
      }
    }

    if (touchingPlatformNow && !touchingPlatform) {
      ++bounceCount;
      if (config.maxBounces >= 0 && bounceCount > config.maxBounces) {
        deactivate();
        return;
      }
    }
    touchingPlatform = touchingPlatformNow;
  }

  if (MathUtils::IsOutOfBounds(position, config.radius, mapWidth,
                               GetScreenHeight())) {
    deactivate();
  }
}

void Projectile::render() const {
  if (!active) {
    return;
  }

  if (config.sprite != nullptr && config.sprite->id != 0) {
    float rotationDegrees = 0.0f;
    if (config.rotateWithVelocity && body != nullptr) {
      const b2Vec2 velocity = body->GetLinearVelocity();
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
}

bool Projectile::checkCollision(Rectangle rec) const {
  if (!active) {
    return false;
  }

  return CheckCollisionCircleRec(position, config.radius, rec);
}

void Projectile::deactivate() {
  if (body != nullptr && world != nullptr) {
    world->DestroyBody(body);
    body = nullptr;
  }
  active = false;
}
