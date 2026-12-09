#pragma once

#include <cstddef>

enum class CharacterSkin {
    Mayo,
    Ketchup
};

struct CharacterSkinInfo {
    CharacterSkin skin;
    const char* name;
    const char* folder;
    const char* prefix;
};

inline constexpr CharacterSkinInfo CHARACTER_SKINS[] = {
    {CharacterSkin::Mayo, "Mayo", "mayo", "mayo"},
    {CharacterSkin::Ketchup, "Ketchup", "ketchup", "ketchup"}
};

inline constexpr std::size_t CHARACTER_SKIN_COUNT =
    sizeof(CHARACTER_SKINS) / sizeof(CHARACTER_SKINS[0]);

inline const CharacterSkinInfo& getCharacterSkinInfo(CharacterSkin skin)
{
    for (const CharacterSkinInfo& info : CHARACTER_SKINS) {
        if (info.skin == skin) {
            return info;
        }
    }
    return CHARACTER_SKINS[0];
}

inline constexpr int MAX_SKIN_PLAYERS = 2;

// Skin elegida por cada jugador (0 = jugador 1, 1 = jugador 2).
// Por defecto el jugador 1 es Mayo y el jugador 2 Ketchup.
inline CharacterSkin* selectedCharacterSkinStorage()
{
    static CharacterSkin selectedSkins[MAX_SKIN_PLAYERS] = {CharacterSkin::Mayo,
                                                           CharacterSkin::Ketchup};
    return selectedSkins;
}

inline int clampSkinPlayer(int player)
{
    return player < 0 ? 0 : (player >= MAX_SKIN_PLAYERS ? MAX_SKIN_PLAYERS - 1 : player);
}

inline CharacterSkin getSelectedCharacterSkin(int player = 0)
{
    return selectedCharacterSkinStorage()[clampSkinPlayer(player)];
}

// Los dos jugadores nunca llevan la misma skin: si uno elige la del otro, se intercambian
inline void setSelectedCharacterSkin(CharacterSkin skin, int player = 0)
{
    CharacterSkin* skins = selectedCharacterSkinStorage();
    const int self = clampSkinPlayer(player);
    const CharacterSkin chosen = getCharacterSkinInfo(skin).skin;
    for (int other = 0; other < MAX_SKIN_PLAYERS; ++other) {
        if (other != self && skins[other] == chosen) {
            skins[other] = skins[self];
        }
    }
    skins[self] = chosen;
}
