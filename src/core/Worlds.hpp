#pragma once

// Mundos del juego. Cada mundo agrupará sus propios niveles; de momento solo
// existe el primero (la cocina), así que el mundo actual es siempre ese.
struct WorldInfo {
    int number;
    const char* name;
};

inline constexpr WorldInfo WORLDS[] = {
    {1, "Cocina"}
};

inline constexpr int WORLD_COUNT = sizeof(WORLDS) / sizeof(WORLDS[0]);

inline const WorldInfo& getCurrentWorld()
{
    return WORLDS[0];
}
