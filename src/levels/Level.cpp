#include "core/AssetManager.hpp"
#include "Level.hpp"
#include "core/PhysicsUnits.hpp"
#include <cmath>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

using namespace std;

const int SOLID_GID = 1;
const int AMMO_BOX_GID = 4;   // tarro de olivas (en Cocina.tsx, la caja de siempre)
const int PEA_AMMO_GID = 3;   // tarro de guisantes (solo en Mundo1.tsx; en Cocina.tsx
                              // el gid 3 es sólido y se queda como plataforma)
const float AMMO_CRATE_SIZE = 48.0f;  // lado de la caja de munición en píxeles de mundo

static string getAttr(const string& xml, const string& name, size_t tagStart)
{
    const size_t tagEnd = xml.find('>', tagStart);

    const string key = " " + name + "=\"";
    size_t start = xml.find(key, tagStart);
    if (start == string::npos || start > tagEnd) return "";

    start += key.size();
    const size_t end = xml.find('"', start);
    return xml.substr(start, end - start);
}

static int getIntAttr(const string& xml, const string& name, size_t tagStart, int fallback)
{
    const string value = getAttr(xml, name, tagStart);
    if (value.empty())
        return fallback;        
    else
        return stoi(value);     

}

static float getFloatAttr(const string& xml, const string& name, size_t tagStart, float fallback)
{
    const string value = getAttr(xml, name, tagStart);
    return value.empty() ? fallback : stof(value);
}

// Tiles sólidas del .tsx: las que tienen un objeto de tipo "Plataforma" en su
// capa de colisión (como se dibuja en el editor de colisiones de Tiled).
// Devuelve GID -> rectángulo de colisión relativo a la casilla.
static unordered_map<int, Rectangle> readSolidTiles(const string& tsx, int firstGid,
                                                     int tileWidth, int tileHeight)
{
    unordered_map<int, Rectangle> solid;
    size_t pos = 0;
    while ((pos = tsx.find("<tile ", pos)) != string::npos) {
        const size_t tagEnd = tsx.find('>', pos);
        if (tagEnd == string::npos) break;
        if (tsx[tagEnd - 1] == '/') {  // <tile .../> sin colisión
            pos = tagEnd;
            continue;
        }
        const int id = getIntAttr(tsx, "id", pos, -1);
        const size_t blockEnd = tsx.find("</tile>", tagEnd);
        const size_t object = tsx.find("<object ", tagEnd);
        if (id >= 0 && object != string::npos && object < blockEnd) {
            string kind = getAttr(tsx, "type", object);
            if (kind.empty()) kind = getAttr(tsx, "class", object);
            if (kind == "Plataforma") {
                solid[firstGid + id] = {
                    getFloatAttr(tsx, "x", object, 0.0f),
                    getFloatAttr(tsx, "y", object, 0.0f),
                    getFloatAttr(tsx, "width", object, static_cast<float>(tileWidth)),
                    getFloatAttr(tsx, "height", object, static_cast<float>(tileHeight))
                };
            }
        }
        pos = blockEnd == string::npos ? tagEnd : blockEnd;
    }
    return solid;
}

static unordered_set<int> readHoneyTiles(const string& tsx, int firstGid)
{
    unordered_set<int> honeyTiles;
    size_t pos = 0;
    while ((pos = tsx.find("<tile ", pos)) != string::npos) {
        const size_t tagEnd = tsx.find('>', pos);
        if (tagEnd == string::npos) break;

        const int id = getIntAttr(tsx, "id", pos, -1);
        const size_t blockEnd = tsx.find("</tile>", tagEnd);
        if (id >= 0 && blockEnd != string::npos) {
            size_t property = tsx.find("<property ", tagEnd);
            while (property != string::npos && property < blockEnd) {
                if (getAttr(tsx, "name", property) == "Resbaladizo" &&
                    getAttr(tsx, "value", property) == "true") {
                    honeyTiles.insert(firstGid + id);
                    break;
                }
                property = tsx.find("<property ", property + 1);
            }
        }
        pos = blockEnd == string::npos ? tagEnd : blockEnd;
    }
    return honeyTiles;
}

static bool readTextFile(const string& path, string& out)
{
    const string resolvedPath = AssetManager::resolvePath(path);
    char* raw = LoadFileText(resolvedPath.c_str());
    if (!raw) {
        TraceLog(LOG_ERROR, "LEVEL: No se pudo abrir %s", path.c_str());
        return false;
    }
    out = raw;
    UnloadFileText(raw);
    return true;
}

bool Level::load(const string& tmxPath, int levelNumber)
{
    unload();

    const string resolvedTmxPath = AssetManager::resolvePath(tmxPath);

    string xml;
    if (!readTextFile(resolvedTmxPath, xml)) return false;

    const size_t mapTag = xml.find("<map");
    if (mapTag == string::npos) {
        TraceLog(LOG_ERROR, "LEVEL: %s no es un mapa de Tiled", tmxPath.c_str());
        return false;
    }
    mapWidth   = getIntAttr(xml, "width",      mapTag, 0);
    mapHeight  = getIntAttr(xml, "height",     mapTag, 0);
    tileWidth  = getIntAttr(xml, "tilewidth",  mapTag, 32);
    tileHeight = getIntAttr(xml, "tileheight", mapTag, 32);

    const size_t tilesetTag = xml.find("<tileset");
    firstGid = getIntAttr(xml, "firstgid", tilesetTag, 1);
    const string tsxFile = getAttr(xml, "source", tilesetTag);

    const size_t dataTag = xml.find("<data");
    if (dataTag == string::npos || getAttr(xml, "encoding", dataTag) != "csv") {
        TraceLog(LOG_ERROR, "LEVEL: %s debe guardar la capa en formato CSV", tmxPath.c_str());
        return false;
    }
    const size_t dataStart = xml.find('>', dataTag) + 1;
    const size_t dataEnd   = xml.find("</data>", dataStart);
    stringstream csv(xml.substr(dataStart, dataEnd - dataStart));

    string cell;
    while (getline(csv, cell, ',')) {
        if (cell.find_first_of("0123456789") == string::npos) continue;

        tiles.push_back(stoi(cell));
    }

    TraceLog(LOG_INFO, "LEVEL: Mapa %s cargado: %dx%d tiles de %dx%d px, %d casillas, tileset %s",
             tmxPath.c_str(), mapWidth, mapHeight, tileWidth, tileHeight,
             static_cast<int>(tiles.size()), tsxFile.c_str());

    if (static_cast<int>(tiles.size()) != mapWidth * mapHeight) {
        TraceLog(LOG_ERROR, "LEVEL: Se esperaban %d casillas y hay %d",
                 mapWidth * mapHeight, static_cast<int>(tiles.size()));
        return false;
    }

    const string folder = GetDirectoryPath(resolvedTmxPath.c_str());

    string tsx;
    if (!readTextFile(folder + "/" + tsxFile, tsx)) return false;

    tilesetColumns = getIntAttr(tsx, "columns", tsx.find("<tileset"), 1);
    const string imageFile = getAttr(tsx, "source", tsx.find("<image"));

    tileset = AssetManager::instance().texture((folder + "/" + imageFile).c_str());
    if (tileset.id == 0) {
        TraceLog(LOG_ERROR, "LEVEL: No se pudo cargar la imagen del tileset %s", imageFile.c_str());
        return false;
    }

    crateOlives = AssetManager::instance().texture((folder + "/ammo/crate_olives.png").c_str());
    cratePeas = AssetManager::instance().texture((folder + "/ammo/crate_peas.png").c_str());

    TraceLog(LOG_INFO, "LEVEL: Tileset %s: %d columnas, imagen %s",
             tsxFile.c_str(), tilesetColumns, imageFile.c_str());

    // Si el tileset no marca ninguna tile como "Plataforma", se usa SOLID_GID
    unordered_map<int, Rectangle> solidTiles =
        readSolidTiles(tsx, firstGid, tileWidth, tileHeight);
    const unordered_set<int> honeyTiles = readHoneyTiles(tsx, firstGid);
    if (solidTiles.empty()) {
        solidTiles[SOLID_GID] = {0.0f, 0.0f, static_cast<float>(tileWidth),
                                 static_cast<float>(tileHeight)};
    }
    TraceLog(LOG_INFO, "LEVEL: %d tiles sólidas en el tileset",
             static_cast<int>(solidTiles.size()));

    platforms.clear();
    honeySurfaces.clear();
    ammoBoxes.clear();

    for (int i = 0; i < static_cast<int>(tiles.size()); i++) {  
        const int gid = tiles[i];

        const int mapColumn = i % mapWidth;
        const int mapRow = i / mapWidth;

        const float posX = static_cast<float>(mapColumn * tileWidth);
        const float posY = static_cast<float>(mapRow * tileHeight);

        if (honeyTiles.find(gid) != honeyTiles.end()) {
            honeySurfaces.push_back({
                posX, posY, static_cast<float>(tileWidth), static_cast<float>(tileHeight)
            });
        }

        // Si es suelo sólido
        const auto solid = solidTiles.find(gid);
        if (solid != solidTiles.end()) {
            const Rectangle& shape = solid->second;
            platforms.push_back({
                posX + shape.x, posY + shape.y,
                shape.width, shape.height
            });
        }
        // Si es caja de munición
        else if (gid == AMMO_BOX_GID || gid == PEA_AMMO_GID) {
            // La caja mide AMMO_CRATE_SIZE: centrada en su tile y apoyada en el mismo suelo
            ammoBoxes.push_back({
                { posX + (tileWidth - AMMO_CRATE_SIZE) * 0.5f,
                  posY + tileHeight - AMMO_CRATE_SIZE,
                  AMMO_CRATE_SIZE, AMMO_CRATE_SIZE },
                gid,
                gid == PEA_AMMO_GID ? AmmoType::Peas : AmmoType::Olives
            });
            // Ocultamos de tiles[] para que el render normal de terreno no lo pinte doble
            tiles[i] = 0; 
        }
    }

    TraceLog(LOG_INFO, "LEVEL: %d plataformas creadas", static_cast<int>(platforms.size()));

    const float playerWidth = static_cast<float>(tileWidth);
    const float playerHeight = static_cast<float>(tileHeight * 2);
    const float spawnX = 30.0f;

    // El jugador aparece sobre la plataforma más alta bajo x = spawnX
    // (si no hay ninguna, a la altura de siempre: fila 14)
    float groundY = 14.0f * tileHeight;
    bool foundGround = false;
    for (const Rectangle& p : platforms) {
        if (p.x < spawnX + playerWidth && p.x + p.width > spawnX &&
            (!foundGround || p.y < groundY)) {
            groundY = p.y;
            foundGround = true;
        }
    }
    playerSpawn = {spawnX, groundY - playerHeight, playerWidth, playerHeight};

    enemySpawns.clear();

    // Niveles generados con tools/levels_build.py (payobros-assets).
    // Todos son del mundo 1: el suelo de las encimeras está en y = 288.
    if (levelNumber == 2) {
        enemySpawns.push_back({832.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({1600.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({2688.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({2976.0f, 120.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({3392.0f, 88.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({3872.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({4320.0f, 216.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({6048.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({6272.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
    } else if (levelNumber == 3) {
        enemySpawns.push_back({320.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({960.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({1856.0f, 88.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({2400.0f, 120.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({2880.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({3872.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({4096.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({4896.0f, 88.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({5920.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({6176.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({7200.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({7424.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
    } else {
        // Nivel 1
        enemySpawns.push_back({416.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({1600.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({1792.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({3296.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({3808.0f, 88.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({4256.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
        enemySpawns.push_back({4928.0f, 248.0f, 40.0f, 40.0f, EnemyType::Shooter});
        enemySpawns.push_back({5600.0f, 248.0f, 40.0f, 40.0f, EnemyType::Melee});
    }

    return true;
}

void Level::unload()
{
    if (tileset.id != 0) {
        AssetManager::release(tileset);
        tileset = {};
    }
    if (crateOlives.id != 0) {
        AssetManager::release(crateOlives);
        crateOlives = {};
    }
    if (cratePeas.id != 0) {
        AssetManager::release(cratePeas);
        cratePeas = {};
    }
    tiles.clear();
    platforms.clear();
    honeySurfaces.clear();
    ammoBoxes.clear(); 
    enemySpawns.clear();
}

void Level::createPhysicsBodies(b2World& world)
{
    clearPhysicsBodies(world);

    for (const Rectangle& platform : platforms) {
        b2BodyDef bodyDefinition;
        bodyDefinition.position = PhysicsUnits::ToMeters({
            platform.x + platform.width * 0.5f,
            platform.y + platform.height * 0.5f
        });
        b2Body* body = world.CreateBody(&bodyDefinition);

        b2PolygonShape shape;
        shape.SetAsBox(
            platform.width / (2.0f * PhysicsUnits::PIXELS_PER_METER),
            platform.height / (2.0f * PhysicsUnits::PIXELS_PER_METER));

        b2FixtureDef fixtureDefinition;
        fixtureDefinition.shape = &shape;
        fixtureDefinition.friction = 0.0f;
        fixtureDefinition.filter.categoryBits = PhysicsUnits::PLATFORM_CATEGORY;
        body->CreateFixture(&fixtureDefinition);
        physicsBodies.push_back(body);
    }
}

void Level::clearPhysicsBodies(b2World& world)
{
    for (b2Body* body : physicsBodies) {
        world.DestroyBody(body);
    }
    physicsBodies.clear();
}

void Level::render() const
{
    // 1. Dibujar tiles estáticos normales
    for (int i = 0; i < static_cast<int>(tiles.size()); i++){
        const int gid = tiles[i];
        if (gid == 0) continue;

        const int id = gid - firstGid;
        const int tileColumn = id % tilesetColumns;
        const int tileRow = id / tilesetColumns;
        const int mapColumn =  i % mapWidth;
        const int mapRow = i / mapWidth;

        const Rectangle src = {
            static_cast<float>(tileColumn * tileWidth),
            static_cast<float>(tileRow * tileHeight),
            static_cast<float>(tileWidth),
            static_cast<float>(tileHeight)
        };
        const Vector2 pos = {
            static_cast<float>(mapColumn * tileWidth),
            static_cast<float>(mapRow * tileHeight)
        };
        DrawTextureRec(tileset, src, pos, WHITE);
    }

}

void Level::renderAmmoBox(Rectangle bounds, AmmoType type, int gid) const
{
    const Texture2D& crate = type == AmmoType::Peas ? cratePeas : crateOlives;
    if (crate.id != 0) {
        const Rectangle crateSrc = {
            0.0f, 0.0f,
            static_cast<float>(crate.width), static_cast<float>(crate.height)
        };
        DrawTexturePro(crate, crateSrc, bounds, {0.0f, 0.0f}, 0.0f, WHITE);
        return;
    }

    // Sin sprite: se dibuja el tile en la esquina inferior de la zona de recogida
    const int id = gid - firstGid;
    const int tileColumn = id % tilesetColumns;
    const int tileRow = id / tilesetColumns;

    const Rectangle src = {
        static_cast<float>(tileColumn * tileWidth),
        static_cast<float>(tileRow * tileHeight),
        static_cast<float>(tileWidth),
        static_cast<float>(tileHeight)
    };
    const Vector2 pos = {
        bounds.x + (bounds.width - tileWidth) * 0.5f,
        bounds.y + bounds.height - tileHeight
    };

    DrawTextureRec(tileset, src, pos, WHITE);
}

float Level::getPlatformY(Rectangle rect) const
{
    const float feet = rect.y + rect.height;
    float bestY = -1.0f;  

    for (int i = 0; i < static_cast<int>(platforms.size()); i++) {
        const Rectangle& platform = platforms[i];

        bool overlapX = (rect.x + rect.width > platform.x) &&
                        (rect.x < platform.x + platform.width);
        bool belowFeet = platform.y >= feet - 8.0f;  // margen

        if (overlapX && belowFeet) {
            if (bestY < 0.0f || platform.y < bestY) {
                bestY = platform.y;
            }
        }
    }
    return bestY;  
}

const Rectangle* Level::checkCollision(Rectangle rect) const
{
    for (const Rectangle& platform : platforms) {
        if (CheckCollisionRecs(rect, platform)) {
            return &platform;
        }
    }
    return nullptr;
}

float Level::getHoneySurfaceY(Rectangle rect) const
{
    const float feet = rect.y + rect.height;
    for (const Rectangle& honey : honeySurfaces) {
        const bool overlapX = rect.x + rect.width > honey.x &&
                              rect.x < honey.x + honey.width;
        if (overlapX && std::fabs(feet - honey.y) <= 1.0f) {
            return honey.y;
        }
    }
    return -1.0f;
}

bool Level::overlapsHoneyAtSurface(Rectangle rect, float surfaceY) const
{
    for (const Rectangle& honey : honeySurfaces) {
        const bool overlapX = rect.x + rect.width > honey.x &&
                              rect.x < honey.x + honey.width;
        if (overlapX && std::fabs(honey.y - surfaceY) <= 1.0f) {
            return true;
        }
    }
    return false;
}
