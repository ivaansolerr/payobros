#include "PauseState.hpp"
#include "core/StateMachine.hpp"
#include "ui/UiTheme.hpp"

void PauseState::init() {
  int sw = GetScreenWidth();
  int sh = GetScreenHeight();

  float btnWidth = 260.0f;
  float btnHeight = 42.0f;
  float btnX = (sw - btnWidth) / 2.0f;

  resumeButton = {btnX, sh * 0.406f, btnWidth, btnHeight};
  menuButton   = {btnX, sh * 0.516f, btnWidth, btnHeight};
  exitButton   = {btnX, sh * 0.625f, btnWidth, btnHeight};

  resumeHovered = false;
  menuHovered = false;
  exitHovered = false;
  resumePressed = false;
  menuPressed = false;
  exitPressed = false;
}

void PauseState::handleInput() {
  // Pulsar ESC de nuevo reanuda la partida
  if (IsKeyPressed(KEY_ESCAPE)) {
    resumePressed = true;
    return;
  }

  Vector2 mousePos = GetMousePosition();
  resumeHovered = CheckCollisionPointRec(mousePos, resumeButton);
  menuHovered   = CheckCollisionPointRec(mousePos, menuButton);
  exitHovered   = CheckCollisionPointRec(mousePos, exitButton);

  if (resumeHovered || menuHovered || exitHovered) {
    SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  } else {
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
  }

  if (resumeHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    resumePressed = true;
  }
  if (menuHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    menuPressed = true;
  }
  if (exitHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    exitPressed = true;
  }
}

void PauseState::update(float deltaTime) {
  (void)deltaTime;

  if (IsWindowResized()) {
    init();
  }

  if (resumePressed) {
    resumePressed = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    stateMachine->removeState(false);
  } else if (menuPressed) {
    menuPressed = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    stateMachine->clearToRoot();
  } else if (exitPressed) {
    exitPressed = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    stateMachine->removeState(true);
  }
}

void PauseState::drawButton(Rectangle rec, bool hovered, const char *text,
                            int splat) {
  UiTheme::drawSplatButton(rec, text,
                           hovered ? UiTheme::ButtonState::Hover
                                   : UiTheme::ButtonState::Normal,
                           splat, 20.0f);
}

void PauseState::render() {
  int sw = GetScreenWidth();
  int sh = GetScreenHeight();

  // 1. Renderizar la partida congelada de fondo
  GameState *backgroundState = stateMachine->getStateBelow();
  if (backgroundState != nullptr) {
    backgroundState->render();
  } else {
    ClearBackground(RAYWHITE);
  }

  // 2. Overlay oscuro semitransparente encima de la partida (la partida se sigue viendo)
  DrawRectangle(0, 0, sw, sh, Color{10, 12, 30, 150});

  // 3. Título y subtítulo con la tipografía de los menús
  UiTheme::drawTitle("PAUSA", sw / 2.0f, sh * 0.17f, 64.0f);
  UiTheme::drawLabel("Partida en pausa", sw / 2.0f, sh * 0.306f, 18.0f);

  // 4. Botones de mancha de mayonesa
  drawButton(resumeButton, resumeHovered, "CONTINUAR", 0);
  drawButton(menuButton, menuHovered, "PANTALLA DE INICIO", 3);
  drawButton(exitButton, exitHovered, "SALIR DEL JUEGO", 4);

  // 5. Indicador de controles
  UiTheme::drawLabel("ESC: reanudar partida", sw / 2.0f, sh * 0.81f, 15.0f);
}
