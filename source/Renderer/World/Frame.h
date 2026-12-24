// what a frame draws, in the order App/Frame.cpp calls it
#pragma once

#include "../../Core/_types.h"

// the settings for the low level renderer
void UpdateRenderSettings();
// the world's state for the low level renderer, after it's processed
void UpdateRenderEnv();

bool DoRWStuffStartOfFrame(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha);
// with the sky
bool DoRWStuffStartOfFrame_Horizon(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha);
void RenderScene();
void RenderEffects();
void Render2dStuff();
void drawMenu();
void DoFade();
void Render2dStuffAfterFade();
