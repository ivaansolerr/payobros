#pragma once

#include <entt/entt.hpp>

// Datos del arma equipada: mientras Weapon no sea ECS los pasa PlayState
struct HudWeaponInfo {
  const char *name = "";
  bool melee = false;  // el cuerpo a cuerpo no tiene munición
  int ammo = 0;
  int magazineCapacity = 0;
  bool reloading = false;
};

// Dueño: interfaz de partida (corazones, posición, arma, nivel, controles, aviso de victoria).
// player2 es entt::null con un jugador.
class HudSystem {
public:
  void Render(const entt::registry &registry, entt::entity player1, entt::entity player2,
              int numPlayers, int screenWidth, int level, int enemiesSpawned,
              const HudWeaponInfo &weapon);
};
