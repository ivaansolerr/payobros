#pragma once
#include <raylib.h>
#include <vector>
#include <entt/entt.hpp>
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include "Rope.hpp"
#include "WeaponAttachment.hpp"

class Level;

enum class PlayerState {
    NORMAL,
    CLIMBING
};

class Player {
public:
    Player() = default;

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void init(entt::registry &registry, float x, float y, float width, float height,
              PlayerKeys keys, Color color);

    void update(float deltaTime);

    entt::entity getEntity() const { return entity; }

    Rectangle getBounds() const { return boundsRef(); }
    Vector2 getCenter() const;
    Vector2 getFacingDirection() const { return {inputRef().facingX, 0.0f}; }

    bool isAlive() const { return statusRef().alive; }
    void kill() { statusRef().alive = false; }

    int getHealth() const { return healthRef().current; }
    int getMaxHealth() const { return healthRef().max; }

    bool isInvulnerable() const { return statusRef().invulnerableTimer > 0.0f; }
    bool takeDamage(int amount,float fromX);

    bool hasFallenOff(int screenHeight) const;;

    bool isFalling() const { return bodyRef().velocityY > 0.0f; }
    void bounceOnEnemy(float enemyTopY, bool extraJumpImpulse = true);

    PlayerState getState() const { return isClimbing() ? PlayerState::CLIMBING : PlayerState::NORMAL; }
    bool isClimbing() const { return registry->all_of<Climbing>(entity); }

private:
    static constexpr int MAX_HEALTH = 3;
    static constexpr float INVULNERABLE_TIME = 1.0f;
    // Empuje al recibir daño
    static constexpr float KNOCKBACK_SPEED = 200.0f;
    static constexpr float KNOCKBACK_JUMP = -150.0f;

    entt::registry *registry = nullptr;
    entt::entity entity = entt::null;
    Rectangle &boundsRef() const { return registry->get<Bounds>(entity).rect; }
    Health &healthRef() const { return registry->get<Health>(entity); }
    PlayerStatus &statusRef() const { return registry->get<PlayerStatus>(entity); }
    PlayerInput &inputRef() const { return registry->get<PlayerInput>(entity); }
    PlayerBody &bodyRef() const { return registry->get<PlayerBody>(entity); }
};
