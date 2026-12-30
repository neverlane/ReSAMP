#pragma once

void cmdQuit(char* params);
void cmdSavePos(char* params);
void cmdRawSave(char* params);
void cmdPageSize(char* params);
void cmdFontSize(char* params);
void cmdTimestamp(char* params);
void cmdNameTagStatus(char* params);
void cmdHeadMove(char* params);
void cmdFpsLimit(char* params);
void cmdInterior(char* params);
void cmdRcon(char* params);
void cmdAudioMsg(char* params);
void cmdDebugLabels(char* params);
void cmdCameraTargetLabels(char* params);

extern bool g_bShowVehicleInfo;
extern bool g_bCameraTargetLabels;

void ClientDrawDebugLabels();            // /dl vehicle info and /ctd camera target labels, drawn with the world space gui

void SetupCommands();            // registers the commands above, plain text goes to NetSendChat and unknown commands to NetSendCommand
