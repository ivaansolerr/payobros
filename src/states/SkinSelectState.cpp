#include "core/AssetManager.hpp"
#include "SkinSelectState.hpp"
#include "core/StateMachine.hpp"
#include "ui/UiTheme.hpp"
#include <algorithm>
#include <cmath>
#include <string>

SkinSelectState::SkinSelectState(int numPlayers)
    : numPlayers(numPlayers >= 2 ? 2 : 1) {}

SkinSelectState::~SkinSelectState()
{
    for (Texture2D& preview : previews) {
        if (preview.id != 0) {
            AssetManager::release(preview);
        }
    }
}

void SkinSelectState::init()
{
    syncSelection();
    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        const CharacterSkinInfo& skin = CHARACTER_SKINS[i];

        // Retrato en alta resolución; si la skin no lo tiene, el sprite idle
        const std::string folder =
            std::string("src/assets/characters/") + skin.folder + "/" +
            skin.prefix;
        std::string path = folder + "_portrait.png";
        if (!AssetManager::instance().exists(path.c_str())) {
            path = folder + "_idle.png";
        }
        previews[i] = AssetManager::instance().texture(path.c_str());
        if (previews[i].id == 0) {
            TraceLog(LOG_ERROR, "SKINS: no se pudo cargar la vista previa %s",
                     path.c_str());
        } else {
            // El retrato se dibuja reducido: con mipmaps no salen dientes de sierra
            GenTextureMipmaps(&previews[i]);
            SetTextureFilter(previews[i], TEXTURE_FILTER_TRILINEAR);
        }
    }
    updateLayout();
}

void SkinSelectState::updateLayout()
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    // Distribución pensada para 960x640: las alturas se escalan con la ventana
    const float scaleY = screenHeight / 640.0f;
    constexpr float cardWidth = 210.0f;
    constexpr float cardHeight = 290.0f;
    constexpr float gap = 30.0f;
    const float totalWidth = cardWidth * static_cast<float>(CHARACTER_SKIN_COUNT) +
                             gap * static_cast<float>(CHARACTER_SKIN_COUNT - 1);
    const float startX = (screenWidth - totalWidth) / 2.0f;

    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        skinCards[i] = {
            startX + static_cast<float>(i) * (cardWidth + gap),
            160.0f * scaleY,
            cardWidth,
            cardHeight
        };
    }

    backButton = {(screenWidth - 220.0f) / 2.0f, 500.0f * scaleY, 220.0f, 40.0f};
}

// Lee la skin de cada jugador (al elegir una, la del otro puede cambiar por intercambio)
void SkinSelectState::syncSelection()
{
    for (int p = 0; p < MAX_SKIN_PLAYERS; ++p) {
        selectedIndex[p] = 0;
        for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
            if (CHARACTER_SKINS[i].skin == getSelectedCharacterSkin(p)) {
                selectedIndex[p] = i;
            }
        }
    }
}

int SkinSelectState::ownerOf(std::size_t index) const
{
    for (int p = 0; p < numPlayers; ++p) {
        if (selectedIndex[p] == index) return p;
    }
    return -1;
}

void SkinSelectState::selectSkin(int player, std::size_t index)
{
    if (index >= CHARACTER_SKIN_COUNT || player < 0 || player >= numPlayers) {
        return;
    }

    setSelectedCharacterSkin(CHARACTER_SKINS[index].skin, player);
    syncSelection();
}

void SkinSelectState::handleInput()
{
    if (IsKeyPressed(KEY_ESCAPE)) {
        backPressed = true;
    }

    // 1 jugador: flechas o A/D. 2 jugadores: el J1 usa A/D y el J2 las flechas
    const int arrowsPlayer = numPlayers == 2 ? 1 : 0;
    const auto step = [&](int player, int delta) {
        const std::size_t next = (selectedIndex[player] + CHARACTER_SKIN_COUNT + delta) %
                                 CHARACTER_SKIN_COUNT;
        selectSkin(player, next);
    };
    if (IsKeyPressed(KEY_A)) step(0, -1);
    if (IsKeyPressed(KEY_D)) step(0, 1);
    if (IsKeyPressed(KEY_LEFT)) step(arrowsPlayer, -1);
    if (IsKeyPressed(KEY_RIGHT)) step(arrowsPlayer, 1);

    const Vector2 mousePosition = GetMousePosition();
    backHovered = CheckCollisionPointRec(mousePosition, backButton);

    bool hoveringSkin = false;
    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        if (CheckCollisionPointRec(mousePosition, skinCards[i])) {
            hoveringSkin = true;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selectSkin(0, i);
            } else if (numPlayers == 2 && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                selectSkin(1, i);
            }
        }
    }

    if (backHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        backPressed = true;
    }

    SetMouseCursor(hoveringSkin || backHovered
                       ? MOUSE_CURSOR_POINTING_HAND
                       : MOUSE_CURSOR_DEFAULT);
}

void SkinSelectState::update(float deltaTime)
{
    (void)deltaTime;

    if (IsWindowResized()) {
        updateLayout();
    }

    if (backPressed) {
        backPressed = false;
        SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        stateMachine->removeState(false);
    }
}

void SkinSelectState::render()
{
    using UiTheme::ButtonState;
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float scaleY = static_cast<float>(GetScreenHeight()) / 640.0f;

    UiTheme::drawBackground();
    UiTheme::drawTitle("ASPECTOS", screenWidth / 2.0f, 38.0f * scaleY, 58.0f);
    UiTheme::drawLabel(numPlayers == 2
                           ? "J1: A/D o clic izquierdo  ·  J2: flechas o clic derecho"
                           : "Elige un personaje. Usa las flechas o haz clic.",
                       screenWidth / 2.0f, 120.0f * scaleY, 18.0f);

    for (std::size_t i = 0; i < CHARACTER_SKIN_COUNT; ++i) {
        const Rectangle card = skinCards[i];
        const int owner = ownerOf(i);
        const bool selected = owner >= 0;
        // Fichas de receta algo torcidas; todo su contenido gira con ellas
        const float rotation = selected ? -2.5f : 2.0f;
        const Vector2 center = {card.x + card.width / 2.0f,
                                card.y + card.height / 2.0f};
        const float radians = rotation * DEG2RAD;
        const auto place = [&](float localX, float localY) {
            // localX/Y: posición respecto al centro de la ficha sin girar
            return Vector2{
                center.x + localX * std::cos(radians) - localY * std::sin(radians),
                center.y + localX * std::sin(radians) + localY * std::cos(radians)};
        };

        UiTheme::drawPaperCard(card, rotation);
        if (selected) {
            // Charco de mayonesa a los pies del personaje elegido
            UiTheme::drawTextureCentered(UiTheme::splatTexture(2),
                                         place(0.0f, 58.0f), {180.0f, 62.0f},
                                         rotation);
        }

        const Texture2D& preview = previews[i];
        if (preview.id != 0) {
            const float drawHeight = 190.0f;
            const float drawWidth = std::min(
                card.width - 24.0f, preview.width * drawHeight / preview.height);
            UiTheme::drawTextureCentered(preview, place(0.0f, -32.0f),
                                         {drawWidth, drawHeight}, rotation);
        }

        UiTheme::drawTextCentered(CHARACTER_SKINS[i].name, place(0.0f, 86.0f),
                                  22.0f,
                                  selected ? UiTheme::BLUE_TEXT
                                           : Color{90, 70, 50, 255},
                                  rotation);
        if (selected) {
            const char* tag = numPlayers == 2
                                  ? (owner == 0 ? "JUGADOR 1" : "JUGADOR 2")
                                  : "SELECCIONADA";
            const Color tagColor = numPlayers == 2 && owner == 0
                                       ? Color{196, 40, 40, 255}
                                       : UiTheme::BLUE_TEXT;
            UiTheme::drawTextCentered(tag, place(0.0f, 114.0f), 13.0f, tagColor,
                                      rotation);
        }
        UiTheme::drawTape(place(-62.0f, -card.height / 2.0f + 2.0f), rotation + 4.0f);
        UiTheme::drawTape(place(62.0f, -card.height / 2.0f + 2.0f), rotation - 4.0f);
    }

    UiTheme::drawSplatButton(backButton, "VOLVER",
                             backHovered ? ButtonState::Hover : ButtonState::Normal,
                             5, 22.0f);
}
