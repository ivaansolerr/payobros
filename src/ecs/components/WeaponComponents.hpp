#pragma once

#include "levels/Level.hpp"
#include "objects/ProjectileConfig.hpp"
#include <box2d/box2d.h>

enum class ProjectileOwner { Player, Enemy };

struct ProjectileData {
  ProjectileConfig config;
  ProjectileOwner owner = ProjectileOwner::Player;
  int bounceCount = 0;
  bool touchingPlatform = false;
};

struct PhysicsBody {
  b2Body *body = nullptr;
  b2World *world = nullptr;
};

struct AmmoPickup {
  AmmoType type = AmmoType::Olives;
  int gid = 0;
};

struct MeleeAttack {
  float range = 30.0f;
  float height = 24.0f;
  float duration = 0.15f;
  float cooldown = 0.35f;
  float attackTimer = 0.0f;
  float cooldownTimer = 0.0f;
  float facingX = 1.0f;
  bool attackRequested = false;
};
