// places and sizes on the 640 x 448 screen scaled to the real one
#pragma once

#include "Draw.h"

// the screen the HUD's, the front end's and the scripts' coordinates are written for (the PS2's 640 x 448)
#define DEFAULT_SCREEN_WIDTH 640.0f
#define DEFAULT_SCREEN_HEIGHT 448.0f

// a size on a 640 x 448 screen scaled to this one
#define SCREEN_SCALE_X(a) ((a) * ((float)CDraw::GetScreenWidth() / DEFAULT_SCREEN_WIDTH))
#define SCREEN_SCALE_Y(a) ((a) * ((float)CDraw::GetScreenHeight() / DEFAULT_SCREEN_HEIGHT))

// the fixed 2d ui (hud, radar, menu, loading screen, big messages) looks like sa-mp's hud stretched over a
// 16:9 screen at any aspect instead of stretching further: a 640 x 448 unit is SCREEN_UNIT_ASPECT times wider than
// high, the whole scaled by the largest ScreenScale that fits, with places anchored to the screen's left, right, top,
// bottom or centre; full-screen things and sa-mp's textdraws keep SCREEN_SCALE_X / SCREEN_SCALE_Y

// a 640 x 448 unit's width over its height on a 16:9 screen
#define SCREEN_UNIT_ASPECT ((16.0f / 9.0f) / (DEFAULT_SCREEN_WIDTH / DEFAULT_SCREEN_HEIGHT))

// pixels per vertical unit (a horizontal unit is SCREEN_UNIT_ASPECT of them)
inline float ScreenScale()
{
    float x = (float)CDraw::GetScreenWidth() / (DEFAULT_SCREEN_WIDTH * SCREEN_UNIT_ASPECT);
    float y = (float)CDraw::GetScreenHeight() / DEFAULT_SCREEN_HEIGHT;
    return x < y ? x : y;
}

// a width or a height on the 640 x 448 screen
inline float ScreenSizeX(float a)
{
    return a * ScreenScale() * SCREEN_UNIT_ASPECT;
}

inline float ScreenSizeY(float a)
{
    return a * ScreenScale();
}

// an x on the 640 x 448 screen kept at the same distance from the left, the right or the centre
inline float ScreenLeft(float x)
{
    return ScreenSizeX(x);
}

inline float ScreenRight(float x)
{
    return (float)CDraw::GetScreenWidth() - ScreenSizeX(DEFAULT_SCREEN_WIDTH - x);
}

inline float ScreenCentreX(float x)
{
    return (float)CDraw::GetScreenWidth() * 0.5f + ScreenSizeX(x - DEFAULT_SCREEN_WIDTH * 0.5f);
}

// a y on the 640 x 448 screen kept at the same distance from the top, the bottom or the centre
inline float ScreenTop(float y)
{
    return ScreenSizeY(y);
}

inline float ScreenBottom(float y)
{
    return (float)CDraw::GetScreenHeight() - ScreenSizeY(DEFAULT_SCREEN_HEIGHT - y);
}

inline float ScreenCentreY(float y)
{
    return (float)CDraw::GetScreenHeight() * 0.5f + ScreenSizeY(y - DEFAULT_SCREEN_HEIGHT * 0.5f);
}

// the hud's and radar's 1 / 640 and 1 / 448 as variables; sa-mp's textdraws scale by them
inline float gfHudScaleX = 1.0f / DEFAULT_SCREEN_WIDTH;
inline float gfHudScaleY = 1.0f / DEFAULT_SCREEN_HEIGHT;
// the hud and radar scale by ScreenSizeX and ScreenSizeY (the code's `screenWidth - HUD_SCALE_X(a)` and
// `screenHeight - HUD_SCALE_Y(a)` places then stay anchored to the right and the bottom)
#define HUD_SCALE_X(a) ScreenSizeX(a)
#define HUD_SCALE_Y(a) ScreenSizeY(a)
// a width as many pixels as the same height, for what stays round (the radar, its blips, the crosshair, the scope)
#define HUD_SCALE_SQUARE(a) ScreenSizeY(a)
