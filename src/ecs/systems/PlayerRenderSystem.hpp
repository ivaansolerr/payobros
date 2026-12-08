#pragma once

#include "ecs/components/PlayerComponents.hpp"
#include "entities/WeaponAttachment.hpp"
#include <entt/entt.hpp>
#include <raylib.h>

// Dueño: jugador, visual (skins, animaciones, armas colgadas)
class PlayerRenderSystem {
public:
  static void ConnectCleanup(entt::registry &registry);
  static PlayerSkin LoadSkin(Color color);

  // Posición de la boca del arma y hacia dónde apunta. Sin weaponVisual (nullptr)
  // salen del borde del jugador y de hacia dónde mira.
  static Vector2 WeaponOrigin(const entt::registry &registry, entt::entity player,
                              const WeaponVisualConfig *weaponVisual);
  static Vector2 WeaponDirection(const entt::registry &registry, entt::entity player,
                                 const WeaponVisualConfig *weaponVisual);

  void Update(entt::registry &registry, float deltaTime);
  void Render(const entt::registry &registry, entt::entity player,
              const WeaponVisualConfig *weaponVisual);
};
