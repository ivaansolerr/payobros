#include "core/AssetManager.hpp"
#include "RenderSystem.hpp"
#include <algorithm>

void RenderSystem::LoadTextures()
{
  // El id de la cuerda elige el utensilio: 1 espátula, 2 cucharón, 3 espumadera, 4 cortapizzas
  static const char* names[UTENSIL_COUNT] = {
      "espatula", "cucharon", "espumadera", "cortapizzas"};
  for (int i = 0; i < UTENSIL_COUNT; i++) {
    UtensilSprite& u = utensils[i];
    if (u.hook.id != 0) continue;  // ya cargado
    u.hook = AssetManager::instance().texture(TextFormat("src/assets/utensils/%s_hook.png", names[i]));
    u.handle = AssetManager::instance().texture(TextFormat("src/assets/utensils/%s_handle.png", names[i]));
    u.head = AssetManager::instance().texture(TextFormat("src/assets/utensils/%s_head.png", names[i]));
  }
}

void RenderSystem::UnloadTextures()
{
  for (UtensilSprite& u : utensils) {
    if (u.hook.id != 0) AssetManager::release(u.hook);
    if (u.handle.id != 0) AssetManager::release(u.handle);
    if (u.head.id != 0) AssetManager::release(u.head);
    u = {};
  }
}

void RenderSystem::drawRope(const Rope& rope) const
{
  const int index = ((rope.id - 1) % UTENSIL_COUNT + UTENSIL_COUNT) % UTENSIL_COUNT;
  const UtensilSprite& u = utensils[index];
  if (u.hook.id == 0 || u.handle.id == 0 || u.head.id == 0) {
    // Sin texturas: la cuerda de siempre
    DrawLineEx(rope.topPoint, rope.bottomPoint, 5.0f, BROWN);
    DrawCircleV(rope.topPoint, 4.0f, DARKBROWN);
    DrawCircleV(rope.bottomPoint, 4.0f, DARKBROWN);
    return;
  }

  // Las tres piezas comparten ancho y están centradas en el eje del mango
  const float x = rope.topPoint.x;
  const float top = rope.topPoint.y;
  const float bottom = rope.bottomPoint.y;
  const float headY = std::max(top, bottom - u.head.height);

  // Mango: se repite la tira desde debajo del gancho hasta la cabeza
  float y = top + u.hook.height;
  while (y < headY) {
    const float h = std::min(static_cast<float>(u.handle.height), headY - y);
    DrawTextureRec(u.handle, {0.0f, 0.0f, static_cast<float>(u.handle.width), h},
                   {x - u.handle.width / 2.0f, y}, WHITE);
    y += h;
  }
  DrawTextureV(u.head, {x - u.head.width / 2.0f, headY}, WHITE);

  // Barra de la pared de la que cuelga el gancho (con dos soportes)
  const float barHalf = 26.0f;
  const float barY = top + 2.0f;
  DrawRectangleRounded({x - barHalf, barY - 3.0f, barHalf * 2.0f, 6.0f}, 1.0f, 4,
                       Color{170, 174, 180, 255});
  DrawRectangle(static_cast<int>(x - barHalf + 2), static_cast<int>(barY - 2),
                static_cast<int>(barHalf * 2 - 4), 2, Color{225, 228, 232, 255});
  DrawRectangleRounded({x - barHalf - 3.0f, barY - 6.0f, 6.0f, 12.0f}, 0.5f, 4,
                       Color{110, 114, 120, 255});
  DrawRectangleRounded({x + barHalf - 3.0f, barY - 6.0f, 6.0f, 12.0f}, 0.5f, 4,
                       Color{110, 114, 120, 255});
  DrawTextureV(u.hook, {x - u.hook.width / 2.0f, top}, WHITE);
}

void RenderSystem::Render(const entt::registry &registry) {
  for (auto ropeEntity : registry.view<const Rope>()) {
    drawRope(registry.get<Rope>(ropeEntity));
  }
}
