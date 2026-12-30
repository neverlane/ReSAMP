#pragma once

static const float CONSOLE_BASE_FONT_SIZE = 13.0f;            // the font height sampfuncs' sizes are for, they grow with the menu's font past it

// sampfuncs' console on imgui: the window of Core/Console.h's lines, commands and options. toggleconsole opens and closes it, its
// place is in the con_ variables
class CConsoleWindow
{
public:
    static void Init();            // after CConsole::Init
    static void Shutdown();
    static void InitFonts();

    static bool IsOpen();
    static void SetOpen(bool bOpen);

    static void Draw(float fFontSize);            // in imgui's frame, at the font size of the menu
};
