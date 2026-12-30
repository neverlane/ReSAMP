#pragma once

#include "../Core/_types.h"

// the menu's settings as the console's variables, kept in console.cfg. The values stay where the game reads them
class CMenuSettings
{
public:
    static bool HasLoaded();              // console.cfg had some of them
    static bool HasFpsLimit();            // cl_fps_max has a limit from console.cfg, sa-mp.cfg's isn't used then
    static void Apply();
    static void SetLanguage(int32 language);
};
