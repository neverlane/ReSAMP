// Mod Loader's in-game menu (the original's menu.cpp): "Mod Configuration" on the options screen and its three
// screens, SCR_ML_MAIN, SCR_ML_MODS and SCR_ML_MOD in aScreens. The frontend draws and runs them as its own; this
// keeps what they show, their texts and what their entries do
#pragma once

#include "../Core/_types.h"

class CModLoaderMenu
{
public:
    static char* GetText(const char* pKey);            // the ML_ keys' texts, the fixed ones and those of the mods, NULL for another key

    // an entry the frontend neither draws nor lets the cursor on: "Mod Configuration" without the mod loader, the mods
    // screen's entries past the page's mods
    static bool IsOptionHidden(int8 screen, int32 option);
    static char* GetOptionValue(uint8 action);                       // what an entry of the mod loader's shows on its right, NULL for none
    static char* GetHelperKey(int8 screen, int32 option);            // the helper text's key for the screen's option, NULL for none

    static void ProcessOption(uint8 action, int8 LeftRight);            // an entry's action: entering it (LeftRight 0) or left and right on it
    static bool OpenModsPage();                                         // fills the mods screen, false (and the error) if there are no mods
    static bool OpenModPage(int32 option);                              // the mod of the mods screen's option for the mod screen, false if there's none
    // the mods screen's typed keywords and left and right through the pages: true if it took LeftRight
    static bool ProcessScreenInput(int8 screen, int8 LeftRight);
    static void OnScreenChange(int8 previous, int8 current);
};
