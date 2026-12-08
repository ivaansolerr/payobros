#include "Player.hpp"
#include "CharacterSkin.hpp"
#include "WeaponAttachmentProfiles.hpp"
#include "levels/Level.hpp" 
#include <algorithm>
#include <cmath>
#include <string>

using PlayerPhysics::JUMP_FORCE;
using PlayerPhysics::MOVE_SPEED;

namespace {
constexpr const char* ANIMATION_POSES[] = {
    "idle", "walk1", "walk2", "jump", "fall"
};

// Los sprites se dibujan algo ampliados: con filtro bilineal no salen dientes de sierra
Texture2D loadCharacterTexture(const std::string& path)
{
    Texture2D texture = LoadTexture(path.c_str());
    if (texture.id != 0) {
        SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    }
    return texture;
}

// Distancia euclídea mínima entre un punto y un segmento de línea
float pointToSegmentDistance(Vector2 p, Vector2 a, Vector2 b) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float l2 = dx * dx + dy * dy;
    if (l2 == 0.0f) {
        float px = p.x - a.x;
        float py = p.y - a.y;
        return std::sqrt(px * px + py * py);
    }
    float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
    if (t < 0.0f) t = 0.0f;
    else if (t > 1.0f) t = 1.0f;
    float projX = a.x + t * dx;
    float projY = a.y + t * dy;
    float diffX = p.x - projX;
    float diffY = p.y - projY;
    return std::sqrt(diffX * diffX + diffY * diffY);
}

// Proyección de un punto sobre el segmento de la cuerda (0.0 = top, 1.0 = bottom)
float calculateProgressAlongRope(Vector2 p, const Rope& rope) {
    float dx = rope.bottomPoint.x - rope.topPoint.x;
    float dy = rope.bottomPoint.y - rope.topPoint.y;
    float l2 = dx * dx + dy * dy;
    if (l2 == 0.0f) return 0.0f;
    float t = ((p.x - rope.topPoint.x) * dx + (p.y - rope.topPoint.y) * dy) / l2;
    if (t < 0.0f) t = 0.0f;
    else if (t > 1.0f) t = 1.0f;
    return t;
}
}

Player::~Player()
{
    unloadAnimationTextures();
}

bool Player::loadOptionalPair(const char* pose, Texture2D (&out)[2])
{
    const CharacterSkinInfo& skin = getCharacterSkinInfo(getSelectedCharacterSkin());
    for (int i = 0; i < 2; ++i) {
        const std::string path = std::string("src/assets/characters/") + skin.folder +
                                 "/" + skin.prefix + "_" + pose + std::to_string(i + 1) + ".png";
        if (!FileExists(path.c_str())) return false;   // la skin no tiene esta animación
        out[i] = loadCharacterTexture(path);
        if (out[i].id == 0) return false;
    }
    return true;
}

void Player::loadAnimationTextures()
{
    unloadAnimationTextures();
    const CharacterSkinInfo& skin = getCharacterSkinInfo(
        getSelectedCharacterSkin());
    for (int i = 0; i < ANIMATION_FRAME_COUNT; ++i) {
        const std::string path =
            std::string("src/assets/characters/") + skin.folder + "/" +
            skin.prefix + "_" + ANIMATION_POSES[i] + ".png";
        animationTextures[i] = loadCharacterTexture(path);
        if (animationTextures[i].id == 0) {
            TraceLog(LOG_ERROR, "PLAYER: no se pudo cargar el sprite %s",
                     path.c_str());
        }
    }

    // Ciclo de carrera opcional: solo se usa si están los 4 fotogramas
    hasRunCycle = true;
    for (int i = 0; i < RUN_FRAME_COUNT; ++i) {
        const std::string path =
            std::string("src/assets/characters/") + skin.folder + "/" +
            skin.prefix + "_run" + std::to_string(i + 1) + ".png";
        if (!FileExists(path.c_str())) {
            hasRunCycle = false;
            break;
        }
        runTextures[i] = loadCharacterTexture(path);
        if (runTextures[i].id == 0) {
            hasRunCycle = false;
            break;
        }
    }
    if (!hasRunCycle) {
        for (Texture2D& texture : runTextures) {
            if (texture.id != 0) {
                UnloadTexture(texture);
                texture = {};
            }
        }
    }

    hasHurt = loadOptionalPair("hurt", hurtTextures);
    hasClimb = loadOptionalPair("climb", climbTextures);
}

void Player::unloadAnimationTextures()
{
    for (Texture2D& texture : animationTextures) {
        if (texture.id != 0) {
            UnloadTexture(texture);
            texture = {};
        }
    }
    for (Texture2D& texture : runTextures) {
        if (texture.id != 0) {
            UnloadTexture(texture);
            texture = {};
        }
    }
    hasRunCycle = false;

    for (Texture2D* group : {hurtTextures, climbTextures}) {
        for (int i = 0; i < 2; ++i) {
            if (group[i].id != 0) {
                UnloadTexture(group[i]);
                group[i] = {};
            }
        }
    }
    hasHurt = false;
    hasClimb = false;
}

void Player::init(entt::registry &registry, float x, float y, float width, float height,
                  PlayerKeys k, Color c)
{
    loadAnimationTextures();
    this->registry = &registry;
    entity = registry.create();
    registry.emplace<PlayerTag>(entity);
    registry.emplace<Bounds>(entity, Bounds{{x, y, width, height}});
    color = c;
    registry.emplace<Health>(entity, Health{MAX_HEALTH, MAX_HEALTH});
    registry.emplace<PlayerStatus>(entity);
    registry.emplace<PlayerControls>(entity, PlayerControls{k});
    registry.emplace<PlayerInput>(entity);
    registry.emplace<PlayerBody>(entity);
    animationTime = 0.0f;
    attachedRope = nullptr;
    climbProgress = 0.0f;
    ropeDetachTimer = 0.0f;
}

void Player::update(float deltaTime)
{
    PlayerStatus &status = statusRef();
    if (!status.alive) return;

    animationTime += deltaTime;

    if(status.invulnerableTimer > 0.0f){
        status.invulnerableTimer -= deltaTime;
    }

    if (status.hurtTimer > 0.0f) {
        status.hurtTimer -= deltaTime;
    }

    if (ropeDetachTimer > 0.0f) {
        ropeDetachTimer -= deltaTime;
    }

    // En la cuerda se actualiza el trepado; el resto de la física la hace PlayerSystem
    if (isClimbing()) {
        updateClimbing(deltaTime);
    }
}

void Player::checkRopeAttachment(const std::vector<Rope>& ropes)
{
    Rectangle &bounds = boundsRef();
    PlayerBody &body = bodyRef();
    if (body.climbing || !statusRef().alive) return;
    if (ropeDetachTimer > 0.0f) return;

    Vector2 center = getCenter();
    for (const auto& rope : ropes) {
        float dist = pointToSegmentDistance(center, rope.topPoint, rope.bottomPoint);
        // Si el cuerpo del jugador toca la cuerda (adhesión automática al entrar en contacto)
        if (dist <= bounds.width * 0.5f + 4.0f) {
            body.climbing = true;
            attachedRope = &rope;
            climbProgress = calculateProgressAlongRope(center, rope);

            // Centrar al jugador en la cuerda
            bounds.x = rope.topPoint.x + (rope.bottomPoint.x - rope.topPoint.x) * climbProgress - bounds.width / 2.0f;
            bounds.y = rope.topPoint.y + (rope.bottomPoint.y - rope.topPoint.y) * climbProgress - bounds.height / 2.0f;

            body.velocityY = 0.0f;
            body.knockbackX = 0.0f;
            body.grounded = false;
            break;
        }
    }
}

void Player::updateClimbing(float deltaTime)
{
    Rectangle &bounds = boundsRef();
    const PlayerInput &input = inputRef();
    const bool jumpRequested = input.jumpRequested;
    const float inputDirectionX = input.dirX;
    const float inputDirectionY = input.dirY;
    const float facingDirectionX = input.facingX;
    PlayerBody &body = bodyRef();
    if (!body.climbing || attachedRope == nullptr) return;

    const Rope& rope = *attachedRope;

    // Saltar fuera de la cuerda
    if (jumpRequested) {
        body.climbing = false;
        attachedRope = nullptr;
        ropeDetachTimer = ROPE_DETACH_COOLDOWN;
        body.velocityY = JUMP_FORCE * 0.85f;
        float dirX = (inputDirectionX != 0.0f) ? inputDirectionX : (facingDirectionX * 0.5f);
        body.knockbackX = dirX * MOVE_SPEED * 0.85f;
        body.grounded = false;
        return;
    }

    // Movimiento  sobre la cuerda
    if (rope.length > 0.0f) {
        if (inputDirectionY > 0.0f) {
            // Subir activamente
            climbProgress -= (CLIMB_SPEED * deltaTime) / rope.length;
        } else if (inputDirectionY < 0.0f) {
            // Bajar activamente
            climbProgress += (CLIMB_SPEED * deltaTime) / rope.length;
        } else {
            // Deslizamiento pasivo: cae poco a poco si no pulsa nada
            climbProgress += (ROPE_SLIDE_SPEED * deltaTime) / rope.length;
        }
    }

    // extremos de la cuerda
    if (climbProgress < 0.0f) {
        climbProgress = 0.0f;
    } else if (climbProgress >= 1.0f) {
        body.climbing = false;
        attachedRope = nullptr;
        ropeDetachTimer = 0.3f;
        body.velocityY = ROPE_SLIDE_SPEED;
        body.grounded = false;
        return;
    }

    // Interpolar posición exacta sobre la cuerda
    bounds.x = rope.topPoint.x + (rope.bottomPoint.x - rope.topPoint.x) * climbProgress - bounds.width / 2.0f;
    bounds.y = rope.topPoint.y + (rope.bottomPoint.y - rope.topPoint.y) * climbProgress - bounds.height / 2.0f;

    body.velocityY = 0.0f;
    body.grounded = false;
}

Player::AnimationSelection Player::getAnimationSelection() const
{
    const float inputDirectionX = inputRef().dirX;
    const float inputDirectionY = inputRef().dirY;
    const PlayerBody &body = bodyRef();
    // Escalada y daño tienen fotogramas propios (fuera de AnimationPose) y no
    // llevan arma: las manos están en la cuerda o lanzadas hacia fuera.
    if (body.climbing && hasClimb) {
        // trepando: alterna manos; quieto en la cuerda: primera pose
        const int i = (inputDirectionY != 0.0f)
            ? static_cast<int>(animationTime / CLIMB_FRAME_TIME) % 2
            : 0;
        return {&climbTextures[i], AnimationPose::Idle, false};
    }
    const float hurtTimer = statusRef().hurtTimer;
    if (!body.climbing && hurtTimer > 0.0f && hasHurt) {
        // primera mitad: golpe; segunda mitad: mareado
        return {&hurtTextures[hurtTimer > HURT_TIME * 0.5f ? 0 : 1],
                AnimationPose::Idle, false};
    }

    AnimationPose pose = AnimationPose::Idle;
    if (body.climbing) {
        if (inputDirectionY == 0.0f) {
            pose = AnimationPose::Jump;
        } else {
            pose = static_cast<int>(animationTime / 0.15f) % 2 == 0
                       ? AnimationPose::Walk1
                       : AnimationPose::Walk2;
        }
    } else if (!body.grounded) {
        pose = body.velocityY < 0.0f ? AnimationPose::Jump : AnimationPose::Fall;
    } else if (inputDirectionX != 0.0f) {
        if (hasRunCycle) {
            const int frame = static_cast<int>(animationTime / RUN_FRAME_TIME) %
                              RUN_FRAME_COUNT;
            pose = static_cast<AnimationPose>(
                static_cast<int>(AnimationPose::Run1) + frame);
        } else {
            pose = static_cast<int>(animationTime / WALK_FRAME_TIME) % 2 == 0
                       ? AnimationPose::Walk1
                       : AnimationPose::Walk2;
        }
    }

    const Texture2D* texture = nullptr;
    switch (pose) {
    case AnimationPose::Idle:
        texture = &animationTextures[IDLE];
        break;
    case AnimationPose::Walk1:
        texture = &animationTextures[WALK_1];
        break;
    case AnimationPose::Walk2:
        texture = &animationTextures[WALK_2];
        break;
    case AnimationPose::Jump:
        texture = &animationTextures[JUMP];
        break;
    case AnimationPose::Fall:
        texture = &animationTextures[FALL];
        break;
    case AnimationPose::Run1:
    case AnimationPose::Run2:
    case AnimationPose::Run3:
    case AnimationPose::Run4:
        texture = &runTextures[static_cast<int>(pose) -
                               static_cast<int>(AnimationPose::Run1)];
        break;
    case AnimationPose::Count:
        texture = &animationTextures[IDLE];
        break;
    }

    return {texture, pose, true};
}

Player::WeaponRenderData Player::getWeaponRenderData(
    const WeaponVisualConfig& weaponVisual,
    const AnimationSelection& animation) const
{
    const Rectangle &bounds = boundsRef();
    const float facingDirectionX = inputRef().facingX;
    const Texture2D& weaponTexture = weaponVisual.texture;
    const Texture2D& characterTexture = *animation.texture;
    Rectangle handSource = {};
    Vector2 handAnchor = {};
    float wristAngleDegrees = 0.0f;
    bool hasHandOverlay = characterTexture.id != 0;

    if (characterTexture.id != 0) {
        const HandPoseAttachment handAttachment = getHandPoseAttachment(
            getSelectedCharacterSkin(),
            animation.pose,
            facingDirectionX > 0.0f,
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
        bounds.y + bounds.height * 0.65f
    };
    if (characterTexture.id != 0) {
        characterScale = bounds.height /
                         static_cast<float>(characterTexture.height);
        characterDestination.width =
            characterScale * static_cast<float>(characterTexture.width);
        characterDestination.x =
            bounds.x + (bounds.width - characterDestination.width) * 0.5f;
        const float handX = facingDirectionX > 0.0f
                                ? handAnchor.x
                                : static_cast<float>(characterTexture.width) -
                                      handAnchor.x;
        handPosition = {
            characterDestination.x + handX * characterScale,
            characterDestination.y + handAnchor.y * characterScale
        };
    }

    const float weaponWidth = bounds.height * weaponVisual.widthRatio;
    const float weaponScale = weaponWidth /
                              static_cast<float>(weaponTexture.width);
    const float weaponHeight =
        static_cast<float>(weaponTexture.height) * weaponScale;
    const Vector2 grip = {
        static_cast<float>(weaponTexture.width) *
            weaponVisual.gripRatio.x,
        static_cast<float>(weaponTexture.height) *
            weaponVisual.gripRatio.y
    };
    const Vector2 muzzle = {
        static_cast<float>(weaponTexture.width) *
            weaponVisual.muzzleRatio.x,
        static_cast<float>(weaponTexture.height) *
            weaponVisual.muzzleRatio.y
    };
    const Vector2 barrelBase = {
        static_cast<float>(weaponTexture.width) *
            weaponVisual.barrelBaseRatio.x,
        static_cast<float>(weaponTexture.height) *
            weaponVisual.barrelBaseRatio.y
    };
    const float gripX = grip.x * weaponScale;
    const float gripY = grip.y * weaponScale;
    const float localGripX = facingDirectionX > 0.0f
                                 ? gripX
                                 : weaponWidth - gripX;
    const float localMuzzleX =
        facingDirectionX > 0.0f ? muzzle.x * weaponScale
                                : weaponWidth - muzzle.x * weaponScale;
    const float artBarrelAngle = std::atan2(
        (muzzle.y - barrelBase.y) * weaponScale,
        (muzzle.x - barrelBase.x) * weaponScale);
    const float wristAngle = wristAngleDegrees * DEG2RAD;
    const float desiredBarrelAngle = facingDirectionX > 0.0f
                                         ? wristAngle
                                         : PI - wristAngle;
    const float mirroredArtBarrelAngle =
        facingDirectionX > 0.0f ? artBarrelAngle : PI - artBarrelAngle;
    const float rotationDegrees =
        (desiredBarrelAngle - mirroredArtBarrelAngle) * RAD2DEG;

    Rectangle weaponSource = {
        0.0f, 0.0f, static_cast<float>(weaponTexture.width),
        static_cast<float>(weaponTexture.height)
    };
    if (facingDirectionX < 0.0f) {
        weaponSource.x = static_cast<float>(weaponTexture.width);
        weaponSource.width = -weaponSource.width;
    }

    Rectangle handDestination = {};
    if (hasHandOverlay) {
        const float handX = facingDirectionX > 0.0f
                                ? handSource.x
                                : static_cast<float>(characterTexture.width) -
                                      handSource.x - handSource.width;
        handDestination = {
            characterDestination.x + handX * characterScale,
            characterDestination.y + handSource.y * characterScale,
            handSource.width * characterScale,
            handSource.height * characterScale
        };
        if (facingDirectionX < 0.0f) {
            handSource.x += handSource.width;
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
        handPosition.x + muzzleOffsetX * cosRotation -
            muzzleOffsetY * sinRotation,
        handPosition.y + muzzleOffsetX * sinRotation +
            muzzleOffsetY * cosRotation
    };
    const float directionAngle = desiredBarrelAngle;
    const Vector2 muzzleDirection = {
        std::cos(directionAngle), std::sin(directionAngle)
    };
    const Rectangle weaponDestination = {
        handPosition.x, handPosition.y, weaponWidth, weaponHeight
    };

    return {
        weaponSource,
        weaponDestination,
        handSource,
        handDestination,
        muzzlePosition,
        muzzleDirection,
        rotationDegrees,
        hasHandOverlay
    };
}

void Player::render(const WeaponVisualConfig* weaponVisual) const
{
    const Rectangle &bounds = boundsRef();
    const PlayerStatus &status = statusRef();
    const float facingDirectionX = inputRef().facingX;
    if (!status.alive) return;
    if (isInvulnerable()) {
        const int blink = static_cast<int>(status.invulnerableTimer * 10.0f);
        if (blink % 2 == 0) return;
    }

    const AnimationSelection animation = getAnimationSelection();
    const Texture2D& texture = *animation.texture;
    const bool drawWeaponVisual =
        weaponVisual != nullptr && weaponVisual->texture.id != 0 &&
        animation.holdsWeapon;
    WeaponRenderData weaponData = {};
    Vector2 gripPivot = {};
    if (drawWeaponVisual) {
        weaponData = getWeaponRenderData(*weaponVisual, animation);
        gripPivot = {
            facingDirectionX > 0.0f
                ? weaponVisual->gripRatio.x *
                      weaponData.weaponDestination.width
                : (1.0f - weaponVisual->gripRatio.x) *
                      weaponData.weaponDestination.width,
            weaponVisual->gripRatio.y *
                weaponData.weaponDestination.height
        };
    }

    const auto drawWeaponVisualLayer = [&]() {
        DrawTexturePro(weaponVisual->texture, weaponData.weaponSource,
                       weaponData.weaponDestination, gripPivot,
                       weaponData.rotationDegrees, WHITE);
    };

    const bool drawBehindCharacter =
        drawWeaponVisual &&
        (weaponVisual->renderLayer == WeaponRenderLayer::BehindCharacter ||
         (weaponVisual->renderLayer ==
              WeaponRenderLayer::BehindCharacterWhenFacingLeft &&
          facingDirectionX < 0.0f));
    if (drawBehindCharacter) {
        drawWeaponVisualLayer();
    }

    Rectangle destination = bounds;
    if (texture.id == 0) {
        DrawRectangleRec(bounds, color);
    } else {
        // Proporcional a 110 px: los sprites normales ocupan la hitbox entera
        // y climb (más alto) sale más grande, con los brazos por encima.
        const float drawHeight = bounds.height *
                                 static_cast<float>(texture.height) /
                                 SPRITE_BASE_HEIGHT;
        const float drawWidth =
            drawHeight * static_cast<float>(texture.width) /
            static_cast<float>(texture.height);
        Rectangle source = {0.0f, 0.0f, static_cast<float>(texture.width),
                            static_cast<float>(texture.height)};
        if (facingDirectionX < 0.0f && !isClimbing()) {
            source.x = static_cast<float>(texture.width);
            source.width = -source.width;
        }

        destination = {
            bounds.x + (bounds.width - drawWidth) / 2.0f,
            bounds.y + bounds.height - drawHeight,
            drawWidth,
            drawHeight
        };
        DrawTexturePro(texture, source, destination, {0.0f, 0.0f}, 0.0f, WHITE);
    }

    if (!drawWeaponVisual) {
        return;
    }

    if (!drawBehindCharacter) {
        drawWeaponVisualLayer();
    }

    if (weaponData.hasHandOverlay) {
        DrawTexturePro(texture, weaponData.handSource,
                       weaponData.handDestination, {0.0f, 0.0f}, 0.0f, WHITE);
    }
}

Vector2 Player::getCenter() const
{
    const Rectangle &bounds = boundsRef();
    return {bounds.x + bounds.width / 2.0f, bounds.y + bounds.height / 2.0f};
}

Vector2 Player::getWeaponOrigin() const
{
    const Rectangle &bounds = boundsRef();
    const float facingDirectionX = inputRef().facingX;
    float muzzleX = facingDirectionX > 0.0f ? bounds.x + bounds.width : bounds.x;
    return {muzzleX, bounds.y + bounds.height / 2.0f};
}

Vector2 Player::getAttachedWeaponOrigin(
    const WeaponVisualConfig& weaponVisual) const
{
    if (weaponVisual.texture.id == 0 || weaponVisual.texture.width <= 0 ||
        weaponVisual.texture.height <= 0) {
        return getWeaponOrigin();
    }

    const AnimationSelection animation = getAnimationSelection();
    if (!animation.holdsWeapon) {
        return getWeaponOrigin();
    }
    return getWeaponRenderData(weaponVisual, animation).muzzlePosition;
}

Vector2 Player::getAttachedWeaponDirection(
    const WeaponVisualConfig& weaponVisual) const
{
    if (weaponVisual.texture.id == 0 || weaponVisual.texture.width <= 0 ||
        weaponVisual.texture.height <= 0) {
        return getFacingDirection();
    }

    const AnimationSelection animation = getAnimationSelection();
    if (!animation.holdsWeapon) {
        return getFacingDirection();
    }
    return getWeaponRenderData(weaponVisual, animation).muzzleDirection;
}

bool Player::hasFallenOff(int screenHeight) const
{
    const Rectangle &bounds = boundsRef();
    return statusRef().alive && bounds.y > screenHeight;
}

void Player::bounceOnEnemy(float enemyTopY, bool extraJumpImpulse) {
    Rectangle &bounds = boundsRef();
    PlayerBody &body = bodyRef();
    bounds.y = enemyTopY - bounds.height;
    if (extraJumpImpulse) {
        body.velocityY = JUMP_FORCE * 0.75f; // Rebote hacia arriba estilo Mario
    } else {
        body.velocityY = 0.0f;               // Se queda apoyado como un bloque normal
        body.grounded = true;
    }
}

bool Player::takeDamage(int amount, float fromX){

    PlayerStatus &status = statusRef();
    Health &life = healthRef();

    if(!status.alive){
        return false;
    }

    if(isInvulnerable()){
        return false;
    }

    life.current -= amount;

    if(life.current <= 0){
        life.current = 0;
        status.alive = false;
        return true;
    }

    status.invulnerableTimer = INVULNERABLE_TIME;
    status.hurtTimer = HURT_TIME;

    PlayerBody &body = bodyRef();
    if(getCenter().x < fromX){
        body.knockbackX = -KNOCKBACK_SPEED;
    }else{
        body.knockbackX = KNOCKBACK_SPEED;
    }

    body.velocityY = KNOCKBACK_JUMP;
    body.grounded = false;

    return true;
}