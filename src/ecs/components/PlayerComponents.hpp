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

namespace PlayerPhysics {
constexpr float MOVE_SPEED = 220.0f;
constexpr float GRAVITY = 950.0f;
constexpr float JUMP_FORCE = -420.0f;
constexpr float KNOCKBACK_DECAY = 900.0f;  // cuanto frena el empuje por segundo
}

// climbing es provisional: el Paso 6 lo sustituye por el componente Climbing
struct PlayerBody {
  float velocityY = 0.0f;
  float knockbackX = 0.0f;
  bool grounded = false;
  bool climbing = false;
};

struct PlayerInput {
  float dirX = 0.0f;
  float dirY = 0.0f;
  float facingX = 1.0f;
  bool jumpRequested = false;
};
