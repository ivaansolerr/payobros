#include "core/AssetManager.hpp"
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

  // El sprite se anima solo si el enemigo se mueve en este fotograma
  registry.view<EnemySprite>().each([](EnemySprite &sprite) { sprite.moving = false; });

  // Patrulla: todo lo que tenga Bounds + Patrol
  registry.view<Bounds, Patrol>().each([&](entt::entity entity, Bounds &bounds, Patrol &patrol) {
    float moveX = patrol.direction * patrol.speed * deltaTime;
    EnemySprite *sprite = registry.try_get<EnemySprite>(entity);
    if (tryWalk(bounds.rect, moveX, level)) {
      if (sprite != nullptr) {
        sprite->moving = true;
        sprite->walkTimer += deltaTime;
      }
    } else {
      patrol.direction = -patrol.direction;   // pared o borde: media vuelta
    }
    if (sprite != nullptr) sprite->facingX = patrol.direction;
  });

  // Persecución: todo lo que tenga Bounds + Chase
  registry.view<Bounds, Chase>().each([&](entt::entity entity, Bounds &bounds, Chase &chase) {
    Vector2 center = centerOf(bounds.rect);
    Vector2 target = {0.0f, 0.0f};
    if (!nearestTarget(targets, center, target)) return;

    float dx = target.x - center.x;
    float dy = target.y - center.y;
    if (std::sqrt(dx * dx + dy * dy) > chase.detectionRadius) return;

    float moveX = 0.0f;
    if (dx > 0.0f) moveX = chase.speed * deltaTime;
    else if (dx < 0.0f) moveX = -chase.speed * deltaTime;

    EnemySprite *sprite = registry.try_get<EnemySprite>(entity);
    if (sprite != nullptr && dx != 0.0f) sprite->facingX = dx > 0.0f ? 1.0f : -1.0f;

    if (moveX != 0.0f && tryWalk(bounds.rect, moveX, level) && sprite != nullptr) {
      sprite->moving = true;
      sprite->walkTimer += deltaTime;
    }
  });

  registry.view<Bounds, Shooter>().each([&](entt::entity entity, Bounds &bounds, Shooter &shooter) {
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

    // Al disparar mira hacia el objetivo
    if (EnemySprite *sprite = registry.try_get<EnemySprite>(entity); sprite != nullptr && dx != 0.0f) {
      sprite->facingX = dx > 0.0f ? 1.0f : -1.0f;
    }
  });

  return shots;
}

static void loadFrames(Texture2D *textures, const char *const *files, int count, const char *name) {
  for (int i = 0; i < count; ++i) {
    if (textures[i].id != 0) continue;
    const char *path = TextFormat("src/assets/enemies/%s_%s.png", name, files[i]);
    textures[i] = AssetManager::instance().texture(path);
    if (textures[i].id == 0) {
      TraceLog(LOG_ERROR, "ENEMY: no se pudo cargar %s", path);
    } else {
      GenTextureMipmaps(&textures[i]);
      SetTextureFilter(textures[i], TEXTURE_FILTER_TRILINEAR);
    }
  }
}

static void unloadFrames(Texture2D *textures, int count) {
  for (int i = 0; i < count; ++i) {
    if (textures[i].id != 0) {
      AssetManager::release(textures[i]);
      textures[i] = {};
    }
  }
}

void EnemySystem::LoadTextures() {
  const char *meatball[MEATBALL_FRAMES] = {"idle", "walk1", "walk2"};
  const char *ribs[RIBS_PARTS] = {"body", "leg_a", "leg_b"};
  loadFrames(meatballTextures, meatball, MEATBALL_FRAMES, "meatball");
  loadFrames(ribsTextures, ribs, RIBS_PARTS, "ribs");
}

void EnemySystem::UnloadTextures() {
  unloadFrames(meatballTextures, MEATBALL_FRAMES);
  unloadFrames(ribsTextures, RIBS_PARTS);
}

// Costillar: el cuerpo es un sprite rígido y las dos patas giran por código, así el paso se nota.
// Medidas en píxeles del sprite original (334 x 255): el cuerpo llega hasta la fila 192 y las patas
// empiezan 28 filas por encima, tapadas por los huesos.
void EnemySystem::RenderRibs(const Bounds &bounds, const EnemySprite &sprite) const {
  constexpr float SPRITE_W = 334.0f;
  constexpr float LEG_TOP = 164.0f;           // fila donde empieza la textura de la pata
  constexpr float LEG_X[2] = {80.0f, 184.0f}; // columna de cada pata
  constexpr float STEP_TIME = 0.5f;           // segundos por zancada completa
  constexpr float MAX_SWING = 26.0f;          // grados que gira cada pata hacia delante y atrás

  const float scale = (bounds.rect.width + 8.0f) / SPRITE_W;
  const float dir = sprite.facingX > 0.0f ? 1.0f : -1.0f;
  const float centerX = bounds.rect.x + bounds.rect.width / 2.0f;
  const float bottom = bounds.rect.y + bounds.rect.height;
  const float topY = bottom - 255.0f * scale;

  const float phase = sprite.moving ? sprite.walkTimer * 2.0f * PI / STEP_TIME : 0.0f;
  const float bob = sprite.moving ? -std::fabs(std::sin(phase)) * 1.5f : 0.0f;

  // Las patas van detrás del cuerpo; la segunda va en contrafase
  for (int i = 0; i < 2; ++i) {
    const Texture2D &leg = ribsTextures[1 + i];
    if (leg.id == 0) continue;
    const float legPhase = phase + (i == 0 ? 0.0f : PI);
    const float swing = sprite.moving ? std::sin(legPhase) : 0.0f;
    const float lift = sprite.moving ? std::max(0.0f, std::cos(legPhase)) * 4.0f : 0.0f;
    const float w = leg.width * scale;
    const float h = leg.height * scale;
    // Pivote en la parte alta de la pata, centrado en ella
    const float pivotXRaw = LEG_X[i] + leg.width / 2.0f;
    const float pivotX = centerX + dir * (pivotXRaw - SPRITE_W / 2.0f) * scale;
    const float pivotY = topY + LEG_TOP * scale + bob - lift;
    const Rectangle source = {0.0f, 0.0f, dir > 0.0f ? static_cast<float>(leg.width)
                                                      : -static_cast<float>(leg.width),
                              static_cast<float>(leg.height)};
    DrawTexturePro(leg, source, {pivotX, pivotY, w, h}, {w / 2.0f, 0.0f},
                   -dir * swing * MAX_SWING, WHITE);
  }

  const Texture2D &body = ribsTextures[0];
  const float bodyW = body.width * scale;
  const Rectangle source = {0.0f, 0.0f, dir > 0.0f ? static_cast<float>(body.width)
                                                    : -static_cast<float>(body.width),
                            static_cast<float>(body.height)};
  DrawTexturePro(body, source, {centerX - bodyW / 2.0f, topY + bob, bodyW, body.height * scale},
                 {0.0f, 0.0f}, 0.0f, WHITE);
}

void EnemySystem::Render(const entt::registry &registry) {
  registry.view<const Bounds, const EnemyKind>().each(
      [&](entt::entity entity, const Bounds &bounds, const EnemyKind &kind) {
        const EnemySprite *sprite = registry.try_get<EnemySprite>(entity);
        if (kind.type == EnemyType::Melee && sprite != nullptr && ribsTextures[0].id != 0) {
          RenderRibs(bounds, *sprite);
          return;
        }
        const Texture2D *frames = meatballTextures;
        if (sprite != nullptr && frames[0].id != 0) {
          // Idle parado; andando alterna walk1 y walk2 cada 0,18 s
          int frame = 0;
          if (sprite->moving) frame = 1 + (static_cast<int>(sprite->walkTimer / 0.18f) % 2);
          const Texture2D &texture = frames[frame];

          // El sprite (más alto que la hitbox por el casco) se apoya en la base de la hitbox
          const float drawHeight = 46.0f;
          const float drawWidth = drawHeight * texture.width / texture.height;
          const Rectangle dest = {bounds.rect.x + (bounds.rect.width - drawWidth) / 2.0f,
                                  bounds.rect.y + bounds.rect.height - drawHeight,
                                  drawWidth, drawHeight};
          // Los sprites miran a la derecha: ancho negativo para reflejarlos
          const Rectangle source = {0.0f, 0.0f,
                                    sprite->facingX > 0.0f ? static_cast<float>(texture.width)
                                                           : -static_cast<float>(texture.width),
                                    static_cast<float>(texture.height)};
          DrawTexturePro(texture, source, dest, {0.0f, 0.0f}, 0.0f, WHITE);
          return;
        }

        Color color = (kind.type == EnemyType::Melee) ? BLACK : DARKPURPLE;
        DrawRectangleRec(bounds.rect, color);
      });
}
