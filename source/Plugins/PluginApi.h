#pragma once

#include <resamp_plugin.h>

#include <string>

class CEntity;

IReSAMP* GetPluginApi();
void PluginApiInitialise();            // before any plugin's loaded

void PluginApiBeginFrame();            // around the plugins' frame: from the first one on their commands run, the texts and rectangles they made are taken
void PluginApiEndFrame();
void PluginApiSubmitDraws();            // and given back once the scripts cleared theirs

bool PluginApiIsGameLoaded();                                           // there's a player in the world
void PluginApiOwnEntity(eReSAMPEntity type, int32_t handle);            // a plugin created it and may destroy it, all are forgotten with their game
void PluginApiForgetEntities();
CEntity* PluginApiGetEntity(eReSAMPEntity type, int32_t handle);            // NULL for a bad handle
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

void PluginApiHookNet(bool bHook);            // sa-mp's raknet events and its gui to the plugins
void PluginApiHookGui(bool bHook);
void PluginApiProcessSamp();               // each frame: the chat's commands and the dialog's answers
void PluginApiFreeBitStreams();            // the bit streams go with the scripts' memory

std::string PluginApiToUtf8(const char* text);            // between utf-8 and the server's charset, NULL is an empty text
std::string PluginApiFromUtf8(const char* text);
