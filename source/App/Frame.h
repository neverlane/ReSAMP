// Frame.cpp's functions and globals that other units use
#pragma once

#include "../Core/_types.h"

// sa-mp's network, the plugins and the present
void DoRWStuffEndOfFrame();
void InitialiseGame();

// the last game frame's phases, in nanoseconds
struct FrameTimings
{
    uint64 update;  // the world and the audio
    uint64 scene;   // the render lists and the 3d
    uint64 ui;      // the menu, the fade and the gui
    uint64 net;     // sa-mp's frame
    uint64 present; // the rest of the frame's end
};
const FrameTimings& GetFrameTimings();
