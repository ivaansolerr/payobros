#include "PlayState.hpp"
#include "VictoryState.hpp"
#include "PauseState.hpp"
#include "GameOverState.hpp"
#include "core/StateMachine.hpp"
#include "core/GameProgress.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/EnemyComponents.hpp"
#include <algorithm>
#include <cmath>

#define screenWidth GetScreenWidth()
#define screenHeight GetScreenHeight()

static void drawHealth(int x, int y, int health, int maxHealth,Color color){

  for(int i = 0;i < maxHealth; i++){
    Color heartColor = LIGHTGRAY;
    if(i < health){
      heartColor = color;
    }

    const float hx = static_cast<float>(x + i * 22);
    const float hy = static_cast<float>(y);
    
    // dos círculos arriba y un triángulo hacia abajo
    DrawCircleV({hx + 5.0f, hy + 5.0f}, 5.0f, heartColor);
    DrawCircleV({hx + 13.0f, hy + 5.0f}, 5.0f, heartColor);
    DrawTriangle({hx, hy + 7.0f}, {hx + 9.0f, hy + 17.0f}, {hx + 18.0f, hy + 7.0f}, heartColor);
  }
}


PlayState::PlayState(int numPlayers, int level)
    : physicsWorld({0.0f, 9.8f}), numPlayers(numPlayers), currentLevel(level) {}

PlayState::~PlayState()
{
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
  knife.clear();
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
  player1.init(ps.x, ps.y, ps.width, ps.height, keys1, RED);

  // player 2 azul 
  if (numPlayers >= 2) {
    PlayerKeys keys2 = {KEY_LEFT, KEY_RIGHT, KEY_UP, -1, KEY_UP, KEY_DOWN};
    player2.init(ps.x + 45.0f, ps.y, ps.width, ps.height, keys2, BLUE);
  }

  ropes.clear();
  // Cuerdas según el nivel
  if (currentLevel == 2) {
    ropes.push_back(Rope(1, {368.0f, 180.0f}, {368.0f, 440.0f}));
    ropes.push_back(Rope(2, {976.0f, 180.0f}, {976.0f, 440.0f}));
    ropes.push_back(Rope(3, {1904.0f, 180.0f}, {1904.0f, 440.0f}));
  } else if (currentLevel == 3) {
    ropes.push_back(Rope(1, {368.0f, 180.0f}, {368.0f, 440.0f}));
    ropes.push_back(Rope(2, {1232.0f, 180.0f}, {1232.0f, 440.0f}));
    ropes.push_back(Rope(3, {1920.0f, 160.0f}, {1920.0f, 440.0f}));
    ropes.push_back(Rope(4, {2224.0f, 180.0f}, {2224.0f, 440.0f}));
  } else {
    // Mundo 1: utensilios colgados de barras de la pared (ver world1_map.py).
    // Sobre las encimeras el extremo inferior queda en y <= 230 para no
    // engancharse al pasar andando (el centro del jugador va por y = 256).
    ropes.push_back(Rope(1, {1104.0f, 96.0f}, {1104.0f, 260.0f}));  // hueco 32-36
    ropes.push_back(Rope(2, {1296.0f, 96.0f}, {1296.0f, 230.0f}));  // sube a la tabla
    ropes.push_back(Rope(3, {2000.0f, 64.0f}, {2000.0f, 230.0f}));  // sube a la nevera
    ropes.push_back(Rope(4, {2832.0f, 64.0f}, {2832.0f, 230.0f}));  // tabla alta
  }

  enemies.clear();
  for (const SpawnPoint& sp : level.getEnemySpawns()) {
    Enemy e;
    e.init(sp.x, sp.y, sp.width, sp.height, sp.type);
    enemies.push_back(e);
  }

  for (const SpawnPoint& sp : level.getEnemySpawns()) {
    auto entity = registry.create();
    registry.emplace<EnemyTag>(entity);
    registry.emplace<Bounds>(entity, Bounds{{sp.x, sp.y, sp.width, sp.height}});
    registry.emplace<EnemyKind>(entity, EnemyKind{sp.type});

    if (sp.type == EnemyType::Melee) {
      registry.emplace<Patrol>(entity, Patrol{-1.0f, 150.0f});
    } else {
      registry.emplace<Chase>(entity, Chase{100.0f, 200.0f});
      registry.emplace<Shooter>(entity, Shooter{2.0f, 2.0f, 350.0f});
    }
  }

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
  enemyWeaponConfig.projectile.color = PURPLE;
  enemyWeaponConfig.magazineCapacity = 100000;  
  enemyWeapon.setConfig(enemyWeaponConfig);

  currentWeapon = WeaponType::Straight;
  weapon1.setConfig(straightWeaponConfig);
  weapon2.setConfig(bouncingWeaponConfig);
  selectedWeapon = &weapon1;
  gameOver = false;

  camera.target = {player1.getBounds().x, 0.0f};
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

    player1.handleInput();

    if (numPlayers >= 2) {
      player2.handleInput();
    }

    // El clic acuchilla o dispara según el arma equipada
    if (player1.isAlive()) {
      if (currentWeapon == WeaponType::Knife) {
        knife.handleInput();
      } else {
        const WeaponVisualConfig* weaponVisual =
            getWeaponVisual(currentWeapon);
        const Vector2 weaponOrigin = weaponVisual != nullptr
            ? player1.getAttachedWeaponOrigin(*weaponVisual)
            : player1.getWeaponOrigin();
        const Vector2 weaponDirection = weaponVisual != nullptr
            ? player1.getAttachedWeaponDirection(*weaponVisual)
            : player1.getFacingDirection();
        selectedWeapon->handleInput(weaponOrigin,
                                    weaponDirection, physicsWorld);
      }
    }
  }
}

void PlayState::update(float deltaTime) {
  updateViewportIfNeeded();

  if (!gameOver) {
    const float mapWidth = level.getWidth();
    const float mapHeightPx = level.getHeight();
    if (player1.isAlive()) {
      player1.checkRopeAttachment(ropes);
      player1.update(deltaTime, level, mapWidth);

      if (player1.hasFallenOff(mapHeightPx)) {
        player1.kill();
      }
    }

    if (numPlayers >= 2 && player2.isAlive()) {
      player2.checkRopeAttachment(ropes);
      player2.update(deltaTime, level, mapWidth);

      if (player2.hasFallenOff(mapHeightPx)) {
        player2.kill();
      }
    }

    // Colisión de los jugadores contra cualquier enemigo vivo (pisar para matar / colisión lateral)
    for (auto &enemy : enemies) {
      if (!enemy.isAlive()) continue;

      Rectangle eb = enemy.getBounds();

      if (player1.isAlive() && CheckCollisionRecs(player1.getBounds(), eb)) {
        Rectangle pb = player1.getBounds();
        float playerFeet = pb.y + pb.height;

        bool stomping = player1.isFalling() && (playerFeet <= eb.y + 14.0f);

        if (stomping) {
          player1.bounceOnEnemy(eb.y, true);
          enemy.kill();
        } else {
          player1.takeDamage(1,enemy.getCenter().x);
        }
      }

      if (numPlayers >= 2 && player2.isAlive() && CheckCollisionRecs(player2.getBounds(), eb)) {
        Rectangle pb = player2.getBounds();
        float playerFeet = pb.y + pb.height;

        bool stomping = player2.isFalling() && (playerFeet <= eb.y + 14.0f);

        if (stomping) {
          player2.bounceOnEnemy(eb.y, true);
          enemy.kill();
        } else {
          player2.takeDamage(1,enemy.getCenter().x);
        }
      }
    }

    // Recolección de cajas de munición
    for (auto &box : level.getAmmoBoxes()) {
      if (!box.active) continue;

      bool collectedByP1 = player1.isAlive() && CheckCollisionRecs(player1.getBounds(), box.bounds);
      bool collectedByP2 = (numPlayers >= 2) && player2.isAlive() && CheckCollisionRecs(player2.getBounds(), box.bounds);

      if (collectedByP1 || collectedByP2) {
        box.active = false;
        // Cada tarro recarga su arma: olivas -> weapon1, guisantes -> weapon2
        if (box.type == AmmoType::Peas) {
          weapon2.refillAmmo();
        } else {
          weapon1.refillAmmo();
        }
      }
    }

    const bool p2Dead = (numPlayers >= 2 && !player2.isAlive());
    
    if (!player1.isAlive() || p2Dead) {
      gameOver = true;
      // Pantalla de Game Over encima de la partida congelada
      if (stateMachine) {
        stateMachine->addState(
            std::make_unique<GameOverState>(currentLevel, numPlayers), false);
      }
    }

    // Actualización de cada enemigo con persecución al jugador más cercano
    for (auto &enemy : enemies) {
      if (!enemy.isAlive()) continue;

      if (player1.isAlive() || (numPlayers >= 2 && player2.isAlive())) {
        Vector2 targetPos = player1.getCenter();
        if (numPlayers >= 2 && player2.isAlive()) {
          if (!player1.isAlive()) {
            targetPos = player2.getCenter();
          } else {
            Vector2 ec = enemy.getCenter();
            Vector2 p1c = player1.getCenter();
            Vector2 p2c = player2.getCenter();
            float dist1 = (p1c.x - ec.x) * (p1c.x - ec.x) + (p1c.y - ec.y) * (p1c.y - ec.y);
            float dist2 = (p2c.x - ec.x) * (p2c.x - ec.x) + (p2c.y - ec.y) * (p2c.y - ec.y);
            if (dist2 < dist1) {
              targetPos = p2c;
            }
          }
        }

        enemy.update(deltaTime, targetPos, level);
        if (enemy.tryShoot(targetPos)) {
          Vector2 origin = enemy.getCenter();
          Vector2 direction = {targetPos.x - origin.x, targetPos.y - origin.y};
          enemyWeapon.shoot(origin, direction, physicsWorld);
        }

        // Comprobación de muerte por toque lateral tras el movimiento del enemigo
        if (player1.isAlive() && CheckCollisionRecs(player1.getBounds(), enemy.getBounds())) {
          Rectangle pb = player1.getBounds();
          float playerFeet = pb.y + pb.height;
          bool stomping = player1.isFalling() && (playerFeet <= enemy.getBounds().y + 14.0f);
          if (stomping) {
            player1.bounceOnEnemy(enemy.getBounds().y, true);
            enemy.kill();
          } else {
            player1.takeDamage(1,enemy.getCenter().x);
          }
        }
        if (numPlayers >= 2 && player2.isAlive() && CheckCollisionRecs(player2.getBounds(), enemy.getBounds())) {
          Rectangle pb = player2.getBounds();
          float playerFeet = pb.y + pb.height;
          bool stomping = player2.isFalling() && (playerFeet <= enemy.getBounds().y + 14.0f);
          if (stomping) {
            player2.bounceOnEnemy(enemy.getBounds().y, true);
            enemy.kill();
          } else {
            player2.takeDamage(1,enemy.getCenter().x);
          }
        }
      }
    }

    const float goalX = mapWidth - player1.getBounds().width - 10.0f;
    bool p1Reached = player1.isAlive() && (player1.getBounds().x >= goalX);
    bool p2Reached = (numPlayers >= 2) && player2.isAlive() &&
                     (player2.getBounds().x >= goalX);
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

    float targetX = player1.getBounds().x + player1.getBounds().width * 0.5f;

    // Si hay 2 jugadores vivos, centrar la cámara en el punto medio de ambos
    if (numPlayers >= 2 && player1.isAlive() && player2.isAlive()) {
      float p2X = player2.getBounds().x + player2.getBounds().width * 0.5f;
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
    weapon1.update(deltaTime, level, cameraView);
    weapon2.update(deltaTime, level, cameraView);
    enemyWeapon.update(deltaTime, level, cameraView);

    if (player1.isAlive()) {
      knife.update(deltaTime, player1.getBounds(), player1.getFacingDirection().x);

      if (knife.isAttacking()) {
        for (auto &enemy : enemies) {
          if (enemy.isAlive() && CheckCollisionRecs(knife.getHitbox(), enemy.getBounds())) {
            enemy.kill();
          }
        }
      }
    }

    // Impacto de balas contra los enemigos
    for (Weapon *gun : {&weapon1, &weapon2}) {
      for (auto &proj : gun->getProjectiles()) {
        if (!proj->isActive()) continue;

        for (auto &enemy : enemies) {
          if (enemy.isAlive() && proj->checkCollision(enemy.getBounds())) {
            proj->deactivate();
            enemy.kill();
            break;
          }
        }
      }
    }

    // Impacto de las balas de los enemigos contra los jugadores
    for (auto &proj : enemyWeapon.getProjectiles()) {
      if (!proj->isActive()) continue;

      if (player1.isAlive() && proj->checkCollision(player1.getBounds())) {
        player1.takeDamage(1, proj->getPosition().x);
        proj->deactivate();
        continue;
      }

      if (numPlayers >= 2 && player2.isAlive() && proj->checkCollision(player2.getBounds())) {
        player2.takeDamage(1, proj->getPosition().x);
        proj->deactivate();
      }
    }

    // Sistemas ECS. El ORDEN importa: movimiento -> armas -> colisiones.
    // Cada sistema es de una persona; aquí solo se añade su línea.
    playerSystem.Update(registry, deltaTime);
    // Objetivos de los enemigos: los jugadores vivos
    std::vector<Vector2> targets;
    if (player1.isAlive()) targets.push_back(player1.getCenter());
    if (numPlayers >= 2 && player2.isAlive()) targets.push_back(player2.getCenter());

    enemySystem.Update(registry, deltaTime, level, targets);
    weaponSystem.Update(registry, deltaTime);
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

  // Cuerdas (utensilios colgados)
  for (const auto &rope : ropes) {
    drawRope(rope);
  }

  // Entidades
  for (const auto &enemy : enemies) {
    if (enemy.isAlive()) {
      enemy.render();
    }
  }

  player1.render(getWeaponVisual(currentWeapon));
  if (numPlayers >= 2) {
    player2.render();
  }

  weapon1.renderProjectiles();
  weapon2.renderProjectiles();
  enemyWeapon.renderProjectiles();

  // Sistemas ECS de dibujo (dentro de BeginMode2D)
  renderSystem.Render(registry);
  playerRenderSystem.Render(registry);


  if (player1.isAlive()) {
    knife.render();
  }

  EndMode2D();

  // UI
  if (!gameOver) {

    drawHealth(screenWidth - 80, 10, player1.getHealth(), player1.getMaxHealth(), MAROON);
    if (numPlayers >= 2) {
      drawHealth(screenWidth - 80, 32, player2.getHealth(), player2.getMaxHealth(), DARKBLUE);
    }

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

    if (numPlayers == 1) {
      Rectangle pb = player1.getBounds();
      DrawText(TextFormat("P1 X: %.0f | Y: %.0f", pb.x, pb.y), 10, 50, 16,
               MAROON);
    } else {
      if (player1.isAlive()) {
        Rectangle p1b = player1.getBounds();
        DrawText(TextFormat("P1 (Rojo) X: %.0f | Y: %.0f", p1b.x, p1b.y), 10,
                 50, 16, MAROON);
      } else {
        DrawText("P1 (Rojo): K.O.", 10, 50, 16, LIGHTGRAY);
      }

      if (player2.isAlive()) {
        Rectangle p2b = player2.getBounds();
        DrawText(TextFormat("P2 (Azul) X: %.0f | Y: %.0f", p2b.x, p2b.y), 10,
                 70, 16, DARKBLUE);
      } else {
        DrawText("P2 (Azul): K.O.", 10, 70, 16, LIGHTGRAY);
      }
    }

    // Comprobar si todos los enemigos han sido derrotados
    bool allEnemiesDead = true;
    for (const auto &enemy : enemies) {
      if (enemy.isAlive()) {
        allEnemiesDead = false;
        break;
      }
    }

    if (allEnemiesDead && !enemies.empty()) {
      DrawText("\u00a1ENEMIGOS DERROTADOS!", screenWidth / 2 - 140, 40, 20,
               DARKGREEN);
    }
  }
}