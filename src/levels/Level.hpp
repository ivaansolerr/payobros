#pragma once
#include "entities/EnemyType.hpp"
#include <raylib.h>
#include <string>
#include <vector>

using namespace std;

class b2Body;
class b2World;

// Contiene los datos geométricos de un nivel: plataformas y puntos de spawn.
// Para añadir un nuevo nivel, basta con crear otra instancia de Level
// con diferentes plataformas y spawn points.

struct SpawnPoint {
    float x;
    float y;
    float width;
    float height;
    EnemyType type = EnemyType::Shooter;   // solo lo usan los spawns de enemigos
};

// Qué arma recarga cada caja de munición
enum class AmmoType {
    Olives,  // lanza-olivas (WeaponType::Straight)
    Peas     // lanza-guisantes (WeaponType::Bouncing)
};

// Estructura para la caja de munición
struct AmmoBox {
    Rectangle bounds;
    int gid;         // Para saber qué tile dibujar
    AmmoType type = AmmoType::Olives;
};

class Level {
public:
    Level() = default;

    // Carga el mapa desde un archivo .tmx de Tiled. Devuelve false si falla.
    bool load(const string& tmxPath, int levelNumber = 1);
    // Libera la textura del tileset y vacía los datos del mapa.
    void unload();

    void createPhysicsBodies(b2World& world);
    void clearPhysicsBodies(b2World& world);

    void render() const;
    void renderAmmoBox(Rectangle bounds, AmmoType type, int gid) const;

    // Devuelve un puntero a la primera plataforma con la que colisione rect, o nullptr si no colisiona
    const Rectangle* checkCollision(Rectangle rect) const;
    // Devuelve la altura de una superficie de miel bajo el jugador, o -1.0f si no está encima.
    float getHoneySurfaceY(Rectangle rect) const;
    // Comprueba si el jugador sigue sobre el mismo parche de miel, incluso durante un salto.
    bool overlapsHoneyAtSurface(Rectangle rect, float surfaceY) const;

    // Devuelve la Y de la plataforma sobre la que está el rectángulo,
    // o -1.0f si no está sobre ninguna. Permite plataformas a distintas alturas.
    float getPlatformY(Rectangle rect) const;

    SpawnPoint getPlayerSpawn() const { return playerSpawn; }
    const vector<SpawnPoint>& getEnemySpawns() const { return enemySpawns; }

    // Ancho del mapa en píxeles
    float getWidth() const { return static_cast<float>(mapWidth * tileWidth); }
    float getHeight() const { return static_cast<float>(mapHeight * tileHeight); }

    // Acceso a las cajas de munición para PlayState
    vector<AmmoBox>& getAmmoBoxes() { return ammoBoxes; }
    const vector<AmmoBox>& getAmmoBoxes() const { return ammoBoxes; }

private:
    vector<Rectangle> platforms;
    vector<Rectangle> honeySurfaces;
    vector<b2Body*> physicsBodies;
    vector<AmmoBox> ammoBoxes;

    // Datos del mapa leídos del .tmx
    int mapWidth = 0, mapHeight = 0;     // en tiles
    int tileWidth = 32, tileHeight = 32; // en píxeles
    int firstGid = 1;                    // GID del primer tile del tileset
    int tilesetColumns = 1;              // columnas de tiles en la imagen
    vector<int> tiles;              // un GID por casilla (0 = vacía)
    Texture2D tileset = {};
    // Sprites de las cajas de munición (2x2 tiles). Si no cargan, se usa el tile.
    Texture2D crateOlives = {};
    Texture2D cratePeas = {};

    SpawnPoint playerSpawn = {};
    vector<SpawnPoint> enemySpawns;
};
