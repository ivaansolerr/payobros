#pragma once

#include "ecs/components/WeaponComponents.hpp"
#include <entt/entt.hpp>
#include <vector>

// Dueño: nivel y colisiones (pisotón, daño, impactos de balas, recogidas)
class CollisionSystem {
public:
  // Pisar a un enemigo lo mata y hace rebotar; tocarlo de lado daña al jugador
  void PlayersVsEnemies(entt::registry &registry);

  // Destruye las cajas tocadas por un jugador vivo y devuelve su tipo de munición
  std::vector<AmmoType> CollectAmmo(entt::registry &registry);

  // Los enemigos dentro de un tajo activo del cuchillo mueren
  void MeleeHits(entt::registry &registry);

  // Las balas del jugador matan enemigos; las enemigas dañan al jugador
  void ProjectileHits(entt::registry &registry);
};
