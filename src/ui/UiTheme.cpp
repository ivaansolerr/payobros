#include "UiTheme.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace UiTheme {
namespace {

constexpr int SPLAT_COUNT = 6;
constexpr int FONT_BASE_SIZE = 64;     // tamaño al que se rasteriza la fuente
constexpr float TEXT_SPACING = 1.0f;

struct Assets {
    Font font = {};
    bool ownsFont = false;
    Texture2D table = {};
    Texture2D tableBlur = {};
    Texture2D logo = {};
    Texture2D mayoWin = {};
    Texture2D splats[SPLAT_COUNT] = {};
    Texture2D paperCard = {};
    Texture2D paperTag = {};
    Texture2D tape = {};
};

Assets assets;

Texture2D loadUiTexture(const char* file)
{
    const char* path = TextFormat("src/assets/ui/%s", file);
    Texture2D texture = LoadTexture(path);
    if (texture.id == 0) {
        TraceLog(LOG_ERROR, "UI: no se pudo cargar %s", path);
    } else {
        // Casi todo se dibuja reducido: con mipmaps no salen dientes de sierra
        GenTextureMipmaps(&texture);
        SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    }
    return texture;
}

void unloadIfLoaded(Texture2D& texture)
{
    if (texture.id != 0) {
        UnloadTexture(texture);
        texture = {};
    }
}

Vector2 measure(const char* text, float fontSize)
{
    return MeasureTextEx(assets.font, text, fontSize, TEXT_SPACING);
}

// Texto con contorno: se pinta el contorno en varias direcciones y encima el relleno
void drawOutlined(const char* text, Vector2 position, float fontSize,
                  Color fill, Color outline, float thickness)
{
    constexpr int STEPS = 16;
    for (int i = 0; i < STEPS; ++i) {
        const float angle = 2.0f * PI * static_cast<float>(i) / STEPS;
        DrawTextEx(assets.font, text,
                   {position.x + std::cos(angle) * thickness,
                    position.y + std::sin(angle) * thickness},
                   fontSize, TEXT_SPACING, outline);
    }
    DrawTextEx(assets.font, text, position, fontSize, TEXT_SPACING, fill);
}

Rectangle fullSource(const Texture2D& texture)
{
    return {0.0f, 0.0f, static_cast<float>(texture.width),
            static_cast<float>(texture.height)};
}

}  // namespace

void load()
{
    // Latín básico + Latin-1 imprimible (acentos, ñ, ¡, ¿, ·); 127-159 son de control
    std::vector<int> codepoints;
    for (int c = 32; c <= 255; ++c) {
        if (c < 127 || c >= 160) {
            codepoints.push_back(c);
        }
    }
    assets.font = LoadFontEx("src/assets/ui/fonts/MayoFont.ttf", FONT_BASE_SIZE,
                             codepoints.data(),
                             static_cast<int>(codepoints.size()));
    assets.ownsFont = assets.font.texture.id != 0;
    if (assets.ownsFont) {
        GenTextureMipmaps(&assets.font.texture);
        SetTextureFilter(assets.font.texture, TEXTURE_FILTER_TRILINEAR);
    } else {
        TraceLog(LOG_ERROR, "UI: no se pudo cargar la fuente, se usa la de raylib");
        assets.font = GetFontDefault();
    }

    assets.table = loadUiTexture("table_bg.png");
    assets.tableBlur = loadUiTexture("table_bg_blur.png");
    assets.logo = loadUiTexture("logo_mayobros.png");
    assets.mayoWin = loadUiTexture("mayo_win.png");
    for (int i = 0; i < SPLAT_COUNT; ++i) {
        assets.splats[i] = loadUiTexture(TextFormat("splat_%d.png", i));
    }
    assets.paperCard = loadUiTexture("paper_card.png");
    assets.paperTag = loadUiTexture("paper_tag.png");
    assets.tape = loadUiTexture("tape.png");
}

void unload()
{
    if (assets.ownsFont) {
        UnloadFont(assets.font);
    }
    assets.font = {};
    assets.ownsFont = false;
    unloadIfLoaded(assets.table);
    unloadIfLoaded(assets.tableBlur);
    unloadIfLoaded(assets.logo);
    unloadIfLoaded(assets.mayoWin);
    for (Texture2D& splat : assets.splats) {
        unloadIfLoaded(splat);
    }
    unloadIfLoaded(assets.paperCard);
    unloadIfLoaded(assets.paperTag);
    unloadIfLoaded(assets.tape);
}

const Font& font() { return assets.font; }
const Texture2D& logo() { return assets.logo; }
const Texture2D& mayoWin() { return assets.mayoWin; }

const Texture2D& splatTexture(int splat)
{
    return assets.splats[((splat % SPLAT_COUNT) + SPLAT_COUNT) % SPLAT_COUNT];
}

void drawBackground(bool blurred)
{
    const Texture2D& texture = blurred ? assets.tableBlur : assets.table;
    const float sw = static_cast<float>(GetScreenWidth());
    const float sh = static_cast<float>(GetScreenHeight());
    if (texture.id == 0) {
        ClearBackground(Color{150, 96, 52, 255});
        return;
    }
    const float scale = std::max(sw / texture.width, sh / texture.height);
    const float w = texture.width * scale;
    const float h = texture.height * scale;
    DrawTexturePro(texture, fullSource(texture),
                   {(sw - w) * 0.5f, (sh - h) * 0.5f, w, h}, {0.0f, 0.0f},
                   0.0f, WHITE);
}

void drawLogo(float centerX, float y, float width)
{
    if (assets.logo.id == 0) {
        drawTitle("MAYOBROS", centerX, y, 60.0f);
        return;
    }
    const float height = width * assets.logo.height / assets.logo.width;
    DrawTexturePro(assets.logo, fullSource(assets.logo),
                   {centerX - width * 0.5f, y, width, height}, {0.0f, 0.0f},
                   0.0f, WHITE);
}

void drawShadow(const Texture2D& texture, Rectangle dest, float rotation)
{
    if (texture.id == 0) return;
    const Vector2 origin = {dest.width * 0.5f, dest.height * 0.5f};
    DrawTexturePro(texture, fullSource(texture),
                   {dest.x + origin.x + 3.0f, dest.y + origin.y + 5.0f,
                    dest.width, dest.height},
                   origin, rotation, Color{40, 20, 5, 80});
}

void drawSplatButton(Rectangle rec, const char* text, ButtonState state,
                     int splat, float fontSize)
{
    const Texture2D& texture = splatTexture(splat);
    const float grow = state == ButtonState::Hover ? 1.08f : 1.0f;
    const float w = rec.width * 1.18f * grow;
    const float h = rec.height * 1.45f * grow;
    const Rectangle dest = {rec.x + (rec.width - w) * 0.5f,
                            rec.y + (rec.height - h) * 0.5f, w, h};

    if (state == ButtonState::Selected && texture.id != 0) {
        // Halo azul detrás de la opción elegida
        const float gw = w * 1.08f;
        const float gh = h * 1.22f;
        DrawTexturePro(texture, fullSource(texture),
                       {rec.x + (rec.width - gw) * 0.5f,
                        rec.y + (rec.height - gh) * 0.5f, gw, gh},
                       {0.0f, 0.0f}, 0.0f, Color{60, 110, 230, 200});
    }
    drawShadow(texture, dest, 0.0f);

    Color tint = WHITE;
    Color textColor = BLUE_TEXT;
    if (state == ButtonState::Locked) {
        tint = Color{165, 162, 155, 255};
        textColor = Color{110, 106, 98, 255};
    } else if (state == ButtonState::Hover) {
        textColor = NAVY;
    }
    if (texture.id != 0) {
        DrawTexturePro(texture, fullSource(texture), dest, {0.0f, 0.0f}, 0.0f,
                       tint);
    } else {
        DrawRectangleRounded(dest, 0.5f, 8, Fade(CREAM, 0.9f));
    }

    drawTextCentered(text,
                     {rec.x + rec.width * 0.5f, rec.y + rec.height * 0.5f},
                     fontSize * grow, textColor);
}

void drawTitle(const char* text, float centerX, float y, float fontSize)
{
    const Vector2 size = measure(text, fontSize);
    const Vector2 position = {centerX - size.x * 0.5f, y};
    const float thickness = std::max(2.0f, fontSize * 0.09f);
    drawOutlined(text, {position.x + 3.0f, position.y + 5.0f}, fontSize, NAVY,
                 NAVY, thickness);
    drawOutlined(text, position, fontSize, CREAM, BLUE_TEXT, thickness);
}

void drawLabel(const char* text, float centerX, float y, float fontSize)
{
    const Vector2 size = measure(text, fontSize);
    drawOutlined(text, {centerX - size.x * 0.5f, y}, fontSize, CREAM,
                 Color{70, 38, 14, 255}, std::max(1.5f, fontSize * 0.14f));
}

void drawTextCentered(const char* text, Vector2 center, float fontSize,
                      Color color, float rotation)
{
    const Vector2 size = measure(text, fontSize);
    DrawTextPro(assets.font, text, center, {size.x * 0.5f, size.y * 0.5f},
                rotation, fontSize, TEXT_SPACING, color);
}

void drawTextureCentered(const Texture2D& texture, Vector2 center,
                         Vector2 size, float rotation, Color tint)
{
    if (texture.id == 0) return;
    DrawTexturePro(texture, fullSource(texture),
                   {center.x, center.y, size.x, size.y},
                   {size.x * 0.5f, size.y * 0.5f}, rotation, tint);
}

void drawTag(Rectangle rec, const char* text, const Texture2D* icon)
{
    constexpr float rotation = -3.0f;
    drawShadow(assets.paperTag, rec, rotation);
    const Vector2 center = {rec.x + rec.width * 0.5f, rec.y + rec.height * 0.5f};
    drawTextureCentered(assets.paperTag, center, {rec.width, rec.height},
                        rotation);

    float textLeft = rec.x + 10.0f;
    if (icon != nullptr && icon->id != 0) {
        const float ih = rec.height - 8.0f;
        const float iw = ih * icon->width / icon->height;
        drawTextureCentered(*icon, {rec.x + 10.0f + iw * 0.5f, center.y},
                            {iw, ih}, rotation);
        textLeft = rec.x + 16.0f + iw;
    }
    const float textCenterX = (textLeft + rec.x + rec.width - 6.0f) * 0.5f;
    drawTextCentered(text, {textCenterX, center.y}, 16.0f, BROWN_TEXT,
                     rotation);
    drawTape({rec.x + 6.0f, rec.y + 2.0f}, -8.0f);
}

void drawPaperTag(Rectangle rec, float rotation)
{
    drawShadow(assets.paperTag, rec, rotation);
    drawTextureCentered(assets.paperTag,
                        {rec.x + rec.width * 0.5f, rec.y + rec.height * 0.5f},
                        {rec.width, rec.height}, rotation);
}

void drawText(const char* text, Vector2 position, float fontSize, Color color)
{
    DrawTextEx(assets.font, text, position, fontSize, TEXT_SPACING, color);
}

float textWidth(const char* text, float fontSize)
{
    return measure(text, fontSize).x;
}

void drawPaperCard(Rectangle rec, float rotation)
{
    drawShadow(assets.paperCard, rec, rotation);
    drawTextureCentered(assets.paperCard,
                        {rec.x + rec.width * 0.5f, rec.y + rec.height * 0.5f},
                        {rec.width, rec.height}, rotation);
}

void drawTape(Vector2 center, float rotation)
{
    drawTextureCentered(assets.tape, center, {44.0f, 18.0f}, rotation);
}

void drawCheck(Vector2 center, float radius)
{
    DrawCircleV(center, radius + 2.0f, Color{25, 80, 25, 255});
    DrawCircleV(center, radius, Color{60, 150, 60, 255});
    const float s = radius / 11.0f;
    DrawLineEx({center.x - 5.0f * s, center.y}, {center.x - 1.0f * s, center.y + 5.0f * s},
               3.0f * s, WHITE);
    DrawLineEx({center.x - 1.0f * s, center.y + 5.0f * s},
               {center.x + 6.0f * s, center.y - 5.0f * s}, 3.0f * s, WHITE);
}

}  // namespace UiTheme
