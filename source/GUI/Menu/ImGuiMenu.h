#pragma once

#include <SDL3/SDL.h>

// Dear ImGui over the game, the in-game settings menu (GraphicsMenu.cpp's window) and the console (Console.cpp). F11
// opens and closes the menu, Esc and its window's close button close it. Open, like sa-mp's scoreboard, it has the mouse
// and the game keeps the keyboard; the console has both. librw draws them over the finished frame, after the gamma
// curve, so screenshots don't have them
class CImGuiMenu
{
public:
    // once the window and the device are there; the menu stays off if it can't start
    static void Init(SDL_Window* pWindow);
    // before the device goes
    static void Shutdown();

    // the menu or the console
    static bool IsOpen();
    // the menu
    static void SetOpen(bool bOpen);

    // a menu text field has the focus or the console is open, the keyboard is theirs
    static bool WantsTextInput();

    // an event of the pump, true if the menu took it. the window's own events go to it and on to the game
    static bool ProcessEvent(const SDL_Event& event);
    // the menu's frame, built before the game's frame is shown, which draws it
    static void Frame();
};
