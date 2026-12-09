#pragma once

#include <raylib.h>

// Estética común de las pantallas (menú, aspectos, pausa y victoria):
// mesa de cocina de fondo, botones con forma de mancha de mayonesa, papel
// pegado con celo y la tipografía del juego.
// Se carga una vez después de InitWindow y se libera antes de CloseWindow.
namespace UiTheme {

enum class ButtonState { Normal, Hover, Selected, Locked };

void load();
void unload();

const Font& font();
const Texture2D& logo();
const Texture2D& mayoWin();

// Fondo de mesa a pantalla completa (recorta para cubrir sin deformar)
void drawBackground(bool blurred = false);

// Logo centrado en centerX con la parte superior en y
void drawLogo(float centerX, float y, float width);

// Mancha de mayonesa con el texto centrado. `rec` es la zona clicable; la
// mancha se dibuja algo más grande alrededor. `splat` elige una de las 6 formas.
void drawSplatButton(Rectangle rec, const char* text, ButtonState state,
                     int splat, float fontSize);

// Título crema con borde azul y sombra, centrado en centerX
void drawTitle(const char* text, float centerX, float y, float fontSize);

// Texto crema con borde marrón, centrado en centerX (subtítulos e indicaciones)
void drawLabel(const char* text, float centerX, float y, float fontSize);

// Texto centrado en `center` y girado `rotation` grados
void drawTextCentered(const char* text, Vector2 center, float fontSize,
                      Color color, float rotation = 0.0f);

// Textura de `size` píxeles centrada en `center` y girada `rotation` grados
void drawTextureCentered(const Texture2D& texture, Vector2 center,
                         Vector2 size, float rotation = 0.0f,
                         Color tint = WHITE);

// Etiqueta de papel con celo; icon (opcional) a la izquierda del texto
void drawTag(Rectangle rec, const char* text, const Texture2D* icon = nullptr);

// Papel de etiqueta sin texto (paneles del HUD), girado `rotation` grados
void drawPaperTag(Rectangle rec, float rotation);

// Texto con la tipografía del juego alineado a la izquierda en `position`
void drawText(const char* text, Vector2 position, float fontSize, Color color);

// Ancho del texto con la tipografía del juego
float textWidth(const char* text, float fontSize);

// Ficha de receta de papel girada `rotation` grados alrededor de su centro
void drawPaperCard(Rectangle rec, float rotation);

// Trozo de celo centrado en `center`
void drawTape(Vector2 center, float rotation);

// Marca verde de nivel completado
void drawCheck(Vector2 center, float radius);

// Sombra suave de una textura (para que el papel y las manchas no floten)
void drawShadow(const Texture2D& texture, Rectangle dest, float rotation);

// Mancha `splat` estirada a `dest` (sin texto ni estado)
const Texture2D& splatTexture(int splat);

// Colores de la paleta
inline constexpr Color BLUE_TEXT = {28, 58, 160, 255};
inline constexpr Color NAVY = {14, 28, 80, 255};
inline constexpr Color CREAM = {255, 248, 225, 255};
inline constexpr Color BROWN_TEXT = {90, 62, 36, 255};

}  // namespace UiTheme
