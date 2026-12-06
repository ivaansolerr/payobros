#include "RenderSystem.hpp"
#include "ecs/components/Components.hpp"
#include <raylib.h>

void RenderSystem::Render(const entt::registry &registry) {
  // Depuración: contorno de todo lo que tenga posición y tamaño.
  // Cuando cada área tenga su propio dibujo, esto se podrá quitar.
  registry.view<const Bounds>().each([](const Bounds &bounds) {
    DrawRectangleLinesEx(bounds.rect, 2.0f, MAGENTA);
  });
}
