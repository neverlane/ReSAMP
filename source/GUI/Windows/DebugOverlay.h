#pragma once

struct ImDrawList;

// sampfuncs' fps counter in the corner and debug lines: frame times, memory, pools, culling. The console's fps and
// dbg_overlay show them
class CDebugOverlay
{
public:
    static void Init();            // its commands, after CConsole::Init
    static void InitFonts();

    static bool IsVisible();
    static bool Update();                         // each frame the menu's run for the console or the overlay, before Draw: whether the overlay's to be drawn again
    static void Draw(float fFontSize);            // in imgui's frame, at the font size of the menu
    // the debug overlay's crosshair and how far what's under it is, every frame, outside of imgui's too. false if it's off
    static bool DrawCrosshair(ImDrawList* pDrawList, float fFontSize);
};
