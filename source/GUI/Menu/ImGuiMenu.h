#pragma once

#include <SDL3/SDL.h>

struct ImFont;

// Dear ImGui over the game, the in-game settings menu (GraphicsMenu.cpp's window) and the console (ConsoleWindow.cpp). F11
// opens and closes the menu, Esc and its window's close button close it. Open, like sa-mp's scoreboard, it has the mouse
// and the game keeps the keyboard; the console has both. librw draws them over the finished frame, after the gamma
// curve, so screenshots don't have them
class CImGuiMenu
{
public:
    static void Init(SDL_Window* pWindow);                               // once the window and the device are there; the menu stays off if it can't start
    static ImFont* AddFont(const char* faceName, int weight);            // a font of the system's, NULL (the menu's own) if there's none
    static void Shutdown();

    static bool IsOpen();
    static void SetOpen(bool bOpen);
    static void ToggleConsole();

    static bool WantsTextInput();            // a menu text field has the focus or the console is open, the keyboard is theirs

    static bool ProcessEvent(const SDL_Event& event);            // an event of the pump, true if the menu took it. the window's own events go to it and on to the game
    static void Frame();
};
