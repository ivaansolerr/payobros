#include "core/AssetManager.hpp"
#include "MenuState.hpp"
#include "PlayState.hpp"
#include "SkinSelectState.hpp"
#include "core/StateMachine.hpp"
#include "core/Worlds.hpp"
#include "entities/CharacterSkin.hpp"
#include "ui/UiTheme.hpp"
#include <string>

static void resetBoolArray(bool* arr, int size)
{
    for(int i = 0; i < size; i++){
        arr[i] = false;
    }
}

// Coloca los botones según el tamaño actual de la ventana
void MenuState::updateLayout()
{
    const float screenWidth  = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth / 2.0f;
    // La distribución está pensada para 960x640: las alturas se escalan con la ventana
    const auto y = [screenHeight](float y640) { return screenHeight * y640 / 640.0f; };

    // --- Pestañas de modo (1P / 2P) ---
    const float tabWidth  = 150.0f;
    const float tabHeight = 32.0f;
    const float tabGap    = 16.0f;
    const float tabStartX = centerX - tabWidth - tabGap / 2.0f;
    playerTabs[0] = { tabStartX,                    y(164.0f), tabWidth, tabHeight };
    playerTabs[1] = { tabStartX + tabWidth + tabGap, y(164.0f), tabWidth, tabHeight };

    // --- Botones de nivel ---
    const float btnWidth  = 260.0f;
    const float btnHeight = 38.0f;
    for (int i = 0; i < LEVEL_COUNT; i++) {
        levelButtons[i] = { centerX - btnWidth / 2.0f, y(226.0f + i * 56.0f),
                            btnWidth, btnHeight };
    }

    // --- Botones de utilidad: botón a la izquierda y su etiqueta a la derecha ---
    const float utilWidth  = 182.0f;
    const float utilHeight = 34.0f;
    const float tagWidth   = 186.0f;
    const float tagGap     = 24.0f;
    const float rowX = centerX - (utilWidth + tagGap + tagWidth) / 2.0f;
    worldsButton = { rowX, y(412.0f), utilWidth, utilHeight };
    worldsTag    = { rowX + utilWidth + tagGap, y(412.0f), tagWidth, utilHeight };
    skinsButton  = { rowX, y(466.0f), utilWidth, utilHeight };
    skinsTag     = { rowX + utilWidth + tagGap, y(466.0f), tagWidth, utilHeight };
    exitButton   = { centerX - utilWidth / 2.0f, y(520.0f), utilWidth, utilHeight };
}

void MenuState::init()
{
    updateLayout();

    resetBoolArray(playerTabsHovered, 2);
    resetBoolArray(levelButtonsHovered, LEVEL_COUNT);
    worldsHovered = false;
    skinsHovered  = false;
    exitHovered   = false;
    selectedLevel = 0;
    worldsMessageTimer = 0.0f;
    skinsPressed  = false;
    exitPressed   = false;

    loadSkinIcons();
}

MenuState::~MenuState()
{
    unloadSkinIcons();
}

void MenuState::loadSkinIcons()
{
    if (skinIconsLoaded) return;
    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        const std::string folder = std::string("src/assets/characters/") +
                                   CHARACTER_SKINS[i].folder + "/" +
                                   CHARACTER_SKINS[i].prefix;
        std::string path = folder + "_portrait.png";
        if (!AssetManager::instance().exists(path.c_str())) {
            path = folder + "_idle.png";
        }
        skinIcons[i] = AssetManager::instance().texture(path.c_str());
        if (skinIcons[i].id != 0) {
            GenTextureMipmaps(&skinIcons[i]);
            SetTextureFilter(skinIcons[i], TEXTURE_FILTER_TRILINEAR);
        }
    }
    skinIconsLoaded = true;
}

void MenuState::unloadSkinIcons()
{
    for (Texture2D& icon : skinIcons) {
        if (icon.id != 0) {
            AssetManager::release(icon);
            icon = {};
        }
    }
    skinIconsLoaded = false;
}

void MenuState::resume()
{
    // La ventana pudo cambiar de tamaño mientras jugábamos (update no corría)
    updateLayout();

    resetBoolArray(playerTabsHovered, 2);
    resetBoolArray(levelButtonsHovered, LEVEL_COUNT);
    worldsHovered = false;
    skinsHovered  = false;
    exitHovered   = false;
    selectedLevel = 0;
    skinsPressed  = false;
    exitPressed   = false;
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
}

void MenuState::handleInput()
{
    Vector2 mousePos = GetMousePosition();
    bool anyHovered  = false;

    // Pestañas de modo
    for (int i = 0; i < 2; i++) {
        playerTabsHovered[i] = CheckCollisionPointRec(mousePos, playerTabs[i]);
        if (playerTabsHovered[i]) {
            anyHovered = true;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selectedPlayers = i + 1;
            }
        }
    }

    // Botones de nivel
    for (int i = 0; i < LEVEL_COUNT; i++) {
        const bool unlocked = GameProgress::isLevelUnlocked(i + 1);
        levelButtonsHovered[i] = unlocked && CheckCollisionPointRec(mousePos, levelButtons[i]);
        if (levelButtonsHovered[i]) {
            anyHovered = true;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selectedLevel = i + 1;
            }
        }
    }

    // Botones de utilidad
    worldsHovered = CheckCollisionPointRec(mousePos, worldsButton);
    skinsHovered  = CheckCollisionPointRec(mousePos, skinsButton);
    exitHovered   = CheckCollisionPointRec(mousePos, exitButton);
    anyHovered    = anyHovered || worldsHovered || skinsHovered || exitHovered;

    SetMouseCursor(anyHovered ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);

    // Solo hay un mundo: de momento el botón avisa de que llegarán más
    if (worldsHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) worldsMessageTimer = 2.0f;
    if (skinsHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) skinsPressed = true;
    if (exitHovered  && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) exitPressed  = true;
}

void MenuState::update(float deltaTime)
{
    if (worldsMessageTimer > 0.0f) {
        worldsMessageTimer -= deltaTime;
    }

    if (IsWindowResized()) { updateLayout(); }

    if (selectedLevel > 0) {
        const int lvl = selectedLevel;
        selectedLevel = 0;
        SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        stateMachine->addState(std::make_unique<PlayState>(selectedPlayers, lvl), false);
    } else if (skinsPressed) {
        skinsPressed = false;
        SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        stateMachine->addState(std::make_unique<SkinSelectState>(selectedPlayers), false);
    } else if (exitPressed) {
        exitPressed = false;
        SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        stateMachine->removeState(true);
    }
}

void MenuState::render()
{
    using UiTheme::ButtonState;
    const float screenWidth  = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());

    UiTheme::drawBackground();
    UiTheme::drawLogo(screenWidth / 2.0f, screenHeight * 14.0f / 640.0f, 400.0f);

    // Pestañas 1P / 2P: la elegida lleva halo azul
    const char* tabLabels[2] = { "1 JUGADOR", "2 JUGADORES" };
    for (int i = 0; i < 2; i++) {
        const ButtonState state = selectedPlayers == i + 1 ? ButtonState::Selected
                                : playerTabsHovered[i]     ? ButtonState::Hover
                                                           : ButtonState::Normal;
        UiTheme::drawSplatButton(playerTabs[i], tabLabels[i], state, i, 16.0f);
    }

    // Botones de nivel: completado (✓), desbloqueado o bloqueado según el progreso
    for (int i = 0; i < LEVEL_COUNT; i++) {
        const bool unlocked = GameProgress::isLevelUnlocked(i + 1);
        const ButtonState state = !unlocked              ? ButtonState::Locked
                                : levelButtonsHovered[i] ? ButtonState::Hover
                                                         : ButtonState::Normal;
        const char* label = unlocked
            ? TextFormat("NIVEL %d", i + 1)
            : TextFormat("NIVEL %d  ·  BLOQUEADO", i + 1);
        UiTheme::drawSplatButton(levelButtons[i], label, state, 2 + i % 3,
                                 unlocked ? 22.0f : 18.0f);
        if (GameProgress::isLevelCompleted(i + 1)) {
            UiTheme::drawCheck({ levelButtons[i].x + levelButtons[i].width - 6.0f,
                                 levelButtons[i].y + levelButtons[i].height / 2.0f },
                               11.0f);
        }
    }

    // Mundos + mundo actual
    UiTheme::drawSplatButton(worldsButton, "MUNDOS",
                             worldsHovered ? ButtonState::Hover : ButtonState::Normal,
                             5, 20.0f);
    const WorldInfo& world = getCurrentWorld();
    UiTheme::drawTag(worldsTag, worldsMessageTimer > 0.0f
                                    ? "¡Próximamente!"
                                    : TextFormat("Mundo %d · %s", world.number, world.name));

    // Aspectos + aspecto actual (icono y nombre)
    UiTheme::drawSplatButton(skinsButton, "ASPECTOS",
                             skinsHovered ? ButtonState::Hover : ButtonState::Normal,
                             3, 20.0f);
    const CharacterSkin skin = getSelectedCharacterSkin();
    const Texture2D* icon = nullptr;
    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        if (CHARACTER_SKINS[i].skin == skin) icon = &skinIcons[i];
    }
    // Con 2 jugadores se ven las dos skins (el icono es el del jugador 1)
    const char* skinText = selectedPlayers == 2
        ? TextFormat("%s / %s", getCharacterSkinInfo(skin).name,
                     getCharacterSkinInfo(getSelectedCharacterSkin(1)).name)
        : getCharacterSkinInfo(skin).name;
    UiTheme::drawTag(skinsTag, skinText, icon);

    UiTheme::drawSplatButton(exitButton, "SALIR",
                             exitHovered ? ButtonState::Hover : ButtonState::Normal,
                             1, 20.0f);
}
