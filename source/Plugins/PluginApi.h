// the game's side of include/resamp_plugin.h
#pragma once

#include <resamp_plugin.h>

#include <string>

class CEntity;

IReSAMP* GetPluginApi();
// before any plugin's loaded
void PluginApiInitialise();

// around the plugins' frame: from the first one on their commands run, the texts and rectangles they made are taken
void PluginApiBeginFrame();
void PluginApiEndFrame();
// and given back once the scripts cleared theirs
void PluginApiSubmitDraws();

// there's a player in the world
bool PluginApiIsGameLoaded();
// a plugin created it and may destroy it, all are forgotten with their game
void PluginApiOwnEntity(eReSAMPEntity type, int32_t handle);
void PluginApiForgetEntities();
// NULL for a bad handle
CEntity* PluginApiGetEntity(eReSAMPEntity type, int32_t handle);
IEntities* PluginApiGetEntities();
IWorld* PluginApiGetWorld();
IPeds* PluginApiGetPeds();
IVehicles* PluginApiGetVehicles();
ICamera* PluginApiGetCamera();
IInput* PluginApiGetInput();
IRender* PluginApiGetRender();
ISamp* PluginApiGetSamp();
ISampScreen* PluginApiGetSampScreen();
IGui* PluginApiGetGui();

// sa-mp's raknet events and its gui to the plugins
void PluginApiHookNet(bool bHook);
void PluginApiHookGui(bool bHook);
// each frame: the chat's commands and the dialog's answers
void PluginApiProcessSamp();
// the bit streams go with the scripts' memory
void PluginApiFreeBitStreams();

// between utf-8 and the server's charset, NULL is an empty text
std::string PluginApiToUtf8(const char* text);
std::string PluginApiFromUtf8(const char* text);
