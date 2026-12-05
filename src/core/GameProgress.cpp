#include "GameProgress.hpp"
#include <algorithm>
#include <fstream> 
#include <string>

using namespace std;

int GameProgress::maxUnlockedLevel = 1;
int GameProgress::completedLevels = 0;
bool GameProgress::isLoaded = false;
const string filename = "progress.dat";

void GameProgress::ensureLoaded() {
    if (!isLoaded) {
        isLoaded = true;
        load();
    }
}

void GameProgress::load() {
    // Formato: "<máximo desbloqueado> <completados>". Los archivos antiguos solo
    // traen el primer número: entonces se dan por completados los anteriores.
    std::ifstream file("progress.dat");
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
    std::ofstream file("progress.dat");
    if (file.is_open()) {
        file << maxUnlockedLevel << ' ' << completedLevels;
    }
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
