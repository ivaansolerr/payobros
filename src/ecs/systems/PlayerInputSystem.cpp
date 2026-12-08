#include "PlayerInputSystem.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include <raylib.h>

void PlayerInputSystem::Update(entt::registry &registry) {
  registry.view<const PlayerControls, PlayerInput, const PlayerStatus>().each(
      [](const PlayerControls &controls, PlayerInput &input, const PlayerStatus &status) {
        if (!status.alive) return;

        const PlayerKeys &keys = controls.keys;
        input.dirX = 0.0f;
        input.dirY = 0.0f;
        input.jumpRequested = false;

        if (keys.left >= 0 && IsKeyDown(keys.left))   input.dirX -= 1.0f;
        if (keys.right >= 0 && IsKeyDown(keys.right)) input.dirX += 1.0f;
        if (keys.up >= 0 && IsKeyDown(keys.up))       input.dirY += 1.0f;
        if (keys.down >= 0 && IsKeyDown(keys.down))   input.dirY -= 1.0f;

        if (input.dirX != 0.0f) {
          input.facingX = input.dirX > 0.0f ? 1.0f : -1.0f;
        }

        if (IsKeyPressed(keys.jump) ||
            (keys.jumpAlt >= 0 && IsKeyPressed(keys.jumpAlt))) {
          input.jumpRequested = true;
        }
      });
}
