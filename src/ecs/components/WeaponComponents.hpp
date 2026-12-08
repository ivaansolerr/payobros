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
