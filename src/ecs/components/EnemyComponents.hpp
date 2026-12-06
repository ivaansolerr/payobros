#pragma once

#include "entities/EnemyType.hpp"


struct EnemyKind {
  EnemyType type = EnemyType::Shooter;
};

struct Patrol {
  float direction = -1.0f;   
  float speed = 150.0f;      
};

struct Chase {
  float speed = 100.0f;
  float detectionRadius = 200.0f;
};

struct Shooter {
  float timer = 2.0f;        
  float cooldown = 2.0f;
  float range = 350.0f;
};
