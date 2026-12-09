#pragma once

#include "entities/CharacterSkin.hpp"
#include <entt/entt.hpp>
#include <raylib.h>

// Datos del arma equipada: mientras Weapon no sea ECS los pasa PlayState
struct HudWeaponInfo {
  const char *name = "";
  bool melee = false;  // el cuerpo a cuerpo no tiene munición
  int ammo = 0;
  int magazineCapacity = 0;
  int reserve = 0;  // balas del cargador extra
  float reloadProgress = 0.0f;  // 0..1 mientras recarga
  const char *reloadKey = "";   // tecla de recargar, para el aviso
  bool reloading = false;
  const Texture2D *icon = nullptr;      // dibujo del arma
  const Texture2D *ammoIcon = nullptr;  // bala (aceituna o guisante)
};

// Lo que el HUD enseña de un jugador
struct HudPlayerInfo {
  entt::entity player = entt::null;
  HudWeaponInfo weapon;
};

// Dueño: interfaz de partida.
// Jugador 1 a la izquierda, nivel y vidas en el centro, jugador 2 a la derecha.
class HudSystem {
public:
  void Load();
  void Unload();
  void Render(const entt::registry &registry, const HudPlayerInfo *players, int count,
              int screenWidth, int screenHeight, int level, int enemiesSpawned);

private:
  Texture2D heartFull = {};
  Texture2D heartEmpty = {};
  Texture2D portraits[CHARACTER_SKIN_COUNT] = {};

  const Texture2D &portraitOf(const entt::registry &registry, entt::entity player) const;
  void drawPlayerPanel(const entt::registry &registry, const HudPlayerInfo &info, int index,
                       Rectangle panel, float scale) const;
  void drawHearts(const entt::registry &registry, const HudPlayerInfo *players, int count,
                  float centerX, float top, float scale) const;
};
