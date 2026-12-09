#pragma once
#include "core/GameState.hpp"
#include <raylib.h>

// Pantalla de derrota: se apila encima de PlayState y deja ver la partida
// congelada detrás.
class GameOverState : public GameState {
public:
  explicit GameOverState(int level = 1, int numPlayers = 1);
  ~GameOverState() override;

  void init() override;
  void handleInput() override;
  void update(float deltaTime) override;
  void render() override;

  void pause() override {}
  void resume() override {}

private:
  void placeButtons();    // recalcula los botones según el tamaño de ventana

  int currentLevel = 1;
  int numPlayers = 1;

  Rectangle retryButton = {};
  Rectangle menuButton = {};

  bool retryHovered = false;
  bool retryPressed = false;
  bool menuHovered = false;
  bool menuPressed = false;

  Texture2D hurtSprites[2][2] = {};  // [jugador][fotograma]
  float elapsed = 0.0f;   // tiempo en pantalla, para las animaciones
};
