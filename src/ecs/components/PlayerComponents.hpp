#pragma once

#include "entities/CharacterSkin.hpp"
#include "entities/Rope.hpp"
#include <raylib.h>

struct PlayerStatus {
  bool alive = true;
  float invulnerableTimer = 0.0f;
  float hurtTimer = 0.0f;
  float ropeDetachTimer = 0.0f;  // margen para alejarse de una cuerda sin reengancharse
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
constexpr float HONEY_SLIDE_SPEED = 360.0f;
constexpr float GRAVITY = 950.0f;
constexpr float JUMP_FORCE = -420.0f;
constexpr float KNOCKBACK_DECAY = 900.0f;  // cuanto frena el empuje por segundo
constexpr float CLIMB_SPEED = 140.0f;
constexpr float ROPE_SLIDE_SPEED = 65.0f;  // caída al no pulsar nada en la cuerda
constexpr float ROPE_DETACH_COOLDOWN = 0.25f;
constexpr float ROPE_GRAB_MARGIN = 20.0f;   // el centro del jugador debe quedar por encima de la punta
constexpr float ROPE_CENTER_SPEED = 260.0f; // px/s con que el jugador se centra en la cuerda
constexpr float HURT_TIME = 0.5f;
constexpr int MAX_HEALTH = 3;
constexpr float INVULNERABLE_TIME = 1.0f;
constexpr float KNOCKBACK_SPEED = 200.0f;  // empuje al recibir daño
constexpr float KNOCKBACK_JUMP = -150.0f;
}

constexpr int PLAYER_ANIMATION_FRAMES = 5;  // idle, walk1, walk2, jump, fall
constexpr int PLAYER_RUN_FRAMES = 4;

// Texturas del personaje; se liberan con el listener on_destroy<PlayerSkin>
struct PlayerSkin {
  Texture2D animationTextures[PLAYER_ANIMATION_FRAMES] = {};
  Texture2D runTextures[PLAYER_RUN_FRAMES] = {};
  Texture2D hurtTextures[2] = {};
  Texture2D climbTextures[2] = {};
  Texture2D slideTexture = {};
  bool hasRunCycle = false;
  bool hasHurt = false;
  bool hasClimb = false;
  bool hasSlide = false;
  Color color = RED;  // color del rectángulo si no cargan los sprites
  CharacterSkin character = CharacterSkin::Mayo;  // personaje de este jugador
};

struct PlayerAnimation {
  float time = 0.0f;
};

struct PlayerBody {
  float velocityY = 0.0f;
  float knockbackX = 0.0f;
  float airSlideVelocityX = 0.0f;
  float slideDirectionX = 0.0f;
  float slideSurfaceY = 0.0f;
  bool grounded = false;
  bool sliding = false;
};

// Presente solo mientras el jugador trepa: guarda una copia de la cuerda
struct Climbing {
  Rope rope;
  float progress = 0.0f;  // 0 = extremo superior, 1 = extremo inferior
  float offsetX = 0.0f;   // distancia horizontal al eje al agarrarse; se reduce a 0 poco a poco
};

struct PlayerInput {
  float dirX = 0.0f;
  float dirY = 0.0f;
  float facingX = 1.0f;
  bool jumpRequested = false;
};
