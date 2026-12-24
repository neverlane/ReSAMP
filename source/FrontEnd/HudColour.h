#pragma once

#include "../Core/_types.h"
#include "../Renderer/Color.h"

enum
{
    HUD_COLOUR_RED,
    HUD_COLOUR_GREEN,
    HUD_COLOUR_DARKBLUE,
    HUD_COLOUR_LIGHTBLUE,
    HUD_COLOUR_WHITE,
    HUD_COLOUR_BLACK,
    HUD_COLOUR_YELLOW,
    HUD_COLOUR_PURPLE,
    HUD_COLOUR_GREY,
    HUD_COLOUR_DARKRED,
    HUD_COLOUR_DARKGREEN,
    HUD_COLOUR_LIGHTYELLOW,
    HUD_COLOUR_DARKBLUE_FRONTEND,
    HUD_COLOUR_DARKBLUE_RADAR,
    HUD_COLOUR_ENTRYEXIT_YELLOW,
    HUD_COLOUR_MAX_COLOURS,
};

// the game's palette: the hud's, the menu's, the radar's and the text's colours
class CHudColours
{
public:
    CRGBA value[HUD_COLOUR_MAX_COLOURS];
    CHudColours()
    {
        SetRGBAValue(HUD_COLOUR_RED, 180, 25, 29, 255);
        SetRGBAValue(HUD_COLOUR_GREEN, 54, 104, 44, 255);
        SetRGBAValue(HUD_COLOUR_DARKBLUE, 50, 60, 127, 255);
        SetRGBAValue(HUD_COLOUR_LIGHTBLUE, 172, 203, 241, 255);
        SetRGBAValue(HUD_COLOUR_WHITE, 225, 225, 225, 255);
        SetRGBAValue(HUD_COLOUR_BLACK, 0, 0, 0, 255);
        SetRGBAValue(HUD_COLOUR_YELLOW, 144, 98, 16, 255);
        SetRGBAValue(HUD_COLOUR_PURPLE, 168, 110, 252, 255);
        SetRGBAValue(HUD_COLOUR_GREY, 150, 150, 150, 255);
        SetRGBAValue(HUD_COLOUR_DARKRED, 104, 15, 17, 255);
        SetRGBAValue(HUD_COLOUR_DARKGREEN, 38, 71, 31, 255);
        SetRGBAValue(HUD_COLOUR_LIGHTYELLOW, 226, 192, 99, 255);
        SetRGBAValue(HUD_COLOUR_DARKBLUE_FRONTEND, 74, 90, 107, 255);
        SetRGBAValue(HUD_COLOUR_DARKBLUE_RADAR, 20, 25, 200, 255);
        SetRGBAValue(HUD_COLOUR_ENTRYEXIT_YELLOW, 255, 255, 0, 255);
    }
    CRGBA GetRGBA(uint8 colour_id) const
    {
        return value[colour_id];
    }
    CRGBA GetRGB(uint8 colour_id, uint8 alpha) const
    {
        const CRGBA& colour = value[colour_id];
        return CRGBA(colour.red, colour.green, colour.blue, alpha);
    }
    // 0xRRGGBBAA
    uint32 GetIntColour(uint8 colour_id) const
    {
        const CRGBA& colour = value[colour_id];
        return ((uint32)colour.red << 24) | (colour.green << 16) | (colour.blue << 8) | colour.alpha;
    }

private:
    void SetRGBAValue(uint8 colour_id, uint8 r, uint8 g, uint8 b, uint8 a)
    {
        value[colour_id] = CRGBA(r, g, b, a);
    }
};

inline CHudColours HudColour;
