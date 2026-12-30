#pragma once

#include "../Core/_types.h"

void DoRWStuffEndOfFrame();
void InitialiseGame();
void WaitForDrawing();            // the render thread is done with the last frame. who draws or reads the gpu on the game's thread waits first
void StopDrawing();

// the last game frame's phases, in nanoseconds
struct FrameTimings
{
    uint64 update;
    uint64 wait;
    uint64 build;            // all that the frame draws put in its list
    uint64 net;
    uint64 draw;               // the list drawn, on the render thread
    uint64 present;            // the frame's end there
};
const FrameTimings& GetFrameTimings();
