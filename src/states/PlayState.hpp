#pragma once
#include "core/GameState.hpp"
#include "entities/Rope.hpp"
#include "ecs/components/GunComponents.hpp"
#include "levels/Level.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/systems/ClimbSystem.hpp"
#include "ecs/systems/HudSystem.hpp"
#include "ecs/systems/CollisionSystem.hpp"
#include "ecs/systems/EnemySystem.hpp"
#include "ecs/systems/PlayerInputSystem.hpp"
#include "ecs/systems/PlayerRenderSystem.hpp"
#include "ecs/systems/PlayerSystem.hpp"
#include "ecs/systems/RenderSystem.hpp"
#include "ecs/systems/WeaponSystem.hpp"
#include <entt/entt.hpp>
#include <box2d/box2d.h>
#include <raylib.h>
#include <vector>

// Arma que tiene equipada el jugador 1
enum class WeaponType { Straight, Bouncing, Knife };

struct WeaponVisualEntry {
    WeaponType type;
    WeaponVisualConfig visual;
};

class PlayState : public GameState
{
public:
    // explicit -> Evita conversiones implícitas
    // previene de cambios de estado implicitos indeseados al pasar parametros a stateMachine
    explicit PlayState(int numPlayers = 1, int level = 1);
    ~PlayState() override;

    void init() override;
    void handleInput() override;
    void update(float deltaTime) override;
    void render() override;

    void pause() override {}
    void resume() override {}

private:
    b2World physicsWorld;

    // ECS: va DESPUÉS de physicsWorld. Los miembros se destruyen en orden inverso
    // y los componentes que guarden un b2Body* necesitan que el mundo siga vivo.
    entt::registry registry;
    EnemySystem enemySystem;
    PlayerSystem playerSystem;
    PlayerInputSystem playerInputSystem;
    ClimbSystem climbSystem;
    WeaponSystem weaponSystem;
    CollisionSystem collisionSystem;
    RenderSystem renderSystem;
    PlayerRenderSystem playerRenderSystem;
    HudSystem hudSystem;

    float physicsAccumulator = 0.0f;
    int numPlayers = 1;
    int currentLevel = 1;

    entt::entity player1 = entt::null;
    entt::entity player2 = entt::null;

    bool isAlive(entt::entity player) const;
    Rectangle boundsOf(entt::entity player) const;
    Vector2 centerOf(entt::entity player) const;
    int enemiesSpawned = 0;
    entt::entity straightGun = entt::null;   // lanza-olivas
    entt::entity bouncingGun = entt::null;   // lanza-guisantes
    entt::entity enemyGun = entt::null;
    entt::entity selectedGun = entt::null;
    Texture2D oliveBulletTexture = {};  // bala del lanza-olivas
    Texture2D peaBulletTexture = {};    // bala del lanza-guisantes
    Level level;
    Texture2D background = {};          // fondo con parallax
    float backgroundParallax = 0.3f;    // 0 = fijo en pantalla, 1 = pegado al nivel

    // Cuerdas dibujadas como utensilios colgados: gancho + mango repetido + cabeza
    struct UtensilSprite {
        Texture2D hook = {};
        Texture2D handle = {};
        Texture2D head = {};
    };
    static constexpr int UTENSIL_COUNT = 4;
    UtensilSprite utensils[UTENSIL_COUNT];
    void loadUtensils();
    void unloadUtensils();
    void drawRope(const Rope& rope) const;
    // Añadir aquí el arte y las proporciones; Player se ocupa del renderizado.
    std::vector<WeaponVisualEntry> weaponVisuals = {
        // Lanza-olivas: tarro de aceitunas como tambor, cañón horizontal
        {WeaponType::Straight,
         WeaponVisualConfig{
             "src/assets/weapons/olive_blaster.png",
             0.38f,
             {0.17f, 0.75f},   // empuñadura
             {0.70f, 0.29f},   // base del cañón
             {0.97f, 0.29f}    // boca
         }},
        // Lanza-guisantes: depósito de guisantes y boca de embudo
        {WeaponType::Bouncing,
         WeaponVisualConfig{
             "src/assets/weapons/pea_blaster.png",
             0.45f,
             {0.15f, 0.80f},
             {0.55f, 0.59f},
             {0.97f, 0.59f}
         }},
        // Cuchillo de carnicero: se agarra por el mango y la hoja apunta hacia delante
        {WeaponType::Knife,
         WeaponVisualConfig{
             "src/assets/weapons/cleaver_rest.png",
             0.6f,
             {0.18f, 0.35f},
             {0.42f, 0.33f},
             {0.97f, 0.33f}
         }}
    };
    Camera2D camera = { 0 }; // scroll lateral
    float baseZoomMultiplier = 1.25f; // > 1.0f acerca la cámara, < 1.0f la aleja
    int lastScreenWidth = 0;          // último tamaño de ventana ya aplicado a la cámara
    int lastScreenHeight = 0;

    WeaponType currentWeapon = WeaponType::Straight;
    float knifeSwingDegrees() const;  // giro del cuchillo en la mano según el ataque
    bool gameOver = false;  // la pantalla de Game Over ya está apilada encima

    void updateViewportIfNeeded();  // recalcula zoom y offset solo si la ventana cambió de tamaño
    void clampCamera();             // mantiene la vista dentro del mapa

    WeaponVisualConfig* getWeaponVisual(WeaponType type);
    const WeaponVisualConfig* getWeaponVisual(WeaponType type) const;
};
