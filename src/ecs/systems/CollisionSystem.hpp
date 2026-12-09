#pragma once

#include "ecs/components/WeaponComponents.hpp"
#include <entt/entt.hpp>
#include <functional>
#include <vector>

// Dueño: nivel y colisiones (pisotón, daño, impactos de balas, recogidas)
class CollisionSystem {
public:
  // Pisar a un enemigo lo mata y hace rebotar; tocarlo de lado daña al jugador
  void PlayersVsEnemies(entt::registry &registry);

  // Destruye las cajas tocadas por un jugador vivo y devuelve su tipo de munición
  // Un jugador vivo que toca una caja la coge solo si `take(jugador, tipo)` devuelve true
  void CollectAmmo(entt::registry &registry,
                   const std::function<bool(entt::entity, AmmoType)> &take);

  // Los enemigos dentro de un tajo activo del cuchillo mueren
  void MeleeHits(entt::registry &registry);

  // Las balas del jugador matan enemigos; las enemigas dañan al jugador
  void ProjectileHits(entt::registry &registry);
};
