#pragma once

#include "core/GameState.hpp"
#include "entities/CharacterSkin.hpp"
#include <raylib.h>

class SkinSelectState : public GameState
{
public:
    explicit SkinSelectState(int numPlayers = 1);
    ~SkinSelectState() override;

    void init() override;
    void handleInput() override;
    void update(float deltaTime) override;
    void render() override;

    void pause() override {}
    void resume() override {}

private:
    Texture2D previews[CHARACTER_SKIN_COUNT] = {};
    Rectangle skinCards[CHARACTER_SKIN_COUNT] = {};
    Rectangle backButton = {};
    int numPlayers = 1;
    std::size_t selectedIndex[MAX_SKIN_PLAYERS] = {};
    bool backHovered = false;
    bool backPressed = false;

    void updateLayout();
    void selectSkin(int player, std::size_t index);
    void syncSelection();
    int ownerOf(std::size_t index) const;  // jugador que lleva esa skin, o -1
};
