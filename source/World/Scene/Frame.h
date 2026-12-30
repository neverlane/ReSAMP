// what a frame draws, in the order App/Frame.cpp calls it: with a list begun, it's all put in the list and drawn from it later
#pragma once

#include "../../Core/_types.h"
#include "../../Renderer/RwStuff/Lights.h"

void UpdateRenderSettings();
void UpdateRenderEnv();

bool DoRWStuffStartOfFrame(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha);
bool DoRWStuffStartOfFrame_Horizon(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha);
// all its entities are put in lists of draws at its start, and drawn from them up to RenderFirstPersonVehicle. bOnWorker:
// the peds and vehicles by workers, meanwhile
void RenderScene(bool bOnWorker = false);
void RenderWeaponPeds();
int32 GetScenePartJob();               // which of the NUM_SCENE_PART_JOBS jobs that draw the scene's parts this thread is in, 0 also for the main one
bool DrawRadarList();                  // the radar where a worker has it in a list, false where none does
void WaitForSceneCollect();            // until the workers have what they draw in their lists, and read nothing of the game's any more
void StartSceneCollect();              // the workers begin with their entities while the main thread gets the rest of the frame ready
void WaitForSceneBuild();              // until all that's put in lists by workers is
void EndSceneParts();                  // when all is drawn: until the workers have recorded the parts of it
void RenderEffects();
void Render2dStuff();
void drawMenu();
void DoFade();
void Render2dStuffAfterFade();
