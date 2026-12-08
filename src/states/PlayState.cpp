#include "PlayState.hpp"
#include "VictoryState.hpp"
#include "PauseState.hpp"
#include "GameOverState.hpp"
#include "core/StateMachine.hpp"
#include "core/GameProgress.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/EnemyComponents.hpp"
#include "ecs/components/WeaponComponents.hpp"
#include <algorithm>
#include <cmath>

#define screenWidth GetScreenWidth()
#define screenHeight GetScreenHeight()


bool PlayState::isAlive(entt::entity player) const {
  return registry.get<PlayerStatus>(player).alive;
}

Rectangle PlayState::boundsOf(entt::entity player) const {
  return registry.get<Bounds>(player).rect;
}

Vector2 PlayState::centerOf(entt::entity player) const {
  const Rectangle b = boundsOf(player);
  return {b.x + b.width / 2.0f, b.y + b.height / 2.0f};
}

PlayState::PlayState(int numPlayers, int level)
    : physicsWorld({0.0f, 9.8f}), numPlayers(numPlayers), currentLevel(level) {
  WeaponSystem::ConnectCleanup(registry);
  PlayerRenderSystem::ConnectCleanup(registry);
}

PlayState::~PlayState()
{
  registry.clear();
  level.unload();
  if (background.id != 0) {
    UnloadTexture(background);
  }
  unloadUtensils();
  for (WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.visual.texture.id != 0) {
      UnloadTexture(entry.visual.texture);
    }
  }
  enemySystem.UnloadTextures();
  for (Texture2D* bullet : {&oliveBulletTexture, &peaBulletTexture}) {
    if (bullet->id != 0) {
      UnloadTexture(*bullet);
      *bullet = {};
    }
  }
}

WeaponVisualConfig* PlayState::getWeaponVisual(WeaponType type)
{
  for (WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.type == type) {
      return &entry.visual;
    }
  }
  return nullptr;
}

void PlayState::loadUtensils()
{
  // El id de la cuerda elige el utensilio: 1 espátula, 2 cucharón, 3 espumadera, 4 cortapizzas
  static const char* names[UTENSIL_COUNT] = {
      "espatula", "cucharon", "espumadera", "cortapizzas"};
  for (int i = 0; i < UTENSIL_COUNT; i++) {
    UtensilSprite& u = utensils[i];
    if (u.hook.id != 0) continue;  // ya cargado
    u.hook = LoadTexture(TextFormat("src/assets/utensils/%s_hook.png", names[i]));
    u.handle = LoadTexture(TextFormat("src/assets/utensils/%s_handle.png", names[i]));
    u.head = LoadTexture(TextFormat("src/assets/utensils/%s_head.png", names[i]));
  }
}

void PlayState::unloadUtensils()
{
  for (UtensilSprite& u : utensils) {
    if (u.hook.id != 0) UnloadTexture(u.hook);
    if (u.handle.id != 0) UnloadTexture(u.handle);
    if (u.head.id != 0) UnloadTexture(u.head);
    u = {};
  }
}

void PlayState::drawRope(const Rope& rope) const
{
  const int index = ((rope.id - 1) % UTENSIL_COUNT + UTENSIL_COUNT) % UTENSIL_COUNT;
  const UtensilSprite& u = utensils[index];
  if (u.hook.id == 0 || u.handle.id == 0 || u.head.id == 0) {
    // Sin texturas: la cuerda de siempre
    DrawLineEx(rope.topPoint, rope.bottomPoint, 5.0f, BROWN);
    DrawCircleV(rope.topPoint, 4.0f, DARKBROWN);
    DrawCircleV(rope.bottomPoint, 4.0f, DARKBROWN);
    return;
  }

  // Las tres piezas comparten ancho y están centradas en el eje del mango
  const float x = rope.topPoint.x;
  const float top = rope.topPoint.y;
  const float bottom = rope.bottomPoint.y;
  const float headY = std::max(top, bottom - u.head.height);

  // Mango: se repite la tira desde debajo del gancho hasta la cabeza
  float y = top + u.hook.height;
  while (y < headY) {
    const float h = std::min(static_cast<float>(u.handle.height), headY - y);
    DrawTextureRec(u.handle, {0.0f, 0.0f, static_cast<float>(u.handle.width), h},
                   {x - u.handle.width / 2.0f, y}, WHITE);
    y += h;
  }
  DrawTextureV(u.head, {x - u.head.width / 2.0f, headY}, WHITE);

  // Barra de la pared de la que cuelga el gancho (con dos soportes)
  const float barHalf = 26.0f;
  const float barY = top + 2.0f;
  DrawRectangleRounded({x - barHalf, barY - 3.0f, barHalf * 2.0f, 6.0f}, 1.0f, 4,
                       Color{170, 174, 180, 255});
  DrawRectangle(static_cast<int>(x - barHalf + 2), static_cast<int>(barY - 2),
                static_cast<int>(barHalf * 2 - 4), 2, Color{225, 228, 232, 255});
  DrawRectangleRounded({x - barHalf - 3.0f, barY - 6.0f, 6.0f, 12.0f}, 0.5f, 4,
                       Color{110, 114, 120, 255});
  DrawRectangleRounded({x + barHalf - 3.0f, barY - 6.0f, 6.0f, 12.0f}, 0.5f, 4,
                       Color{110, 114, 120, 255});
  DrawTextureV(u.hook, {x - u.hook.width / 2.0f, top}, WHITE);
}

float PlayState::knifeSwingDegrees() const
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
  registry.view<const MeleeAttack>().each([&](const MeleeAttack &melee) {
    if (melee.cooldownTimer <= 0.0f) return;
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
  });
  return angle;
}

const WeaponVisualConfig* PlayState::getWeaponVisual(WeaponType type) const
{
  for (const WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.type == type) {
      return &entry.visual;
    }
  }
  return nullptr;
}

void PlayState::init() {

  registry.clear();
  weapon1.clear();
  weapon2.clear();
  enemyWeapon.clear();
  level.clearPhysicsBodies(physicsWorld);
  physicsAccumulator = 0.0f;
  std::string tmxPath = "src/assets/fondo.tmx";
  if (currentLevel == 2) {
    tmxPath = "src/assets/nivel2.tmx";
  } else if (currentLevel == 3) {
    tmxPath = "src/assets/nivel3.tmx";
  }
  level.load(tmxPath, currentLevel);
  level.createPhysicsBodies(physicsWorld);
  if (background.id == 0) {
    // Nivel 1 = mundo 1 (pared de cocina); el resto aún usa el fondo antiguo
    background = LoadTexture(currentLevel == 1
                                 ? "src/assets/backgrounds/bg_mundo1.png"
                                 : "src/assets/backgrounds/bg_kitchen.png");
  }
  // La pared del mundo 1 es el propio nivel: se mueve igual que las tiles
  backgroundParallax = currentLevel == 1 ? 1.0f : 0.3f;
  loadUtensils();
  for (WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.visual.texture.id == 0) {
      entry.visual.texture = LoadTexture(entry.visual.texturePath);
      if (entry.visual.texture.id == 0) {
        TraceLog(LOG_ERROR, "WEAPON: no se pudo cargar %s",
                 entry.visual.texturePath);
      }
    }
  }

  enemySystem.LoadTextures();

  // Sprites de las balas: se cargan una vez y las configs guardan un puntero
  const struct { Texture2D* texture; const char* path; } bulletSprites[] = {
      {&oliveBulletTexture, "src/assets/weapons/olive_bullet.png"},
      {&peaBulletTexture, "src/assets/weapons/pea_bullet.png"}};
  for (const auto& bullet : bulletSprites) {
    if (bullet.texture->id == 0) {
      *bullet.texture = LoadTexture(bullet.path);
      if (bullet.texture->id == 0) {
        TraceLog(LOG_ERROR, "WEAPON: no se pudo cargar %s", bullet.path);
      } else {
        SetTextureFilter(*bullet.texture, TEXTURE_FILTER_BILINEAR);
      }
    }
  }

  SpawnPoint ps = level.getPlayerSpawn();

  // player 1 rojo
  PlayerKeys keys1 = {KEY_A, KEY_D, KEY_SPACE, -1, KEY_W, KEY_S};
  player1 = PlayerSystem::Create(registry, ps.x, ps.y, ps.width, ps.height, keys1, RED);

  // player 2 azul
  player2 = entt::null;
  if (numPlayers >= 2) {
    PlayerKeys keys2 = {KEY_LEFT, KEY_RIGHT, KEY_UP, -1, KEY_UP, KEY_DOWN};
    player2 = PlayerSystem::Create(registry, ps.x + 45.0f, ps.y, ps.width, ps.height, keys2, BLUE);
  }

  auto addRope = [&](int id, Vector2 top, Vector2 bottom) {
    registry.emplace<Rope>(registry.create(), Rope(id, top, bottom));
  };

  // Cuerdas según el nivel
  if (currentLevel == 2) {
    addRope(1, {368.0f, 180.0f}, {368.0f, 440.0f});
    addRope(2, {976.0f, 180.0f}, {976.0f, 440.0f});
    addRope(3, {1904.0f, 180.0f}, {1904.0f, 440.0f});
  } else if (currentLevel == 3) {
    addRope(1, {368.0f, 180.0f}, {368.0f, 440.0f});
    addRope(2, {1232.0f, 180.0f}, {1232.0f, 440.0f});
    addRope(3, {1920.0f, 160.0f}, {1920.0f, 440.0f});
    addRope(4, {2224.0f, 180.0f}, {2224.0f, 440.0f});
  } else {
    // Mundo 1: utensilios colgados de barras de la pared (ver world1_map.py).
    // Sobre las encimeras el extremo inferior queda en y <= 230 para no
    // engancharse al pasar andando (el centro del jugador va por y = 256).
    addRope(1, {1104.0f, 96.0f}, {1104.0f, 260.0f});  // hueco 32-36
    addRope(2, {1296.0f, 96.0f}, {1296.0f, 230.0f});  // sube a la tabla
    addRope(3, {2000.0f, 64.0f}, {2000.0f, 230.0f});  // sube a la nevera
    addRope(4, {2832.0f, 64.0f}, {2832.0f, 230.0f});  // tabla alta
  }

  enemiesSpawned = 0;
  for (const SpawnPoint& sp : level.getEnemySpawns()) {
    auto entity = registry.create();
    ++enemiesSpawned;
    registry.emplace<EnemyTag>(entity);
    Rectangle enemyRect = {sp.x, sp.y, sp.width, sp.height};
    if (sp.type == EnemyType::Melee) {
      // El costillar mide 64x48, apoyado donde estaba el spawn
      enemyRect = {sp.x, sp.y + sp.height - 48.0f, 64.0f, 48.0f};
    }
    registry.emplace<Bounds>(entity, Bounds{enemyRect});
    registry.emplace<EnemyKind>(entity, EnemyKind{sp.type});

    if (sp.type == EnemyType::Melee) {
      registry.emplace<Patrol>(entity, Patrol{-1.0f, 150.0f});
      registry.emplace<EnemySprite>(entity);   // costillar enfadado animado
    } else {
      registry.emplace<Chase>(entity, Chase{100.0f, 200.0f});
      registry.emplace<Shooter>(entity, Shooter{2.0f, 2.0f, 350.0f});
      registry.emplace<EnemySprite>(entity);   // albóndiga soldado animada
    }
  }

  for (const AmmoBox &box : level.getAmmoBoxes()) {
    auto entity = registry.create();
    registry.emplace<Bounds>(entity, Bounds{box.bounds});
    registry.emplace<AmmoPickup>(entity, AmmoPickup{box.type, box.gid});
  }

  auto knifeEntity = registry.create();
  registry.emplace<Bounds>(knifeEntity);
  registry.emplace<MeleeAttack>(knifeEntity);

  straightWeaponConfig = {};
  straightWeaponConfig.magazineCapacity = 20;
  straightWeaponConfig.projectile.sprite = &oliveBulletTexture;
  straightWeaponConfig.projectile.rotateWithVelocity = true;  // el pimiento va delante
  bouncingWeaponConfig = {};
  bouncingWeaponConfig.magazineCapacity = 10;
  bouncingWeaponConfig.projectile.behavior = ProjectileBehavior::Bouncing;
  bouncingWeaponConfig.projectile.speed = 450.0f;
  bouncingWeaponConfig.projectile.gravity = 900.0f;
  bouncingWeaponConfig.projectile.bounceStrength = 0.72f;
  bouncingWeaponConfig.projectile.maxBounces = 6;
  bouncingWeaponConfig.projectile.minBounceSpeed = 300.0f;
  bouncingWeaponConfig.projectile.color = ORANGE;
  bouncingWeaponConfig.projectile.sprite = &peaBulletTexture;
  bouncingWeaponConfig.fireCooldown = 0.2f;

  WeaponConfig enemyWeaponConfig = {};
  enemyWeaponConfig.projectile.behavior = ProjectileBehavior::Straight;
  enemyWeaponConfig.projectile.speed = 350.0f;
  enemyWeaponConfig.projectile.radius = 4.0f;
  enemyWeaponConfig.projectile.color = Color{140, 12, 36, 255};   // granate fuerte
  enemyWeaponConfig.owner = ProjectileOwner::Enemy;
  enemyWeaponConfig.magazineCapacity = 100000;
  enemyWeapon.setConfig(enemyWeaponConfig);

  currentWeapon = WeaponType::Straight;
  weapon1.setConfig(straightWeaponConfig);
  weapon2.setConfig(bouncingWeaponConfig);
  selectedWeapon = &weapon1;
  gameOver = false;

  camera.target = {boundsOf(player1).x, 0.0f};
  camera.rotation = 0.0f;
  lastScreenWidth = 0;  // fuerza a calcular zoom y offset para el tamaño actual
  updateViewportIfNeeded();
}

// Ajusta la cámara al tamaño de la ventana. Solo trabaja cuando ese tamaño
// cambia; el resto de frames es una comparación de dos enteros.
// Se llama también desde render() para que la partida congelada detrás de
// la pausa o del Game Over se reajuste (update() no se ejecuta ahí).
void PlayState::updateViewportIfNeeded() {
  const int width = GetScreenWidth();
  const int height = GetScreenHeight();

  // Ventana minimizada: no hay nada que ajustar (y evitamos dividir por 0)
  if (width <= 0 || height <= 0) {
    return;
  }
  if (width == lastScreenWidth && height == lastScreenHeight) {
    return;
  }
  lastScreenWidth = width;
  lastScreenHeight = height;

  const float mapHeight = level.getHeight();
  const float scaleY = height / (mapHeight > 0.0f ? mapHeight : 640.0f);
  camera.zoom = scaleY * baseZoomMultiplier;
  camera.offset = {width / 2.0f, 0.0f};  // el objetivo queda centrado en horizontal
  clampCamera();
}

// Evita que la vista se salga de los bordes del mapa
void PlayState::clampCamera() {
  const float mapWidth = level.getWidth();
  const float visibleWidth = lastScreenWidth / camera.zoom;

  if (mapWidth > visibleWidth) {
    camera.target.x = std::clamp(camera.target.x, visibleWidth / 2.0f,
                                 mapWidth - visibleWidth / 2.0f);
  } else {
    camera.target.x = mapWidth / 2.0f;
  }
}

void PlayState::handleInput() {
  if (IsKeyPressed(KEY_ESCAPE)) {
    if (stateMachine) {
      stateMachine->addState(std::make_unique<PauseState>(), false);
      return;
    }
  }

  if (IsKeyPressed(KEY_M)) {
    if (stateMachine) {
      level.unload();
      stateMachine->removeState(false);
      return;
    }
  }

  if (!gameOver) {
    if (IsKeyPressed(KEY_ONE)) {
      currentWeapon = WeaponType::Straight;
      selectedWeapon = &weapon1;
    } else if (IsKeyPressed(KEY_TWO)) {
      currentWeapon = WeaponType::Bouncing;
      selectedWeapon = &weapon2;
    } else if (IsKeyPressed(KEY_THREE)) {
      currentWeapon = WeaponType::Knife;
    }

    // El cuchillo no tiene cargador: solo se recargan las armas de fuego
    if (IsKeyPressed(KEY_R) && currentWeapon != WeaponType::Knife) {
      selectedWeapon->reload();
    }

    playerInputSystem.Update(registry);

    // El clic acuchilla o dispara según el arma equipada
    if (isAlive(player1)) {
      if (currentWeapon == WeaponType::Knife) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          registry.view<MeleeAttack>().each(
              [](MeleeAttack &melee) { melee.attackRequested = true; });
        }
      } else {
        const WeaponVisualConfig* weaponVisual =
            getWeaponVisual(currentWeapon);
        const Vector2 weaponOrigin = PlayerRenderSystem::WeaponOrigin(
            registry, player1, weaponVisual);
        const Vector2 weaponDirection = PlayerRenderSystem::WeaponDirection(
            registry, player1, weaponVisual);
        selectedWeapon->handleInput(weaponOrigin,
                                    weaponDirection, registry, physicsWorld);
      }
    }
  }
}

void PlayState::update(float deltaTime) {
  updateViewportIfNeeded();

  if (!gameOver) {
    const float mapWidth = level.getWidth();
    const float mapHeightPx = level.getHeight();
    climbSystem.Attach(registry);
    playerSystem.Update(registry, deltaTime, level, static_cast<int>(mapWidth));

    climbSystem.Update(registry, deltaTime);
    playerRenderSystem.Update(registry, deltaTime);
    playerSystem.KillFallen(registry, static_cast<int>(mapHeightPx));

    // Colisión de los jugadores contra los enemigos (pisar para matar / colisión lateral)
    for (auto enemy : registry.view<Bounds, EnemyTag>()) {
      Rectangle eb = registry.get<Bounds>(enemy).rect;
      float enemyCenterX = eb.x + eb.width / 2.0f;

      // Devuelve true si el jugador ha pisado al enemigo
      auto touch = [&](entt::entity player) {
        if (!isAlive(player) || !CheckCollisionRecs(boundsOf(player), eb)) {
          return false;
        }
        Rectangle pb = boundsOf(player);
        bool falling = registry.get<PlayerBody>(player).velocityY > 0.0f;
        bool stomping = falling && (pb.y + pb.height <= eb.y + 14.0f);
        if (stomping) {
          PlayerSystem::BounceOnEnemy(registry, player, eb.y, true);
          return true;
        }
        PlayerSystem::TakeDamage(registry, player, 1, enemyCenterX);
        return false;
      };

      bool dead = touch(player1);
      if (numPlayers >= 2) dead = touch(player2) || dead;

      if (dead) registry.destroy(enemy);
    }

    // Recolección de cajas de munición
    for (auto box : registry.view<Bounds, AmmoPickup>()) {
      const Rectangle &bounds = registry.get<Bounds>(box).rect;

      bool collectedByP1 = isAlive(player1) && CheckCollisionRecs(boundsOf(player1), bounds);
      bool collectedByP2 = (numPlayers >= 2) && isAlive(player2) && CheckCollisionRecs(boundsOf(player2), bounds);

      if (collectedByP1 || collectedByP2) {
        // Cada tarro recarga su arma: olivas -> weapon1, guisantes -> weapon2
        if (registry.get<AmmoPickup>(box).type == AmmoType::Peas) {
          weapon2.refillAmmo();
        } else {
          weapon1.refillAmmo();
        }
        registry.destroy(box);
      }
    }

    const bool p2Dead = (numPlayers >= 2 && !isAlive(player2));
    
    if (!isAlive(player1) || p2Dead) {
      gameOver = true;
      // Pantalla de Game Over encima de la partida congelada
      if (stateMachine) {
        stateMachine->addState(
            std::make_unique<GameOverState>(currentLevel, numPlayers), false);
      }
    }

    const float goalX = mapWidth - boundsOf(player1).width - 10.0f;
    bool p1Reached = isAlive(player1) && (boundsOf(player1).x >= goalX);
    bool p2Reached = (numPlayers >= 2) && isAlive(player2) &&
                     (boundsOf(player2).x >= goalX);
    if (p1Reached || p2Reached) {
      if (stateMachine) {
        GameProgress::completeLevel(currentLevel);  // también desbloquea el siguiente
        level.unload();
        stateMachine->addState(std::make_unique<VictoryState>(currentLevel, numPlayers), true);
        return;
      }
    }

    constexpr float physicsTimeStep = 1.0f / 60.0f;
    physicsAccumulator += std::min(deltaTime, 0.25f);
    while (physicsAccumulator >= physicsTimeStep) {
      physicsWorld.Step(physicsTimeStep, 8, 3);
      physicsAccumulator -= physicsTimeStep;
    }

    float targetX = boundsOf(player1).x + boundsOf(player1).width * 0.5f;

    // Si hay 2 jugadores vivos, centrar la cámara en el punto medio de ambos
    if (numPlayers >= 2 && isAlive(player1) && isAlive(player2)) {
      float p2X = boundsOf(player2).x + boundsOf(player2).width * 0.5f;
      targetX = (targetX + p2X) * 0.5f;
    }

    // Suavizado de cámara (lerp)
    camera.target.x += (targetX - camera.target.x) * (deltaTime * 5.0f);
    camera.target.y = 0.0f; // Scroll estrictamente horizontal

    clampCamera();

    // Campo de visión de la cámara en coordenadas del mundo
    float visibleWidth = screenWidth / camera.zoom;
    float visibleHeight = screenHeight / camera.zoom;
    float cameraLeft = camera.target.x - (camera.offset.x / camera.zoom);
    float cameraTop = camera.target.y - (camera.offset.y / camera.zoom);
    Rectangle cameraView = { cameraLeft, cameraTop, visibleWidth, visibleHeight };

    // Actualización de armas con colisión de terreno y límite de cámara
    weapon1.update(deltaTime);
    weapon2.update(deltaTime);
    enemyWeapon.update(deltaTime);

    if (isAlive(player1)) {
      weaponSystem.UpdateMelee(registry, deltaTime, boundsOf(player1),
                               registry.get<PlayerInput>(player1).facingX);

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
        registry.destroy(enemy);
      }
    }

    // Impactos de balas: las del jugador matan enemigos, las enemigas dañan al jugador
    std::vector<entt::entity> finished;

    for (auto bullet : registry.view<ProjectileData, Bounds>()) {
      const ProjectileData &data = registry.get<ProjectileData>(bullet);
      const Rectangle &box = registry.get<Bounds>(bullet).rect;
      Vector2 center = {box.x + box.width / 2.0f, box.y + box.height / 2.0f};
      const float radius = data.config.radius;

      if (data.owner == ProjectileOwner::Player) {
        for (auto enemy : registry.view<Bounds, EnemyTag>()) {
          if (CheckCollisionCircleRec(center, radius, registry.get<Bounds>(enemy).rect)) {
            finished.push_back(bullet);
            finished.push_back(enemy);
            break;
          }
        }
      } else {
        auto hit = [&](entt::entity player) {
          if (!isAlive(player) || !CheckCollisionCircleRec(center, radius, boundsOf(player))) {
            return false;
          }
          PlayerSystem::TakeDamage(registry, player, 1, center.x);
          return true;
        };

        if (hit(player1) || (numPlayers >= 2 && hit(player2))) {
          finished.push_back(bullet);
        }
      }
    }

    for (entt::entity entity : finished) {
      if (registry.valid(entity)) registry.destroy(entity);
    }

    // Sistemas ECS. El ORDEN importa: movimiento -> armas -> colisiones.
    // Cada sistema es de una persona; aquí solo se añade su línea.
    // Objetivos de los enemigos: los jugadores vivos
    std::vector<Vector2> targets;
    if (isAlive(player1)) targets.push_back(centerOf(player1));
    if (numPlayers >= 2 && isAlive(player2)) targets.push_back(centerOf(player2));

    std::vector<EnemyShot> shots = enemySystem.Update(registry, deltaTime, level, targets);
    for (const EnemyShot &shot : shots) {
      enemyWeapon.shoot(shot.origin, shot.direction, registry, physicsWorld);
    }
    weaponSystem.Update(registry, deltaTime, level, cameraView);
    collisionSystem.Update(registry, deltaTime);
  }
}

void PlayState::render() {
  updateViewportIfNeeded();

  ClearBackground(RAYWHITE);

  BeginMode2D(camera);

  // Fondo con parallax: se repite en horizontal y se mueve a una fracción
  // (backgroundParallax) de la velocidad de la cámara. Con 1 va pegado al nivel.
  if (background.id != 0) {
    const float viewW = GetScreenWidth() / camera.zoom;  // ancho visible en mundo
    const float camLeft = camera.target.x - camera.offset.x / camera.zoom;
    const float bgW = static_cast<float>(background.width);
    const float origin = camLeft * (1.0f - backgroundParallax);  // x de una copia
    float bgX = origin + std::floor((camLeft - origin) / bgW) * bgW;
    for (; bgX < camLeft + viewW; bgX += bgW) {
      DrawTexture(background, static_cast<int>(bgX), 0, WHITE);
    }
  }

  // Nivel (plataformas)
  level.render();
  weaponSystem.RenderPickups(registry, level);

  // Cuerdas (utensilios colgados)
  for (auto ropeEntity : registry.view<Rope>()) {
    drawRope(registry.get<Rope>(ropeEntity));
  }

  enemySystem.Render(registry);

  playerRenderSystem.Render(registry, player1, getWeaponVisual(currentWeapon),
                            currentWeapon == WeaponType::Knife ? knifeSwingDegrees() : 0.0f);
  if (numPlayers >= 2) {
    playerRenderSystem.Render(registry, player2, nullptr);
  }

  // Sistemas ECS de dibujo (dentro de BeginMode2D)
  weaponSystem.Render(registry);
  renderSystem.Render(registry);


  if (isAlive(player1)) {
    weaponSystem.RenderMelee(registry);
  }

  EndMode2D();

  // UI
  if (!gameOver) {

    hudSystem.Render(registry, player1, player2, numPlayers, screenWidth);

    DrawText(TextFormat("NIVEL %d", currentLevel), screenWidth / 2 - 45, 10, 20, DARKBLUE);

    const char *controls =
        numPlayers == 1
            ? "A/D: Moverse | ESPACIO: Saltar | Click: Atacar | 1: Recta | "
              "2: Rebotadora | 3: Cuchillo | R: Recargar | M: Men\u00fa"
            : "P1 (Rojo): A/D/Espacio + Click | P2 (Azul): Flechas | 1: Recta "
              "| 2: Rebotadora | 3: Cuchillo | R: Recargar | M: Men\u00fa";
    DrawText(controls, 10, 10, 14, DARKGRAY);

    // Arma equipada: el cuchillo no tiene munici\u00f3n
    if (currentWeapon == WeaponType::Knife) {
      DrawText("Cuchillo | Cuerpo a cuerpo", 10, 30, 16, DARKGRAY);
    } else {
      const char *weaponName = "Recta";
      if (currentWeapon == WeaponType::Bouncing) {
        weaponName = "Rebotadora";
      }

      DrawText(
          TextFormat("%s | Municion: %d/%d%s",
                     weaponName,
                     selectedWeapon->getAmmoInMagazine(),
                     selectedWeapon->getMagazineCapacity(),
                     selectedWeapon->isReloading() ? " | Recargando..." : ""),
          10, 30, 16, DARKGRAY);
    }

    // Comprobar si todos los enemigos han sido derrotados
    bool anyEnemyAlive = false;
    for (auto enemy : registry.view<EnemyTag>()) {
      (void)enemy;
      anyEnemyAlive = true;
      break;
    }

    if (!anyEnemyAlive && enemiesSpawned > 0) {
      DrawText("\u00a1ENEMIGOS DERROTADOS!", screenWidth / 2 - 140, 40, 20,
               DARKGREEN);
    }
  }
}