#include "core/AssetManager.hpp"
#include "PlayerRenderSystem.hpp"
#include "ecs/components/Components.hpp"
#include "entities/AnimationPose.hpp"
#include "entities/CharacterSkin.hpp"
#include "entities/WeaponAttachmentProfiles.hpp"
#include <cmath>
#include <string>

namespace {
constexpr const char *ANIMATION_POSES[PLAYER_ANIMATION_FRAMES] = {
    "idle", "walk1", "walk2", "jump", "fall"};

enum AnimationFrame { IDLE, WALK_1, WALK_2, JUMP, FALL };

constexpr float RUN_FRAME_TIME = 0.15f;
constexpr float WALK_FRAME_TIME = 0.12f;
constexpr float CLIMB_FRAME_TIME = 0.15f;
constexpr float SPRITE_BASE_HEIGHT = 110.0f;

struct AnimationSelection {
  const Texture2D *texture;
  AnimationPose pose;
  bool holdsWeapon;  // false en escalada y daño: no se dibuja el arma
};

struct WeaponRenderData {
  Rectangle weaponSource;
  Rectangle weaponDestination;
  Rectangle handSource;
  Rectangle handDestination;
  Vector2 muzzlePosition;
  Vector2 muzzleDirection;
  float rotationDegrees;
  bool hasHandOverlay;
};

// Los sprites se dibujan algo ampliados: con filtro bilineal no salen dientes de sierra
Texture2D loadCharacterTexture(const std::string &path) {
  Texture2D texture = AssetManager::instance().texture(path.c_str());
  if (texture.id != 0) {
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
  }
  return texture;
}

bool loadOptionalPair(const CharacterSkinInfo &skin, const char *pose, Texture2D (&out)[2]) {
  for (int i = 0; i < 2; ++i) {
    const std::string path = std::string("src/assets/characters/") + skin.folder + "/" +
                             skin.prefix + "_" + pose + std::to_string(i + 1) + ".png";
    if (!AssetManager::instance().exists(path.c_str())) return false;  // la skin no tiene esta animación
    out[i] = loadCharacterTexture(path);
    if (out[i].id == 0) return false;
  }
  return true;
}

void unloadTexture(Texture2D &texture) {
  if (texture.id != 0) {
    AssetManager::release(texture);
    texture = {};
  }
}

void unloadSkin(entt::registry &registry, entt::entity entity) {
  PlayerSkin &skin = registry.get<PlayerSkin>(entity);
  for (Texture2D &texture : skin.animationTextures) unloadTexture(texture);
  for (Texture2D &texture : skin.runTextures) unloadTexture(texture);
  for (Texture2D &texture : skin.hurtTextures) unloadTexture(texture);
  for (Texture2D &texture : skin.climbTextures) unloadTexture(texture);
  unloadTexture(skin.slideTexture);
}

AnimationSelection selectAnimation(const entt::registry &registry, entt::entity player) {
  const PlayerSkin &skin = registry.get<PlayerSkin>(player);
  const PlayerAnimation &animation = registry.get<PlayerAnimation>(player);
  const PlayerInput &input = registry.get<PlayerInput>(player);
  const PlayerBody &body = registry.get<PlayerBody>(player);
  const PlayerStatus &status = registry.get<PlayerStatus>(player);
  const bool climbing = registry.all_of<Climbing>(player);

  // Escalada y daño tienen fotogramas propios (fuera de AnimationPose) y no
  // llevan arma: las manos están en la cuerda o lanzadas hacia fuera.
  if (climbing && skin.hasClimb) {
    // trepando: alterna manos; quieto en la cuerda: primera pose
    const int i = (input.dirY != 0.0f)
                      ? static_cast<int>(animation.time / CLIMB_FRAME_TIME) % 2
                      : 0;
    return {&skin.climbTextures[i], AnimationPose::Idle, false};
  }
  const float hurtTimer = status.hurtTimer;
  if (!climbing && hurtTimer > 0.0f && skin.hasHurt) {
    // primera mitad: golpe; segunda mitad: mareado
    return {&skin.hurtTextures[hurtTimer > PlayerPhysics::HURT_TIME * 0.5f ? 0 : 1],
            AnimationPose::Idle, false};
  }
  if (body.sliding && body.grounded && skin.hasSlide) {
    return {&skin.slideTexture, AnimationPose::Idle, true};
  }

  AnimationPose pose = AnimationPose::Idle;
  if (climbing) {
    if (input.dirY == 0.0f) {
      pose = AnimationPose::Jump;
    } else {
      pose = static_cast<int>(animation.time / 0.15f) % 2 == 0 ? AnimationPose::Walk1
                                                                : AnimationPose::Walk2;
    }
  } else if (!body.grounded) {
    pose = body.velocityY < 0.0f ? AnimationPose::Jump : AnimationPose::Fall;
  } else if (input.dirX != 0.0f) {
    if (skin.hasRunCycle) {
      const int frame = static_cast<int>(animation.time / RUN_FRAME_TIME) % PLAYER_RUN_FRAMES;
      pose = static_cast<AnimationPose>(static_cast<int>(AnimationPose::Run1) + frame);
    } else {
      pose = static_cast<int>(animation.time / WALK_FRAME_TIME) % 2 == 0
                 ? AnimationPose::Walk1
                 : AnimationPose::Walk2;
    }
  }

  const Texture2D *texture = nullptr;
  switch (pose) {
  case AnimationPose::Idle:
    texture = &skin.animationTextures[IDLE];
    break;
  case AnimationPose::Walk1:
    texture = &skin.animationTextures[WALK_1];
    break;
  case AnimationPose::Walk2:
    texture = &skin.animationTextures[WALK_2];
    break;
  case AnimationPose::Jump:
    texture = &skin.animationTextures[JUMP];
    break;
  case AnimationPose::Fall:
    texture = &skin.animationTextures[FALL];
    break;
  case AnimationPose::Run1:
  case AnimationPose::Run2:
  case AnimationPose::Run3:
  case AnimationPose::Run4:
    texture = &skin.runTextures[static_cast<int>(pose) - static_cast<int>(AnimationPose::Run1)];
    break;
  case AnimationPose::Count:
    texture = &skin.animationTextures[IDLE];
    break;
  }

  return {texture, pose, true};
}

WeaponRenderData getWeaponRenderData(const entt::registry &registry, entt::entity player,
                                     const WeaponVisualConfig &weaponVisual,
                                     const AnimationSelection &animation) {
  const Rectangle &bounds = registry.get<Bounds>(player).rect;
  const float facingDirectionX = registry.get<PlayerInput>(player).facingX;
  const Texture2D &weaponTexture = weaponVisual.texture;
  const Texture2D &characterTexture = *animation.texture;
  Rectangle handSource = {};
  Vector2 handAnchor = {};
  float wristAngleDegrees = 0.0f;
  bool hasHandOverlay = characterTexture.id != 0;

  if (characterTexture.id != 0) {
    const HandPoseAttachment handAttachment = getHandPoseAttachment(
        registry.get<PlayerSkin>(player).character, animation.pose, facingDirectionX > 0.0f,
        static_cast<float>(characterTexture.width),
        static_cast<float>(characterTexture.height));
    handSource = handAttachment.source;
    handAnchor = handAttachment.anchor;
    wristAngleDegrees = handAttachment.wristAngleDegrees;
  }

  Rectangle characterDestination = bounds;
  float characterScale = 0.0f;
  Vector2 handPosition = {
      bounds.x + bounds.width * (facingDirectionX > 0.0f ? 0.75f : 0.25f),
      bounds.y + bounds.height * 0.65f};
  if (characterTexture.id != 0) {
    characterScale = bounds.height / static_cast<float>(characterTexture.height);
    characterDestination.width = characterScale * static_cast<float>(characterTexture.width);
    characterDestination.x = bounds.x + (bounds.width - characterDestination.width) * 0.5f;
    const float handX = facingDirectionX > 0.0f
                            ? handAnchor.x
                            : static_cast<float>(characterTexture.width) - handAnchor.x;
    handPosition = {characterDestination.x + handX * characterScale,
                    characterDestination.y + handAnchor.y * characterScale};
  }

  const float weaponWidth = bounds.height * weaponVisual.widthRatio;
  const float weaponScale = weaponWidth / static_cast<float>(weaponTexture.width);
  const float weaponHeight = static_cast<float>(weaponTexture.height) * weaponScale;
  const Vector2 grip = {static_cast<float>(weaponTexture.width) * weaponVisual.gripRatio.x,
                        static_cast<float>(weaponTexture.height) * weaponVisual.gripRatio.y};
  const Vector2 muzzle = {static_cast<float>(weaponTexture.width) * weaponVisual.muzzleRatio.x,
                          static_cast<float>(weaponTexture.height) * weaponVisual.muzzleRatio.y};
  const Vector2 barrelBase = {
      static_cast<float>(weaponTexture.width) * weaponVisual.barrelBaseRatio.x,
      static_cast<float>(weaponTexture.height) * weaponVisual.barrelBaseRatio.y};
  const float gripX = grip.x * weaponScale;
  const float gripY = grip.y * weaponScale;
  const float localGripX = facingDirectionX > 0.0f ? gripX : weaponWidth - gripX;
  const float localMuzzleX = facingDirectionX > 0.0f ? muzzle.x * weaponScale
                                                      : weaponWidth - muzzle.x * weaponScale;
  const float artBarrelAngle = std::atan2((muzzle.y - barrelBase.y) * weaponScale,
                                          (muzzle.x - barrelBase.x) * weaponScale);
  const float wristAngle = wristAngleDegrees * DEG2RAD;
  const float desiredBarrelAngle = facingDirectionX > 0.0f ? wristAngle : PI - wristAngle;
  const float mirroredArtBarrelAngle =
      facingDirectionX > 0.0f ? artBarrelAngle : PI - artBarrelAngle;
  const float rotationDegrees = (desiredBarrelAngle - mirroredArtBarrelAngle) * RAD2DEG;

  Rectangle weaponSource = {0.0f, 0.0f, static_cast<float>(weaponTexture.width),
                            static_cast<float>(weaponTexture.height)};
  // Reflejo horizontal: basta con el ancho negativo (x sin tocar). Desplazar x
  // al borde deja la coordenada de textura fuera de [0,1], y en WebGL (sin
  // REPEAT para texturas NPOT) el sprite desaparecería.
  if (facingDirectionX < 0.0f) {
    weaponSource.width = -weaponSource.width;
  }

  Rectangle handDestination = {};
  if (hasHandOverlay) {
    const float handX = facingDirectionX > 0.0f
                            ? handSource.x
                            : static_cast<float>(characterTexture.width) - handSource.x -
                                  handSource.width;
    handDestination = {characterDestination.x + handX * characterScale,
                       characterDestination.y + handSource.y * characterScale,
                       handSource.width * characterScale, handSource.height * characterScale};
    if (facingDirectionX < 0.0f) {
      handSource.width = -handSource.width;
    }
  }

  const float localMuzzleY = muzzle.y * weaponScale;
  const float muzzleOffsetX = localMuzzleX - localGripX;
  const float muzzleOffsetY = localMuzzleY - gripY;
  const float rotationRadians = rotationDegrees * DEG2RAD;
  const float cosRotation = std::cos(rotationRadians);
  const float sinRotation = std::sin(rotationRadians);
  const Vector2 muzzlePosition = {
      handPosition.x + muzzleOffsetX * cosRotation - muzzleOffsetY * sinRotation,
      handPosition.y + muzzleOffsetX * sinRotation + muzzleOffsetY * cosRotation};
  const Vector2 muzzleDirection = {std::cos(desiredBarrelAngle), std::sin(desiredBarrelAngle)};
  const Rectangle weaponDestination = {handPosition.x, handPosition.y, weaponWidth,
                                       weaponHeight};

  return {weaponSource,   weaponDestination, handSource,      handDestination,
          muzzlePosition, muzzleDirection,   rotationDegrees, hasHandOverlay};
}

bool weaponTextureIsValid(const WeaponVisualConfig &weaponVisual) {
  return weaponVisual.texture.id != 0 && weaponVisual.texture.width > 0 &&
         weaponVisual.texture.height > 0;
}
}  // namespace

void PlayerRenderSystem::ConnectCleanup(entt::registry &registry) {
  registry.on_destroy<PlayerSkin>().connect<&unloadSkin>();
}

PlayerSkin PlayerRenderSystem::LoadSkin(Color color, CharacterSkin character) {
  PlayerSkin skin;
  skin.color = color;
  skin.character = character;
  const CharacterSkinInfo &info = getCharacterSkinInfo(character);

  for (int i = 0; i < PLAYER_ANIMATION_FRAMES; ++i) {
    const std::string path = std::string("src/assets/characters/") + info.folder + "/" +
                             info.prefix + "_" + ANIMATION_POSES[i] + ".png";
    skin.animationTextures[i] = loadCharacterTexture(path);
    if (skin.animationTextures[i].id == 0) {
      TraceLog(LOG_ERROR, "PLAYER: no se pudo cargar el sprite %s", path.c_str());
    }
  }

  // Ciclo de carrera opcional: solo se usa si están los 4 fotogramas
  skin.hasRunCycle = true;
  for (int i = 0; i < PLAYER_RUN_FRAMES; ++i) {
    const std::string path = std::string("src/assets/characters/") + info.folder + "/" +
                             info.prefix + "_run" + std::to_string(i + 1) + ".png";
    if (!AssetManager::instance().exists(path.c_str())) {
      skin.hasRunCycle = false;
      break;
    }
    skin.runTextures[i] = loadCharacterTexture(path);
    if (skin.runTextures[i].id == 0) {
      skin.hasRunCycle = false;
      break;
    }
  }
  if (!skin.hasRunCycle) {
    for (Texture2D &texture : skin.runTextures) unloadTexture(texture);
  }

  skin.hasHurt = loadOptionalPair(info, "hurt", skin.hurtTextures);
  skin.hasClimb = loadOptionalPair(info, "climb", skin.climbTextures);
  const std::string slidePath = std::string("src/assets/characters/") + info.folder + "/" +
                                info.prefix + "_slide.png";
  if (AssetManager::instance().exists(slidePath.c_str())) {
    skin.slideTexture = loadCharacterTexture(slidePath);
    skin.hasSlide = skin.slideTexture.id != 0;
  }
  return skin;
}

Vector2 PlayerRenderSystem::WeaponOrigin(const entt::registry &registry, entt::entity player,
                                         const WeaponVisualConfig *weaponVisual) {
  const Rectangle &bounds = registry.get<Bounds>(player).rect;
  const float facingDirectionX = registry.get<PlayerInput>(player).facingX;
  const Vector2 plainOrigin = {facingDirectionX > 0.0f ? bounds.x + bounds.width : bounds.x,
                               bounds.y + bounds.height / 2.0f};

  if (weaponVisual == nullptr || !weaponTextureIsValid(*weaponVisual)) {
    return plainOrigin;
  }
  const AnimationSelection animation = selectAnimation(registry, player);
  if (!animation.holdsWeapon) {
    return plainOrigin;
  }
  return getWeaponRenderData(registry, player, *weaponVisual, animation).muzzlePosition;
}

Vector2 PlayerRenderSystem::WeaponDirection(const entt::registry &registry, entt::entity player,
                                            const WeaponVisualConfig *weaponVisual) {
  const Vector2 facing = {registry.get<PlayerInput>(player).facingX, 0.0f};

  if (weaponVisual == nullptr || !weaponTextureIsValid(*weaponVisual)) {
    return facing;
  }
  const AnimationSelection animation = selectAnimation(registry, player);
  if (!animation.holdsWeapon) {
    return facing;
  }
  return getWeaponRenderData(registry, player, *weaponVisual, animation).muzzleDirection;
}

void PlayerRenderSystem::Update(entt::registry &registry, float deltaTime) {
  registry.view<PlayerAnimation, const PlayerStatus>().each(
      [&](PlayerAnimation &animation, const PlayerStatus &status) {
        if (status.alive) animation.time += deltaTime;
      });
}

void PlayerRenderSystem::Render(const entt::registry &registry, entt::entity player,
                                const WeaponVisualConfig *weaponVisual,
                                float weaponSwingDegrees) {
  const Rectangle &bounds = registry.get<Bounds>(player).rect;
  const PlayerStatus &status = registry.get<PlayerStatus>(player);
  const PlayerSkin &skin = registry.get<PlayerSkin>(player);
  const float facingDirectionX = registry.get<PlayerInput>(player).facingX;
  const bool climbing = registry.all_of<Climbing>(player);

  if (!status.alive) return;
  if (status.invulnerableTimer > 0.0f) {
    const int blink = static_cast<int>(status.invulnerableTimer * 10.0f);
    if (blink % 2 == 0) return;
  }

  const AnimationSelection animation = selectAnimation(registry, player);
  const Texture2D &texture = *animation.texture;
  const bool drawWeaponVisual =
      weaponVisual != nullptr && weaponVisual->texture.id != 0 && animation.holdsWeapon;
  WeaponRenderData weaponData = {};
  Vector2 gripPivot = {};
  if (drawWeaponVisual) {
    weaponData = getWeaponRenderData(registry, player, *weaponVisual, animation);
    gripPivot = {facingDirectionX > 0.0f
                     ? weaponVisual->gripRatio.x * weaponData.weaponDestination.width
                     : (1.0f - weaponVisual->gripRatio.x) * weaponData.weaponDestination.width,
                 weaponVisual->gripRatio.y * weaponData.weaponDestination.height};
  }

  const auto drawWeaponVisualLayer = [&]() {
    // Al mirar a la izquierda el arma está reflejada: el giro va en sentido contrario
    const float swing = facingDirectionX > 0.0f ? weaponSwingDegrees : -weaponSwingDegrees;
    DrawTexturePro(weaponVisual->texture, weaponData.weaponSource,
                   weaponData.weaponDestination, gripPivot,
                   weaponData.rotationDegrees + swing, WHITE);
  };

  const bool drawBehindCharacter =
      drawWeaponVisual &&
      (weaponVisual->renderLayer == WeaponRenderLayer::BehindCharacter ||
       (weaponVisual->renderLayer == WeaponRenderLayer::BehindCharacterWhenFacingLeft &&
        facingDirectionX < 0.0f));
  if (drawBehindCharacter) {
    drawWeaponVisualLayer();
  }

  if (texture.id == 0) {
    DrawRectangleRec(bounds, skin.color);
  } else {
    // Proporcional a 110 px: los sprites normales ocupan la hitbox entera
    // y climb (más alto) sale más grande, con los brazos por encima.
    const float drawHeight =
        bounds.height * static_cast<float>(texture.height) / SPRITE_BASE_HEIGHT;
    const float drawWidth =
        drawHeight * static_cast<float>(texture.width) / static_cast<float>(texture.height);
    Rectangle source = {0.0f, 0.0f, static_cast<float>(texture.width),
                        static_cast<float>(texture.height)};
    if (facingDirectionX < 0.0f && !climbing) {
      source.width = -source.width;  // reflejo: x sin tocar (ver nota en el arma)
    }

    const Rectangle destination = {bounds.x + (bounds.width - drawWidth) / 2.0f,
                                   bounds.y + bounds.height - drawHeight, drawWidth,
                                   drawHeight};
    DrawTexturePro(texture, source, destination, {0.0f, 0.0f}, 0.0f, WHITE);
  }

  if (!drawWeaponVisual) {
    return;
  }

  if (!drawBehindCharacter) {
    drawWeaponVisualLayer();
  }

  if (weaponData.hasHandOverlay) {
    DrawTexturePro(texture, weaponData.handSource, weaponData.handDestination, {0.0f, 0.0f},
                   0.0f, WHITE);
  }
}
