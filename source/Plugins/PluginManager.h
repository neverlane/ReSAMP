// the plugins of include/resamp_plugin.h, loaded from the game's folder and its plugins folder
#pragma once

#include <stdint.h>

class CRunningScript;
struct ReSAMPNetMessage;

class CPluginManager
{
public:
    // at startup, once the console and the scripts' memory are there
    static void Initialise();
    static void Shutdown();

    // the plugins' events, see IPlugin
    static void NewGame();
    static void Process();
    // the texts and rectangles their commands made that frame, once CTheScripts::Process cleared its own
    static void SubmitDraws();
    static void Present();
    static void ScriptsStart();
    static void ScriptsStop();
    static void ScriptsProcessed();
    static void ScriptEnded(CRunningScript* pScript);
    // false if a plugin dropped it
    static bool NetMessage(ReSAMPNetMessage& message);
    static void GuiDraw();
    static void DialogResponse(int32_t id, int32_t button, int32_t item, const char* input);
    // true if a plugin kept it
    static bool WindowMessage(uint32_t message, uintptr_t wparam, intptr_t lparam);
};
