#pragma once

#include <raylib.h>

// Componentes BÁSICOS

// Posición y tamaño en el mundo
struct Bounds {
  Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
};

// Velocidad en píxeles por segundo.
struct Velocity {
  Vector2 v = {0.0f, 0.0f};
};

struct Health {
  int current = 1;
  int max = 1;
};

// Etiquetas: componentes vacíos que sirven para saber qué es una entidad.
struct PlayerTag {};
struct EnemyTag {};
struct ProjectileTag {};
