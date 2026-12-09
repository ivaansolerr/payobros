#include "core/AssetManager.hpp"
#include "HudSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include "ui/UiTheme.hpp"
#include <algorithm>
#include <string>

namespace {
Texture2D loadSmooth(const std::string &path) {
  Texture2D texture = AssetManager::instance().texture(path.c_str());
  if (texture.id == 0) {
    TraceLog(LOG_ERROR, "HUD: no se pudo cargar %s", path.c_str());
    return texture;
  }
  // Se dibujan reducidas: con mipmaps no salen dientes de sierra
  GenTextureMipmaps(&texture);
  SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
  return texture;
}

// Cabeza del personaje (mitad superior del retrato), con la parte izquierda en x
float drawHead(const Texture2D &face, float x, float centerY, float height, Color tint) {
  if (face.id == 0) return 0.0f;
  const Rectangle src = {0.0f, 0.0f, static_cast<float>(face.width), face.height * 0.5f};
  const float width = height * src.width / src.height;
  DrawTexturePro(face, src, {x, centerY - height / 2.0f, width, height}, {0, 0}, 0.0f, tint);
  return width;
}

// Texto crema con contorno fino, alineado a la izquierda
void drawSmallText(const char *text, float x, float y, float size) {
  const float w = UiTheme::textWidth(text, size);
  UiTheme::drawLabel(text, x + w / 2.0f, y, size);
}

}  // namespace

void HudSystem::Load() {
  heartFull = loadSmooth("src/assets/ui/heart_full.png");
  heartEmpty = loadSmooth("src/assets/ui/heart_empty.png");
  for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
    const std::string folder = std::string("src/assets/characters/") +
                               CHARACTER_SKINS[i].folder + "/" + CHARACTER_SKINS[i].prefix;
    std::string path = folder + "_portrait.png";
    if (!AssetManager::instance().exists(path.c_str())) path = folder + "_idle.png";
    portraits[i] = loadSmooth(path);
  }
}

void HudSystem::Unload() {
  for (Texture2D *texture : {&heartFull, &heartEmpty}) {
    if (texture->id != 0) AssetManager::release(*texture);
    *texture = {};
  }
  for (Texture2D &portrait : portraits) {
    if (portrait.id != 0) AssetManager::release(portrait);
    portrait = {};
  }
}

const Texture2D &HudSystem::portraitOf(const entt::registry &registry,
                                       entt::entity player) const {
  const CharacterSkin skin = registry.get<PlayerSkin>(player).character;
  for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
    if (CHARACTER_SKINS[i].skin == skin) return portraits[i];
  }
  return portraits[0];
}

void HudSystem::drawPlayerPanel(const entt::registry &registry, const HudPlayerInfo &info,
                                int index, Rectangle panel, float scale) const {
  // Línea principal: cabeza · arma · balas puestas (número + barra) · cargador extra.
  // Debajo, un aviso corto que explica qué se puede hacer (recargar, recargando, sin balas).
  // J1 se alinea a la izquierda y J2 a la derecha.
  const bool alive = registry.get<PlayerStatus>(info.player).alive;
  const HudWeaponInfo &weapon = info.weapon;
  const bool gun = alive && !weapon.melee;
  const float cy = panel.y + panel.height / 2.0f;
  const float headH = 26.0f * scale;
  const float bigText = 17.0f * scale;
  const float smallText = 12.0f * scale;
  const float gap = 6.0f * scale;
  const Texture2D &face = portraitOf(registry, info.player);

  // Anchos de cada pieza para colocar la franja
  float iconW = 0.0f, iconH = 0.0f;
  if (alive && weapon.icon != nullptr && weapon.icon->id != 0) {
    const float boxW = 30.0f * scale, boxH = 17.0f * scale;
    const float aspect = static_cast<float>(weapon.icon->width) / weapon.icon->height;
    iconH = std::min(boxH, boxW / aspect);
    iconW = iconH * aspect;
  }
  const float headW = face.id != 0 ? headH * face.width / (face.height * 0.5f) : 0.0f;
  const std::string ammoText = gun ? std::to_string(weapon.ammo) : (alive ? "" : "K.O.");
  const std::string extraText = "+" + std::to_string(weapon.reserve);
  const float ammoW = UiTheme::textWidth("20", bigText);  // ancho fijo: no baila al disparar
  const float barW = 34.0f * scale;
  const float magW = 9.0f * scale, magH = 17.0f * scale;
  const float extraW = UiTheme::textWidth("+20", smallText);

  float total = headW;
  if (iconW > 0) total += gap + iconW;
  if (gun) {
    total += gap + ammoW + 4.0f * scale + barW + gap * 2 + magW + 4.0f * scale + extraW;
  } else if (!ammoText.empty()) {
    total += gap + UiTheme::textWidth(ammoText.c_str(), bigText);
  }

  // Franja oscura translúcida para que se lea sobre cualquier fondo
  const float padX = 8.0f * scale;
  const float left = index == 0 ? panel.x : panel.x + panel.width - total - 2 * padX;
  DrawRectangleRounded({left, panel.y, total + 2 * padX, panel.height}, 0.5f, 8,
                       Color{40, 22, 10, 90});

  float x = left + padX;
  x += drawHead(face, x, cy, headH, alive ? WHITE : Color{110, 110, 110, 220}) + gap;
  if (iconW > 0) {
    UiTheme::drawTextureCentered(*weapon.icon, {x + iconW / 2.0f, cy}, {iconW, iconH});
    x += iconW + gap;
  }
  if (!gun) {
    if (!ammoText.empty()) drawSmallText(ammoText.c_str(), x, cy - bigText * 0.55f, bigText);
    return;
  }

  const Color cream = UiTheme::CREAM;
  const Color outline = {70, 38, 14, 255};
  const Color empty = {70, 45, 30, 160};
  const Color warn = {230, 70, 50, 255};
  const int cap = std::max(1, weapon.magazineCapacity);

  // Balas en el arma: número grande (rojo si está vacía) y barra del cargador puesto.
  // Mientras recarga la barra se llena con el progreso.
  const std::string &n = ammoText;
  const float nW = UiTheme::textWidth(n.c_str(), bigText);
  if (weapon.ammo == 0 && !weapon.reloading) {
    const Vector2 at = {x + ammoW - nW, cy - bigText * 0.55f};
    UiTheme::drawText(n.c_str(), {at.x + 1.5f, at.y + 1.5f}, bigText, outline);
    UiTheme::drawText(n.c_str(), at, bigText, warn);
  } else {
    drawSmallText(n.c_str(), x + ammoW - nW, cy - bigText * 0.55f, bigText);
  }
  x += ammoW + 4.0f * scale;
  const Rectangle bar = {x, cy - 4.0f * scale, barW, 8.0f * scale};
  DrawRectangleRounded(bar, 1.0f, 6, empty);
  const float fill = weapon.reloading ? weapon.reloadProgress
                                      : static_cast<float>(weapon.ammo) / cap;
  if (fill > 0.0f) {
    DrawRectangleRounded({bar.x, bar.y, bar.width * fill, bar.height}, 1.0f, 6,
                         weapon.reloading ? Color{150, 200, 120, 255} : cream);
  }
  DrawRectangleRoundedLinesEx(bar, 1.0f, 6, 1.5f, outline);
  x += barW + gap * 2;

  // Cargador extra: cargador dibujado que se vacía, con sus balas al lado
  const Rectangle mag = {x, cy - magH / 2.0f, magW, magH};
  DrawRectangleRounded(mag, 0.3f, 4, empty);
  const float magFill = static_cast<float>(weapon.reserve) / cap;
  if (magFill > 0.0f) {
    const float h = (magH - 2.0f * scale) * magFill;
    DrawRectangleRounded({mag.x + 1.0f * scale, mag.y + magH - 1.0f * scale - h,
                          magW - 2.0f * scale, h},
                         0.3f, 4, Color{230, 190, 90, 255});
  }
  DrawRectangleRoundedLinesEx(mag, 0.3f, 4, 1.5f, outline);
  x += magW + 4.0f * scale;
  drawSmallText(extraText.c_str(), x, cy - smallText * 0.55f, smallText);

  // Aviso bajo la franja
  std::string hint;
  bool urgent = false;
  if (weapon.reloading) {
    hint = "Recargando...";
  } else if (weapon.ammo == 0 && weapon.reserve == 0) {
    hint = "Sin balas: coge una caja";
    urgent = true;
  } else if (weapon.ammo < cap && weapon.reserve > 0) {
    const int moved = std::min(cap - weapon.ammo, weapon.reserve);
    hint = std::string(weapon.reloadKey) + ": recargar (+" + std::to_string(moved) + ")";
    urgent = weapon.ammo == 0;
  } else if (weapon.reserve < cap) {
    hint = "Caja: llena el extra";
  }
  if (!hint.empty()) {
    // Pastilla oscura con texto plano: con contorno no se lee a este tamaño
    const float hintSize = 13.0f * scale;
    const float hw = UiTheme::textWidth(hint.c_str(), hintSize);
    const float hp = 6.0f * scale;
    const float hy = panel.y + panel.height + 3.0f * scale;
    const float hx = index == 0 ? left : left + total + 2 * padX - hw - 2 * hp;
    DrawRectangleRounded({hx, hy, hw + 2 * hp, hintSize + 4.0f * scale}, 0.5f, 8,
                         urgent ? Color{120, 20, 16, 170} : Color{40, 22, 10, 140});
    UiTheme::drawText(hint.c_str(), {hx + hp, hy + 2.0f * scale}, hintSize,
                      urgent ? Color{255, 225, 210, 255} : cream);
  }
}

void HudSystem::drawHearts(const entt::registry &registry, const HudPlayerInfo *players,
                           int count, float centerX, float top, float scale) const {
  const float heartW = 18.0f * scale;
  const float heartH = heartW * (heartFull.id != 0 ? static_cast<float>(heartFull.height) /
                                                         heartFull.width
                                                   : 0.9f);
  const float gap = 2.0f * scale;
  const float rowH = heartH + 4.0f * scale;

  for (int p = 0; p < count; ++p) {
    const Health &life = registry.get<Health>(players[p].player);
    const float heartsW = life.max * heartW + (life.max - 1) * gap;
    // Con dos jugadores cada fila lleva delante la cara de su personaje
    const float faceW = count > 1 ? heartH * 0.75f : 0.0f;
    const float faceGap = count > 1 ? 6.0f * scale : 0.0f;
    float x = centerX - (heartsW + faceW + faceGap) / 2.0f;
    const float cy = top + p * rowH + heartH / 2.0f;
    if (count > 1) {
      const Texture2D &face = portraitOf(registry, players[p].player);
      if (face.id != 0) {
        // Solo la cabeza: la mitad superior del retrato
        const Rectangle src = {0.0f, 0.0f, static_cast<float>(face.width),
                               face.height * 0.5f};
        const float h = heartH * 1.05f;
        const float w = h * src.width / src.height;
        DrawTexturePro(face, src, {x + faceW / 2.0f - w / 2.0f, cy - h / 2.0f, w, h}, {0, 0},
                       0.0f, WHITE);
      }
      x += faceW + faceGap;
    }
    for (int i = 0; i < life.max; ++i) {
      const Texture2D &heart = i < life.current ? heartFull : heartEmpty;
      UiTheme::drawTextureCentered(heart, {x + heartW / 2.0f, cy}, {heartW, heartH});
      x += heartW + gap;
    }
  }
}

void HudSystem::Render(const entt::registry &registry, const HudPlayerInfo *players,
                       int count, int screenWidth, int screenHeight, int level,
                       int enemiesSpawned) {
  // Diseño pensado para 960x640: todo se escala con el alto de la ventana
  const float scale = screenHeight / 640.0f;
  const float sw = static_cast<float>(screenWidth);
  const float margin = 8.0f * scale;
  const float rowH = 32.0f * scale;

  for (int p = 0; p < count && p < 2; ++p) {
    drawPlayerPanel(registry, players[p], p, {margin, margin, sw - 2 * margin, rowH}, scale);
  }

  // Centro: nivel y vidas
  UiTheme::drawLabel(TextFormat("NIVEL %d", level), sw / 2.0f, 6.0f * scale, 14.0f * scale);
  drawHearts(registry, players, count, sw / 2.0f, 26.0f * scale, scale);

  if (enemiesSpawned > 0 && registry.view<EnemyTag>().empty()) {
    UiTheme::drawLabel("¡ENEMIGOS DERROTADOS!", sw / 2.0f, 80.0f * scale, 16.0f * scale);
  }
}
