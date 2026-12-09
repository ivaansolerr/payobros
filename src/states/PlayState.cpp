#include "core/AssetManager.hpp"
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
    AssetManager::release(background);
  }
  renderSystem.UnloadTextures();
  hudSystem.Unload();
  for (WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.visual.texture.id != 0) {
      AssetManager::release(entry.visual.texture);
    }
  }
  enemySystem.UnloadTextures();
  for (Texture2D* bullet : {&oliveBulletTexture, &peaBulletTexture}) {
    if (bullet->id != 0) {
      AssetManager::release(*bullet);
      *bullet = {};
    }
  }
}

entt::entity PlayState::gunFor(WeaponType type) const {
  switch (type) {
  case WeaponType::Straight: return straightGun;
  case WeaponType::Bouncing: return bouncingGun;
  case WeaponType::Knife: break;
  }
  return entt::null;
}

void PlayState::setupArsenals() {
  const auto makeKnife = [&]() {
    entt::entity knife = registry.create();
    registry.emplace<Bounds>(knife);
    registry.emplace<MeleeAttack>(knife);
    return knife;
  };

  arsenalCount = numPlayers >= 2 ? 2 : 1;

  PlayerArsenal &p1 = arsenals[0];
  p1 = PlayerArsenal{};
  p1.player = player1;
  p1.knife = makeKnife();
  p1.fireKey = KEY_E;
  p1.mouseFire = true;
  p1.reloadKey = KEY_R;
  if (arsenalCount == 1) {
    // Un jugador: todas las armas
    p1.slots = {WeaponType::Straight, WeaponType::Bouncing, WeaponType::Knife};
    p1.slotKeys = {KEY_ONE, KEY_TWO, KEY_THREE};
  } else {
    p1.slots = {WeaponType::Straight, WeaponType::Knife};
    p1.slotKeys = {KEY_ONE, KEY_TWO};

    PlayerArsenal &p2 = arsenals[1];
    p2 = PlayerArsenal{};
    p2.player = player2;
    p2.knife = makeKnife();
    p2.slots = {WeaponType::Bouncing, WeaponType::Knife};
    p2.slotKeys = {KEY_NINE, KEY_ZERO};
    p2.current = WeaponType::Bouncing;
    p2.fireKey = KEY_PERIOD;
    p2.reloadKey = KEY_COMMA;
  }
  p1.current = p1.slots.front();
}

void PlayState::handleArsenalInput(PlayerArsenal &arsenal) {
  for (std::size_t i = 0; i < arsenal.slots.size(); ++i) {
    if (IsKeyPressed(arsenal.slotKeys[i])) arsenal.current = arsenal.slots[i];
  }

  const bool knife = arsenal.current == WeaponType::Knife;
  // El cuchillo no tiene cargador: solo se recargan las armas de fuego
  if (!knife && arsenal.reloadKey >= 0 && IsKeyPressed(arsenal.reloadKey)) {
    WeaponSystem::Reload(registry, gunFor(arsenal.current));
  }

  if (!isAlive(arsenal.player)) return;

  const bool trigger = (arsenal.fireKey >= 0 && IsKeyPressed(arsenal.fireKey)) ||
                       (arsenal.mouseFire && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
  if (knife) {
    if (trigger) registry.get<MeleeAttack>(arsenal.knife).attackRequested = true;
    return;
  }

  const WeaponVisualConfig* weaponVisual = getWeaponVisual(arsenal.current);
  const Vector2 weaponOrigin =
      PlayerRenderSystem::WeaponOrigin(registry, arsenal.player, weaponVisual);
  const Vector2 weaponDirection =
      PlayerRenderSystem::WeaponDirection(registry, arsenal.player, weaponVisual);
  WeaponSystem::TryFire(registry, gunFor(arsenal.current), physicsWorld, weaponOrigin,
                        weaponDirection, trigger);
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
    // Todos los niveles son del mundo 1: pared de cocina
    background = AssetManager::instance().texture("src/assets/backgrounds/bg_mundo1.png");
  }
  // La pared es el propio nivel: se mueve igual que las tiles (se repite si el nivel es más largo)
  backgroundParallax = 1.0f;
  renderSystem.LoadTextures();
  hudSystem.Load();
  for (WeaponVisualEntry& entry : weaponVisuals) {
    if (entry.visual.texture.id == 0) {
      entry.visual.texture = AssetManager::instance().texture(entry.visual.texturePath);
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
      *bullet.texture = AssetManager::instance().texture(bullet.path);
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
  player1 = PlayerSystem::Create(registry, ps.x, ps.y, ps.width, ps.height, keys1, RED,
                                 getSelectedCharacterSkin(0));

  // player 2 azul
  player2 = entt::null;
  if (numPlayers >= 2) {
    // Flecha arriba salta; Shift derecho trepa (con la misma tecla, al trepar se soltaba)
    PlayerKeys keys2 = {KEY_LEFT, KEY_RIGHT, KEY_UP, -1, KEY_RIGHT_SHIFT, KEY_DOWN};
    player2 = PlayerSystem::Create(registry, ps.x + 45.0f, ps.y, ps.width, ps.height, keys2, BLUE,
                                   getSelectedCharacterSkin(1));
  }

  auto addRope = [&](int id, Vector2 top, Vector2 bottom) {
    registry.emplace<Rope>(registry.create(), Rope(id, top, bottom));
  };

  // Cuerdas según el nivel
  // Los tres niveles se generan con tools/levels_build.py (payobros-assets)
  if (currentLevel == 2) {
    addRope(1, {1296.0f, 96.0f}, {1296.0f, 260.0f});
    addRope(2, {3248.0f, 64.0f}, {3248.0f, 230.0f});
  } else if (currentLevel == 3) {
    addRope(1, {656.0f, 96.0f}, {656.0f, 260.0f});
    addRope(2, {2288.0f, 64.0f}, {2288.0f, 230.0f});
    addRope(3, {3408.0f, 64.0f}, {3408.0f, 260.0f});
    addRope(4, {3600.0f, 64.0f}, {3600.0f, 260.0f});
    addRope(1, {6960.0f, 96.0f}, {6960.0f, 260.0f});
  } else {
    // Nivel 1: generado con tools/levels_build.py (payobros-assets).
    // Sobre las encimeras el extremo inferior queda en y <= 230 para no
    // engancharse al pasar andando (el centro del jugador va por y = 256).
    addRope(1, {1296.0f, 96.0f}, {1296.0f, 236.0f});
    addRope(2, {3632.0f, 64.0f}, {3632.0f, 230.0f});
    addRope(3, {4624.0f, 96.0f}, {4624.0f, 236.0f});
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
      registry.emplace<Chase>(entity, Chase{100.0f, 450.0f});
      registry.emplace<Shooter>(entity, Shooter{0.5f, 1.5f, 500.0f});
      registry.emplace<EnemySprite>(entity);   // albóndiga soldado animada
    }
  }

  for (const AmmoBox &box : level.getAmmoBoxes()) {
    auto entity = registry.create();
    registry.emplace<Bounds>(entity, Bounds{box.bounds});
    registry.emplace<AmmoPickup>(entity, AmmoPickup{box.type, box.gid});
  }

  WeaponConfig straightConfig = {};
  straightConfig.magazineCapacity = 20;
  straightConfig.projectile.sprite = &oliveBulletTexture;
  straightConfig.projectile.rotateWithVelocity = true;  // el pimiento va delante
  WeaponConfig bouncingConfig = {};
  bouncingConfig.magazineCapacity = 20;
  bouncingConfig.projectile.behavior = ProjectileBehavior::Bouncing;
  bouncingConfig.projectile.speed = 450.0f;
  bouncingConfig.projectile.gravity = 900.0f;
  bouncingConfig.projectile.bounceStrength = 0.72f;
  bouncingConfig.projectile.maxBounces = 6;
  bouncingConfig.projectile.minBounceSpeed = 300.0f;
  bouncingConfig.projectile.color = ORANGE;
  bouncingConfig.projectile.sprite = &peaBulletTexture;
  bouncingConfig.fireCooldown = 0.2f;

  WeaponConfig enemyWeaponConfig = {};
  enemyWeaponConfig.projectile.behavior = ProjectileBehavior::Straight;
  enemyWeaponConfig.projectile.speed = 350.0f;
  enemyWeaponConfig.projectile.radius = 4.0f;
  enemyWeaponConfig.projectile.color = Color{140, 12, 36, 255};   // granate fuerte
  enemyWeaponConfig.owner = ProjectileOwner::Enemy;
  enemyWeaponConfig.magazineCapacity = 100000;
  enemyGun = WeaponSystem::CreateGun(registry, enemyWeaponConfig);

  straightGun = WeaponSystem::CreateGun(registry, straightConfig);
  bouncingGun = WeaponSystem::CreateGun(registry, bouncingConfig);
  setupArsenals();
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
    playerInputSystem.Update(registry);

    for (int i = 0; i < arsenalCount; ++i) {
      handleArsenalInput(arsenals[i]);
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

    collisionSystem.PlayersVsEnemies(registry);

    // Cada caja llena el cargador extra de su arma (olivas -> straightGun,
    // guisantes -> bouncingGun). Solo la coge quien lleva esa arma y si el extra no está lleno.
    collisionSystem.CollectAmmo(registry, [&](entt::entity player, AmmoType type) {
      const WeaponType weapon =
          type == AmmoType::Peas ? WeaponType::Bouncing : WeaponType::Straight;
      for (int i = 0; i < arsenalCount; ++i) {
        const PlayerArsenal &arsenal = arsenals[i];
        if (arsenal.player != player) continue;
        const bool carries = std::find(arsenal.slots.begin(), arsenal.slots.end(), weapon) !=
                             arsenal.slots.end();
        if (!carries || !WeaponSystem::CanRefill(registry, gunFor(weapon))) return false;
        WeaponSystem::Refill(registry, gunFor(weapon));
        return true;
      }
      return false;
    });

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
    weaponSystem.UpdateGuns(registry, deltaTime);

    // Cada cuchillo sigue a su dueño; el de un jugador caído no golpea
    for (int i = 0; i < arsenalCount; ++i) {
      const PlayerArsenal &arsenal = arsenals[i];
      if (!isAlive(arsenal.player)) continue;
      weaponSystem.UpdateMelee(registry, arsenal.knife, deltaTime, boundsOf(arsenal.player),
                               registry.get<PlayerInput>(arsenal.player).facingX);
    }
    collisionSystem.MeleeHits(registry);

    collisionSystem.ProjectileHits(registry);

    // Sistemas ECS. El ORDEN importa: movimiento -> armas -> colisiones.
    // Cada sistema es de una persona; aquí solo se añade su línea.
    // Objetivos de los enemigos: los jugadores vivos
    std::vector<Vector2> targets;
    if (isAlive(player1)) targets.push_back(centerOf(player1));
    if (numPlayers >= 2 && isAlive(player2)) targets.push_back(centerOf(player2));

    std::vector<EnemyShot> shots = enemySystem.Update(registry, deltaTime, level, targets);
    for (const EnemyShot &shot : shots) {
      WeaponSystem::Shoot(registry, enemyGun, physicsWorld, shot.origin, shot.direction);
    }
    weaponSystem.Update(registry, deltaTime, level, cameraView);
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

  // Cuerdas: van detrás de enemigos y jugadores
  renderSystem.Render(registry);

  enemySystem.Render(registry);

  // Cada jugador con el arma que lleva en la mano
  for (int i = 0; i < arsenalCount; ++i) {
    const PlayerArsenal &arsenal = arsenals[i];
    const bool knife = arsenal.current == WeaponType::Knife;
    playerRenderSystem.Render(registry, arsenal.player, getWeaponVisual(arsenal.current),
                              knife ? WeaponSystem::KnifeSwingDegrees(registry, arsenal.knife) : 0.0f);
  }

  // Sistemas ECS de dibujo (dentro de BeginMode2D)
  weaponSystem.Render(registry);


  weaponSystem.RenderMelee(registry);

  EndMode2D();

  // UI
  if (!gameOver) {

    HudPlayerInfo hudPlayers[2];
    for (int i = 0; i < arsenalCount; ++i) {
      const PlayerArsenal &arsenal = arsenals[i];
      HudPlayerInfo &info = hudPlayers[i];
      info.player = arsenal.player;
      HudWeaponInfo &weapon = info.weapon;
      weapon.melee = arsenal.current == WeaponType::Knife;
      weapon.name = weapon.melee ? "Cuchillo"
                  : arsenal.current == WeaponType::Bouncing ? "Guisantes" : "Aceitunas";
      const WeaponVisualConfig *visual = getWeaponVisual(arsenal.current);
      weapon.icon = visual != nullptr ? &visual->texture : nullptr;
      if (!weapon.melee) {
        const Gun &gun = registry.get<Gun>(gunFor(arsenal.current));
        weapon.ammo = gun.ammo;
        weapon.magazineCapacity = gun.config.magazineCapacity;
        weapon.reserve = gun.reserve;
        weapon.reloadProgress = gun.config.reloadDuration > 0.0f
            ? 1.0f - gun.reloadRemaining / gun.config.reloadDuration : 1.0f;
        weapon.reloadKey = arsenal.reloadKey == KEY_COMMA ? "Coma" : "R";
        weapon.reloading = gun.reloadRemaining > 0.0f;
        weapon.ammoIcon = arsenal.current == WeaponType::Bouncing ? &peaBulletTexture
                                                                  : &oliveBulletTexture;
      }
    }
    hudSystem.Render(registry, hudPlayers, arsenalCount, screenWidth, GetScreenHeight(),
                     currentLevel, enemiesSpawned);
  }
}