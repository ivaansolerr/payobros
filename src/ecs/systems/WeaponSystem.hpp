#pragma once

#include "ecs/components/GunComponents.hpp"
#include "ecs/components/WeaponComponents.hpp"
#include "levels/Level.hpp"
#include <entt/entt.hpp>
#include <raylib.h>

// Dueño: armas (armas de fuego, proyectiles, cuchillo, cajas de munición)
class WeaponSystem {
public:
  static void ConnectCleanup(entt::registry &registry);
  static entt::entity Spawn(entt::registry &registry, b2World &world,
                            Vector2 origin, Vector2 direction,
                            const ProjectileConfig &config,
                            ProjectileOwner owner);
  static entt::entity CreateGun(entt::registry &registry, const WeaponConfig &config);
  // Dispara si hay munición y no está recargando. No mira cadencia.
  static bool Shoot(entt::registry &registry, entt::entity gun, b2World &world,
                    Vector2 origin, Vector2 direction);
  // Dispara si se pulsa el gatillo y respeta cadencia y recarga
  static void TryFire(entt::registry &registry, entt::entity gun, b2World &world,
                      Vector2 origin, Vector2 direction, bool trigger);
  static void Reload(entt::registry &registry, entt::entity gun);
  // Llena el cargador extra (caja de munición)
  static void Refill(entt::registry &registry, entt::entity gun);
  // false si el cargador extra ya está lleno
  static bool CanRefill(const entt::registry &registry, entt::entity gun);
  void UpdateGuns(entt::registry &registry, float deltaTime);
  void Update(entt::registry &registry, float deltaTime, const Level &level, Rectangle cameraView);
  void Render(const entt::registry &registry);
  void RenderPickups(const entt::registry &registry, const Level &level);
  // Actualiza un cuchillo (cada jugador tiene el suyo) pegado a su dueño
  void UpdateMelee(entt::registry &registry, entt::entity knife, float deltaTime,
                   Rectangle ownerBounds, float ownerFacingX);
  void RenderMelee(const entt::registry &registry);
  // Giro del cuchillo en la mano según el ataque (grados)
  static float KnifeSwingDegrees(const entt::registry &registry, entt::entity knife);
};
