#include "GameOverState.hpp"
#include "PlayState.hpp"
#include "core/StateMachine.hpp"
#include "entities/CharacterSkin.hpp"
#include "ui/UiTheme.hpp"
#include <cmath>

GameOverState::GameOverState(int level, int numPlayers)
    : currentLevel(level), numPlayers(numPlayers) {}

GameOverState::~GameOverState() {
  for (Texture2D &sprite : hurtSprites) {
    UnloadTexture(sprite);
  }
}

void GameOverState::init() {
  // Poses de daño de los personajes
  const CharacterSkinInfo &skin = getCharacterSkinInfo(getSelectedCharacterSkin());
  for (int i = 0; i < 2; ++i) {
    hurtSprites[i] = LoadTexture(TextFormat("src/assets/characters/%s/%s_hurt%d.png", skin.folder, skin.prefix, i + 1));
    SetTextureFilter(hurtSprites[i], TEXTURE_FILTER_BILINEAR);
  }

  placeButtons();
}

// Dos botones uno al lado del otro, como en la pantalla de victoria
void GameOverState::placeButtons() {
  const float btnWidth = 260.0f;
  const float btnHeight = 44.0f;
  const float btnGap = 60.0f;
  const float btnY = GetScreenHeight() * 500.0f / 640.0f;
  const float startX = (GetScreenWidth() - (btnWidth * 2.0f + btnGap)) / 2.0f;

  retryButton = {startX, btnY, btnWidth, btnHeight};
  menuButton = {startX + btnWidth + btnGap, btnY, btnWidth, btnHeight};
}

void GameOverState::handleInput() {
  Vector2 mousePos = GetMousePosition();
  retryHovered = CheckCollisionPointRec(mousePos, retryButton);
  menuHovered = CheckCollisionPointRec(mousePos, menuButton);

  if (retryHovered || menuHovered) {
    SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  } else {
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
  }

  bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (IsKeyPressed(KEY_R) || (retryHovered && click)) {
    retryPressed = true;
  }
  if (IsKeyPressed(KEY_M) || (menuHovered && click)) {
    menuPressed = true;
  }
}

void GameOverState::update(float deltaTime) {
  elapsed += deltaTime;

  if (IsWindowResized()) {
    placeButtons();
  }

  if (retryPressed) {
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    // Quita esta pantalla y cambia la partida perdida por una nueva
    stateMachine->removeState(false);
    stateMachine->addState(std::make_unique<PlayState>(numPlayers, currentLevel), true);
  } else if (menuPressed) {
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    stateMachine->clearToRoot();
  }
}

void GameOverState::render() {
  using UiTheme::ButtonState;
  const float sw = static_cast<float>(GetScreenWidth());
  const float sh = static_cast<float>(GetScreenHeight());
  const float scale = sh / 640.0f;  // el diseño está hecho para 640 de alto
  const float centerX = sw / 2.0f;

  stateMachine->getStateBelow()->render();

  float fade = elapsed / 0.5f;
  if (fade > 1.0f) {
    fade = 1.0f;
  }
  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
    Color{38, 14, 6, static_cast<unsigned char>(175 * fade)});

  UiTheme::drawTitle("GAME OVER", centerX, 28.0f * scale, 72.0f);

  const float cardH = 300.0f * scale;
  const float cardW = cardH * 0.72f;  // proporción de paper_card.png
  const float cardTop = 118.0f * scale;
  UiTheme::drawPaperCard({centerX - cardW / 2.0f, cardTop, cardW, cardH}, 0.0f);
  UiTheme::drawTape({centerX, cardTop}, 3.0f);

  UiTheme::drawTextCentered("RECETA FALLIDA", {centerX, cardTop + 34.0f * scale},
    22.0f * scale, UiTheme::BROWN_TEXT);
  UiTheme::drawTextCentered(
    TextFormat("Nivel %d", currentLevel),
    {centerX, cardTop + cardH - 30.0f * scale},
    19.0f * scale, UiTheme::BROWN_TEXT);

  // Cambia de pose cada 0.2 s y se balancea un poco
  const Texture2D &sprite = hurtSprites[static_cast<int>(elapsed * 5.0f) % 2];
  const float spriteH = 175.0f * scale;
  const float spriteW = spriteH * sprite.width / sprite.height;
  UiTheme::drawTextureCentered(sprite, {centerX, cardTop + cardH / 2.0f + 12.0f * scale},
  {spriteW, spriteH}, std::sin(elapsed * 4.0f) * 4.0f);

  const char *message = (numPlayers == 1)
      ? "¡Se te ha cortado la mayonesa!"
      : "¡A uno de los dos se le ha cortado la mayonesa!";
  UiTheme::drawLabel(message, centerX, 442.0f * scale, 19.0f);

  UiTheme::drawSplatButton(
    retryButton, "REINTENTAR",
    retryHovered ? ButtonState::Hover : ButtonState::Normal,
    1, 21.0f);
  UiTheme::drawSplatButton(
    menuButton, "VOLVER AL MENÚ",
    menuHovered ? ButtonState::Hover : ButtonState::Normal,
    5, 21.0f);

  UiTheme::drawLabel("R: reintentar  ·  M: menú", centerX, 584.0f * scale, 15.0f);
}
