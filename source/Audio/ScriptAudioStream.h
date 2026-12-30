#pragma once

// cleo's audio streams (0AAC-0AC5): local files and http urls played on openal, 3d ones placed around the camera as the mixer's
// sounds are. Their handles are what scripts keep

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;

enum eScriptAudioStreamState
{
    SCRIPT_AUDIO_STREAM_STOPPED = -1,
    SCRIPT_AUDIO_STREAM_PLAYING = 1,
    SCRIPT_AUDIO_STREAM_PAUSED = 2,
};

// 0 if the file can't be opened or decoded. A url connects in the background, one that fails doesn't play
int32 ScriptAudioStreamLoad(const char* pPath, bool b3D);
int32 ScriptAudioStreamLoadMemory(const void* pData, size_t size, bool b3D);            // a file's data, copied
void ScriptAudioStreamRelease(int32 handle);
bool ScriptAudioStreamExists(int32 handle);
void ScriptAudioStreamAction(int32 handle, int32 action);            // cleo's actions: 0 stop (back to the start), 1 play from the start, 2 pause, 3 resume
int32 ScriptAudioStreamGetLength(int32 handle);                      // whole seconds, -1 for no stream
int32 ScriptAudioStreamGetState(int32 handle);
float ScriptAudioStreamGetVolume(int32 handle);
void ScriptAudioStreamSetVolume(int32 handle, float volume);
void ScriptAudioStreamSetLooped(int32 handle, bool bLooped);
void ScriptAudioStreamSetPosition(int32 handle, const CVector& pos);
void ScriptAudioStreamLink(int32 handle, CEntity* pEntity);
void ScriptAudioStreamsProcess();            // every frame, the menu's too: refills the queues, pauses them with the game
void ScriptAudioStreamsReleaseAll();
