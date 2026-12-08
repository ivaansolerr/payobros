#include "Player.hpp"
#include "ecs/systems/PlayerRenderSystem.hpp"

using PlayerPhysics::HURT_TIME;
using PlayerPhysics::JUMP_FORCE;

void Player::init(entt::registry &registry, float x, float y, float width, float height,
                  PlayerKeys k, Color c)
{
    this->registry = &registry;
    entity = registry.create();
    registry.emplace<PlayerTag>(entity);
    registry.emplace<Bounds>(entity, Bounds{{x, y, width, height}});
    registry.emplace<Health>(entity, Health{MAX_HEALTH, MAX_HEALTH});
    registry.emplace<PlayerStatus>(entity);
    registry.emplace<PlayerControls>(entity, PlayerControls{k});
    registry.emplace<PlayerInput>(entity);
    registry.emplace<PlayerBody>(entity);
    registry.emplace<PlayerSkin>(entity, PlayerRenderSystem::LoadSkin(c));
    registry.emplace<PlayerAnimation>(entity);
}

void Player::update(float deltaTime)
{
    PlayerStatus &status = statusRef();
    if (!status.alive) return;

    if(status.invulnerableTimer > 0.0f){
        status.invulnerableTimer -= deltaTime;
    }

    if (status.hurtTimer > 0.0f) {
        status.hurtTimer -= deltaTime;
    }

    if (status.ropeDetachTimer > 0.0f) {
        status.ropeDetachTimer -= deltaTime;
    }
}

Vector2 Player::getCenter() const
{
    const Rectangle &bounds = boundsRef();
    return {bounds.x + bounds.width / 2.0f, bounds.y + bounds.height / 2.0f};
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
