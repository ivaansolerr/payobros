#include "HudSystem.hpp"
#include "ecs/components/Components.hpp"
#include "ecs/components/PlayerComponents.hpp"
#include "ui/UiTheme.hpp"
#include <algorithm>
#include <string>

namespace {
Texture2D loadSmooth(const std::string &path) {
  Texture2D texture = LoadTexture(path.c_str());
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
    if (!FileExists(path.c_str())) path = folder + "_idle.png";
    portraits[i] = loadSmooth(path);
  }
}

void HudSystem::Unload() {
  for (Texture2D *texture : {&heartFull, &heartEmpty}) {
    if (texture->id != 0) UnloadTexture(*texture);
    *texture = {};
  }
  for (Texture2D &portrait : portraits) {
    if (portrait.id != 0) UnloadTexture(portrait);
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
  // Una sola línea: cabeza · arma · munición. J1 alineado a la izquierda y J2 a la derecha.
  const bool alive = registry.get<PlayerStatus>(info.player).alive;
  const HudWeaponInfo &weapon = info.weapon;
  const float cy = panel.y + panel.height / 2.0f;
  const float headH = 26.0f * scale;
  const float textSize = 15.0f * scale;
  const float gap = 6.0f * scale;
  const Texture2D &face = portraitOf(registry, info.player);

  const char *ammo = !alive          ? "K.O."
                   : weapon.melee    ? ""
                   : weapon.reloading ? "..."
                                      : TextFormat("%d/%d", weapon.ammo, weapon.magazineCapacity);
  std::string ammoText = ammo;  // TextFormat reutiliza su búfer

  float iconW = 0.0f, iconH = 0.0f;
  if (alive && weapon.icon != nullptr && weapon.icon->id != 0) {
    const float boxW = 30.0f * scale, boxH = 17.0f * scale;
    const float aspect = static_cast<float>(weapon.icon->width) / weapon.icon->height;
    iconH = std::min(boxH, boxW / aspect);
    iconW = iconH * aspect;
  }
  const float headW = face.id != 0 ? headH * face.width / (face.height * 0.5f) : 0.0f;
  const float textW = ammoText.empty() ? 0.0f : UiTheme::textWidth(ammoText.c_str(), textSize);
  const float total = headW + (iconW > 0 ? gap + iconW : 0) + (textW > 0 ? gap + textW : 0);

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
  if (textW > 0) {
    drawSmallText(ammoText.c_str(), x, cy - textSize * 0.55f, textSize);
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
