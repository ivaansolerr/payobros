#pragma once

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
