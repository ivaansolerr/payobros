#pragma once

#include <raylib.h>

enum class ProjectileBehavior {
    Straight,
    Bouncing
};

struct ProjectileConfig {
    ProjectileBehavior behavior = ProjectileBehavior::Straight;
    float speed = 550.0f;
    float radius = 5.0f;
    float gravity = 900.0f;
    float bounceStrength = 0.72f;
    int maxBounces = 5;
    // Velocidad mínima hacia arriba (px/s) tras tocar el suelo. 0 = sin mínimo.
    // Evita que una bala disparada a ras de suelo se arrastre sin botar.
    float minBounceSpeed = 0.0f;
    Color color = RED;
    // Sprite opcional (lo carga y libera quien crea la config). Sin sprite se
    // dibuja un círculo de radio `radius` y color `color`.
    const Texture2D* sprite = nullptr;
    float spriteSize = 14.0f;          // lado del sprite en píxeles de mundo
    bool rotateWithVelocity = false;   // el sprite apunta hacia donde se mueve
};