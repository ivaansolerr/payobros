#pragma once
#include "core/GameState.hpp"
#include "core/GameProgress.hpp"
#include "entities/CharacterSkin.hpp"
#include <raylib.h>

class MenuState : public GameState
{
public:
    MenuState() = default;
    ~MenuState() override;

    void init() override;
    void handleInput() override;
    void update(float deltaTime) override;
    void render() override;

    void pause() override {}
    void resume() override;

private:
    static const int LEVEL_COUNT = 3; // sincronizar con GameProgress::MAX_LEVELS

    int selectedPlayers = 1;
    int selectedLevel = 0; // 0 = ninguno, 1-N = nivel a lanzar

    void updateLayout();          // recoloca los botones según el tamaño de ventana

    Rectangle playerTabs[2] = {};
    Rectangle levelButtons[LEVEL_COUNT] = {};
    Rectangle worldsButton = {};
    Rectangle worldsTag = {};     // etiqueta con el mundo actual
    Rectangle skinsButton = {};
    Rectangle skinsTag = {};      // etiqueta con el aspecto actual
    Rectangle exitButton = {};

    bool playerTabsHovered[2] = {};
    bool levelButtonsHovered[LEVEL_COUNT] = {};
    bool worldsHovered = false;
    bool skinsHovered = false;
    bool exitHovered = false;

    bool skinsPressed = false;
    bool exitPressed  = false;
    float worldsMessageTimer = 0.0f;  // > 0: se muestra "¡Próximamente!"

    // Retratos de los aspectos para la etiqueta de ASPECTOS
    Texture2D skinIcons[CHARACTER_SKIN_COUNT] = {};
    bool skinIconsLoaded = false;
    void loadSkinIcons();
    void unloadSkinIcons();
};
