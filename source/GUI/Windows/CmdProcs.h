#pragma once

// client-side /commands handled without the server

void cmdQuit(char* params);
void cmdSavePos(char* params);
void cmdRawSave(char* params);
void cmdPageSize(char* params);
void cmdFontSize(char* params);
void cmdTimestamp(char* params);
void cmdNameTagStatus(char* params);
void cmdTestDeathWindow(char* params);
void cmdHeadMove(char* params);
void cmdFpsLimit(char* params);
void cmdMem(char* params);
void cmdInterior(char* params);
void cmdRcon(char* params);
void cmdAudioMsg(char* params);
void cmdDebugLabels(char* params);
void cmdCameraTargetLabels(char* params);
void cmdToggleObjectLight(char* params);
void cmdCmpStat(char* params);

// toggles samp keeps for its renderers
extern bool g_bShowVehicleInfo;
extern bool g_bCameraTargetLabels;
extern bool g_bObjectLighting;

// /dl vehicle info and /ctd camera target labels, drawn with the world space gui
void ClientDrawDebugLabels();

// registers the commands above, plain text goes to NetSendChat and unknown commands to NetSendCommand
void SetupCommands();

class CObject;

// false when /togobjlight turned script object lighting off
bool ObjectLightingEnabled(CObject* pObject);
