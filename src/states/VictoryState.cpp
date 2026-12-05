#include "VictoryState.hpp"
#include "PlayState.hpp"
#include "core/StateMachine.hpp"
#include "ui/UiTheme.hpp"
#include <algorithm>
#include <cmath>

VictoryState::VictoryState(int level, int numPlayers)
    : currentLevel(level), numPlayers(numPlayers) {}

void VictoryState::init() {
  const int screenWidth = GetScreenWidth();
  const int screenHeight = GetScreenHeight();

  const float btnWidth = 260.0f;
  const float btnHeight = 44.0f;
  const float btnGap = 60.0f;
  const float btnY = screenHeight * 500.0f / 640.0f;

  // Botones uno al lado del otro bajo Mayo; en el último nivel solo "menú"
  if (currentLevel < 3) {
    const float startX = (screenWidth - (btnWidth * 2.0f + btnGap)) / 2.0f;
    nextButton = {startX, btnY, btnWidth, btnHeight};
    menuButton = {startX + btnWidth + btnGap, btnY, btnWidth, btnHeight};
  } else {
    menuButton = {(screenWidth - btnWidth) / 2.0f, btnY, btnWidth, btnHeight};
  }

  nextHovered = false;
  nextPressed = false;
  menuHovered = false;
  menuPressed = false;
}

void VictoryState::handleInput() {
  Vector2 mousePos = GetMousePosition();

  if (currentLevel < 3) {
    nextHovered = CheckCollisionPointRec(mousePos, nextButton);
  }
  menuHovered = CheckCollisionPointRec(mousePos, menuButton);

  if (nextHovered || menuHovered) {
    SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  } else {
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
  }

  if (nextHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    nextPressed = true;
  }
  if (menuHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    menuPressed = true;
  }
}

void VictoryState::update(float deltaTime) {
  elapsed += deltaTime;   // anima los rayos y el bote de Mayo

  if (IsWindowResized()) {
    init();
  }

  if (nextPressed) {
    nextPressed = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    stateMachine->addState(std::make_unique<PlayState>(numPlayers, currentLevel + 1), true);
  } else if (menuPressed) {
    menuPressed = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    // Quita VictoryState de la pila y regresa automáticamente a MenuState
    stateMachine->removeState(false);
  }
}

void VictoryState::render() {
  using UiTheme::ButtonState;
  const float screenWidth = static_cast<float>(GetScreenWidth());
  const float screenHeight = static_cast<float>(GetScreenHeight());
  const float scaleY = screenHeight / 640.0f;

  // Mesa desenfocada para que destaque Mayo
  UiTheme::drawBackground(true);

  // Rayos de luz girando despacio detrás de Mayo
  const Vector2 rayCenter = {screenWidth / 2.0f, 300.0f * scaleY};
  const float rayLength = std::max(screenWidth, screenHeight);
  constexpr int RAY_COUNT = 18;
  for (int i = 0; i < RAY_COUNT; ++i) {
    const float a0 = (i * 20.0f + elapsed * 6.0f) * DEG2RAD;
    const float a1 = a0 + 9.0f * DEG2RAD;
    // Orden antihorario para que raylib dibuje el triángulo
    DrawTriangle(rayCenter,
                 {rayCenter.x + std::cos(a1) * rayLength, rayCenter.y + std::sin(a1) * rayLength},
                 {rayCenter.x + std::cos(a0) * rayLength, rayCenter.y + std::sin(a0) * rayLength},
                 Color{255, 236, 150, 46});
  }

  const char *title = (currentLevel >= 3)
      ? "¡ENHORABUENA!"
      : TextFormat("¡NIVEL %d COMPLETADO!", currentLevel);
  UiTheme::drawTitle(title, screenWidth / 2.0f, 26.0f * scaleY, 50.0f);

  // Mayo celebrando, con un pequeño bote
  const Texture2D &mayo = UiTheme::mayoWin();
  if (mayo.id != 0) {
    const float height = 330.0f * scaleY;
    const float width = height * mayo.width / mayo.height;
    const float bob = std::sin(elapsed * 5.0f) * 6.0f;
    UiTheme::drawTextureCentered(mayo, {screenWidth / 2.0f, 100.0f * scaleY + height / 2.0f + bob},
                                 {width, height}, std::sin(elapsed * 2.5f) * 3.0f);
  }

  const char *subTitle = (currentLevel >= 3)
      ? "¡Has completado todos los niveles de prueba!"
      : "¡Has llegado a la meta con éxito!";
  UiTheme::drawLabel(subTitle, screenWidth / 2.0f, 442.0f * scaleY, 19.0f);

  if (currentLevel < 3) {
    UiTheme::drawSplatButton(nextButton, "SIGUIENTE NIVEL",
                             nextHovered ? ButtonState::Hover : ButtonState::Normal,
                             2, 21.0f);
  }
  UiTheme::drawSplatButton(menuButton, "VOLVER AL MENÚ",
                           menuHovered ? ButtonState::Hover : ButtonState::Normal,
                           5, 21.0f);
}
