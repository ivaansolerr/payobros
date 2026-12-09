#include "GameProgress.hpp"
#include <algorithm>
#include <fstream> 
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

using namespace std;

int GameProgress::maxUnlockedLevel = 1;
int GameProgress::completedLevels = 0;
bool GameProgress::isLoaded = false;

#ifdef __EMSCRIPTEN__
// En el navegador el sistema de archivos vive en memoria y se pierde al
// recargar. Se monta IndexedDB (IDBFS) en /persist y el progreso se guarda ahí.
static const char* const PROGRESS_FILE = "/persist/progress.dat";

// Monta IDBFS y espera a leer lo guardado en sesiones anteriores (usa ASYNCIFY).
EM_ASYNC_JS(void, mountPersistentStorage, (), {
    try {
        try { FS.mkdir('/persist'); } catch (e) {}
        FS.mount(IDBFS, {}, '/persist');
        await new Promise((resolve) => {
            FS.syncfs(true, (err) => {
                if (err) console.warn('IDBFS: no se pudo leer el progreso', err);
                resolve();
            });
        });
    } catch (e) {
        console.warn('IDBFS no disponible, el progreso no se conservará', e);
    }
});

// Vuelca a IndexedDB lo escrito en /persist (no bloquea el juego).
EM_JS(void, flushPersistentStorage, (), {
    try {
        FS.syncfs(false, (err) => {
            if (err) console.warn('IDBFS: no se pudo guardar el progreso', err);
        });
    } catch (e) {}
});
#else
static const char* const PROGRESS_FILE = "progress.dat";
#endif

void GameProgress::ensureLoaded() {
    if (!isLoaded) {
        isLoaded = true;
        load();
    }
}

void GameProgress::load() {
#ifdef __EMSCRIPTEN__
    static bool storageMounted = false;
    if (!storageMounted) {
        storageMounted = true;
        mountPersistentStorage();
    }
#endif
    // Formato: "<máximo desbloqueado> <completados>". Los archivos antiguos solo
    // traen el primer número: entonces se dan por completados los anteriores.
    std::ifstream file(PROGRESS_FILE);
    if (file.is_open()) {
        int level = 1;
        if (file >> level) {
            if (level >= 1 && level <= MAX_LEVELS) {
                maxUnlockedLevel = level;
            }
        }
        int completed = 0;
        if (file >> completed && completed >= 0 && completed <= MAX_LEVELS) {
            completedLevels = completed;
        } else {
            completedLevels = maxUnlockedLevel - 1;
        }
    }
}

void GameProgress::save() {
    {
        std::ofstream file(PROGRESS_FILE);
        if (file.is_open()) {
            file << maxUnlockedLevel << ' ' << completedLevels;
        }
    }  // el archivo se cierra aquí, antes de sincronizar
#ifdef __EMSCRIPTEN__
    flushPersistentStorage();
#endif
}

int GameProgress::getMaxUnlockedLevel() {
    ensureLoaded();
    return maxUnlockedLevel;
}

bool GameProgress::isLevelUnlocked(int level) {
    ensureLoaded();
    return level <= maxUnlockedLevel;
}

void GameProgress::unlockLevel(int level) {
    ensureLoaded();
    if (level > maxUnlockedLevel && level <= MAX_LEVELS) {
        maxUnlockedLevel = level;
        save();
    }
}

void GameProgress::completeLevel(int level) {
    ensureLoaded();
    if (level > completedLevels && level <= MAX_LEVELS) {
        completedLevels = level;
        save();
    }
    unlockLevel(level + 1);
}

bool GameProgress::isLevelCompleted(int level) {
    ensureLoaded();
    return level >= 1 && level <= completedLevels;
}

void GameProgress::reset() {
    ensureLoaded();
    maxUnlockedLevel = 1;
    completedLevels = 0;
    save();
}
