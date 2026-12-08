#pragma once

struct PlayerStatus {
  bool alive = true;
  float invulnerableTimer = 0.0f;
  float hurtTimer = 0.0f;
};

struct PlayerKeys {
  int left = 0;
  int right = 0;
  int jump = 0;
  int jumpAlt = -1;  // tecla secundaria de salto, usar -1 si no hay
  int up = -1;       // trepar arriba / interactuar con cuerda
  int down = -1;     // trepar abajo
};

struct PlayerControls {
  PlayerKeys keys;
};

struct PlayerInput {
  float dirX = 0.0f;
  float dirY = 0.0f;
  float facingX = 1.0f;
  bool jumpRequested = false;
};
