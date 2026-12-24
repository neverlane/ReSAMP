#include "CmdProcs.h"

#include "../../App/Skeleton.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Platform/platform.h"
#include "../../Network/LocalPlayer.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/ActorPool.h"
#include "../../Network/Pools/ObjectPool.h"
#include "../../Network/Pools/PlayerPool.h"
#include "../../Network/Pools/VehiclePool.h"
#include "../../Network/RemotePlayer.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Objects/Object.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Streaming/StreamingUtil.h"
#include "../ClientConfig.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../Gui.h"
#include "../Labels/Label.h"
#include "ChatWindow.h"
#include "CmdWindow.h"
#include "Console.h"
#include "DeathWindow.h"

#include <SDL3/SDL_events.h>

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool g_bShowVehicleInfo;
bool g_bCameraTargetLabels;
bool g_bObjectLighting = true;

void cmdQuit(char*)
{
    // deviation: sa-mp's PostQuitMessage, whose WM_QUIT sdl's event loop drops; the quit event ends the game as
    // closing the window does
    SDL_Event event = {};
    event.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&event);
}

static float HeadingDegrees(CEntity* entity)
{
    float heading = entity->GetHeading() * (180.0f / 3.14159265f);
    if (heading < 0.0f)
        heading += 360.0f;
    return heading;
}

// samp keeps savedpositions/rawpositions in the data dir, rawvehicles in the game dir
static void SavePositionTo(const char* file, bool raw, char* params)
{
    CPlayerPed* ped = FindPlayerPed();
    if (!ped)
        return;
    char path[GAME_MAX_PATH];
    if (strcmp(file, "rawvehicles.txt"))
        snprintf(path, sizeof(path), "%s\\%s", ClientGetDataDirectory(), file);
    else
        StrCopy(path, file);
    FILE* out = GameFOpen(path, "a");
    if (!out)
    {
        pChatWindow->AddDebugMessage("I can't open the %s file for append.", file);
        return;
    }
    CVehicle* vehicle = FindPlayerVehicle();
    if (vehicle)
    {
        const CVector& p = vehicle->GetPosition();
        if (raw)
            fprintf(out, "%u,%.4f,%.4f,%.4f,%.4f,%u,%u ; %s\n", vehicle->GetModelIndex(), p.x, p.y, p.z, HeadingDegrees(vehicle), vehicle->m_colour1, vehicle->m_colour2, params);
        else
            fprintf(out, "AddStaticVehicle(%u,%.4f,%.4f,%.4f,%.4f,%u,%u); // %s\n", vehicle->GetModelIndex(), p.x, p.y, p.z, HeadingDegrees(vehicle), vehicle->m_colour1,
                    vehicle->m_colour2, params);
        if (raw)
            pChatWindow->AddDebugMessage("-> InCar pos saved");
        else
            pChatWindow->AddInfoMessage("-> InCar position saved");
    }
    else
    {
        const CVector& p = ped->GetPosition();
        if (raw)
            fprintf(out, "%.4f,%.4f,%.4f,%.4f ; %s\n", p.x, p.y, p.z, HeadingDegrees(ped), params);
        else
            fprintf(out, "AddPlayerClass(%u,%.4f,%.4f,%.4f,%.4f,0,0,0,0,0,0); // %s\n", ped->GetModelIndex(), p.x, p.y, p.z, HeadingDegrees(ped), params);
        if (raw)
            pChatWindow->AddDebugMessage("-> OnFoot pos saved");
        else
            pChatWindow->AddInfoMessage("-> OnFoot position saved");
    }
    fclose(out);
}

void cmdSavePos(char* params)
{
    SavePositionTo("savedpositions.txt", false, params);
}

void cmdRawSave(char* params)
{
    SavePositionTo(FindPlayerVehicle() ? "rawvehicles.txt" : "rawpositions.txt", true, params);
}

void cmdPageSize(char* params)
{
    int size = *params ? atoi(params) : 0;
    if (size < 10 || size > 20)
    {
        pChatWindow->AddDebugMessage("pagesize [10-20] (lines)");
        return;
    }
    pChatWindow->SetPageSize(size);
    if (g_pConfig)
        g_pConfig->Write("pagesize", size);
}

void cmdFontSize(char* params)
{
    int size = *params ? atoi(params) : 100;
    if (size < -3 || size > 5)
    {
        pChatWindow->AddDebugMessage("Valid fontsize: -3 to 5");
        return;
    }
    g_guiSettings.fontSize = size;
    if (g_pConfig)
        g_pConfig->Write("fontsize", size);
    GuiRecreateFonts();
}

void cmdTimestamp(char*)
{
    pChatWindow->SetTimestamps(!pChatWindow->GetTimestamps());
    g_guiSettings.timestamps = pChatWindow->GetTimestamps();
    if (g_pConfig)
        g_pConfig->Write("timestamp", g_guiSettings.timestamps ? 1 : 0);
}

void cmdNameTagStatus(char*)
{
    if (pNetGame)
        pNetGame->ToggleNameTagStatus();
}

void cmdTestDeathWindow(char*)
{
    if (!pDeathWindow)
        return;
    pDeathWindow->AddMessage("Pooper", "Pooper333", 0xffffffff, 0xffffffff, 1);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 5);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 15);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 14);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 2);
    pDeathWindow->AddMessage(nullptr, "PooperPooperPooper0001", 0xffffffff, 0xffffffff, 5);
    pDeathWindow->AddMessage(nullptr, "Pooper", 0xffffffff, 0xffffffff, 255);
    pDeathWindow->AddMessage("Pooper", "PooperPooperPooper0001", 0xffffffff, 0xffffffff, 0);
}

void cmdHeadMove(char*)
{
    g_bHeadMove = !g_bHeadMove;
    if (g_pConfig)
        g_pConfig->Write("disableheadmove", g_bHeadMove ? 0 : 1);
    pChatWindow->AddInfoMessage(g_bHeadMove ? "-> Head movements enabled" : "-> Head movements disabled");
}

void cmdFpsLimit(char* params)
{
    if (!*params)
        return;
    int value = atoi(params);
    if (!ClientSetFrameLimiter(value))
    {
        pChatWindow->AddInfoMessage("-> Frame Limiter: valid amounts are 20-1000");
        return;
    }
    if (g_pConfig)
        g_pConfig->Write("fpslimit", value);
    pChatWindow->AddInfoMessage("-> Frame Limiter: %u", value);
}

// samp prints the streaming budget
void cmdMem(char*)
{
    pChatWindow->AddDebugMessage("Memory: %u", CStreaming::ms_memoryAvailable);
}

void cmdRcon(char* params)
{
    if (params)
        NetSendRcon(params);
}

static void ToggleConfigFlag(const char* key, const char* label, bool offWhenSet)
{
    if (!g_pConfig)
        return;
    int value = g_pConfig->GetIntValue(key) == 1 ? 0 : 1;
    g_pConfig->Write(key, value);
    bool on = offWhenSet ? value == 0 : value == 1;
    pChatWindow->AddInfoMessage("%s: %s", label, on ? "On" : "Off");
}

void cmdAudioMsg(char*)
{
    ToggleConfigFlag("audiomsgoff", "Audio messages", true);
}

void cmdDebugLabels(char*)
{
    g_bShowVehicleInfo = !g_bShowVehicleInfo;
}

void cmdCameraTargetLabels(char*)
{
    g_bCameraTargetLabels = !g_bCameraTargetLabels;
}

void cmdToggleObjectLight(char*)
{
    g_bObjectLighting = !g_bObjectLighting;
}

bool ObjectLightingEnabled(CObject* pObject)
{
    // script objects are the server's
    return g_bObjectLighting || !pNetGame || pObject->ObjectCreatedBy != MISSION_OBJECT;
}

static const float VEHICLE_INFO_DISTANCE = 20.0f;
static const float PLAYER_INFO_DISTANCE = 70.0f;

// /dl: the vehicles nearby
static void DrawVehicleInfoLabels()
{
    CNetVehiclePool* vehicles = pNetGame->GetVehiclePool();
    CPlayerPed* local = FindPlayerPed();
    if (!vehicles || !local)
        return;
    for (int i = 0; i < MAX_VEHICLES; i++)
    {
        CVehicle* vehicle = vehicles->GetAt((uint16)i);
        NetVehicle* net = vehicles->GetSlot((uint16)i);
        if (!vehicle || !net)
            continue;
        CVector position = vehicle->GetPosition();
        float distance = (position - local->GetPosition()).Magnitude();
        if (distance > VEHICLE_INFO_DISTANCE)
            continue;
        char text[256];
        snprintf(text, sizeof(text), "[id: %d, type: %d subtype: %d Health: %.1f preloaded: %u]\nDistance: %.2fm\nPassengerSeats: %u\ncPos: %.3f,%.3f,%.3f\nsPos: %.3f,%.3f,%.3f",
                 i, vehicle->GetModelIndex(), vehicle->GetVehicleType(), vehicle->m_nHealth, (unsigned)IsRequiredVehicleModel(vehicle->GetModelIndex()), distance,
                 (unsigned)vehicle->m_nMaxPassengers, position.x, position.y, position.z, net->vecSpawnPos.x, net->vecSpawnPos.y, net->vecSpawnPos.z);
        pLabel->Draw(&position, text, 0xff358bd4, true, false);
    }
}

static const char* GetRemotePlayerState(uint8 state)
{
    switch (state)
    {
        case PLAYER_STATE_ONFOOT:
            return "onfoot";
        case PLAYER_STATE_DRIVER:
            return "driver";
        case PLAYER_STATE_EXIT_VEHICLE:
            return "exiting vehicle";
        case PLAYER_STATE_ENTER_VEHICLE_DRIVER:
        case PLAYER_STATE_ENTER_VEHICLE_PASSENGER:
            return "entering vehicle";
        case PLAYER_STATE_WASTED:
            return "wasted";
        case PLAYER_STATE_SPAWNED:
            return "spawned";
        case PLAYER_STATE_SPECTATING:
            return "spectating";
    }
    return "none";
}

// /dl in the console's debug mode, from 0.2x's debug build: how far the players are from their synced positions
static void DrawPlayerInfoLabels()
{
    CPlayerPool* players = pNetGame->GetPlayerPool();
    CPlayerPed* local = FindPlayerPed();
    if (!players || !local)
        return;
    for (int i = 0; i <= players->GetLastId() && i < MAX_PLAYERS; i++)
    {
        CRemotePlayer* remote = players->GetSlotState((uint16)i) ? players->GetAt((uint16)i) : nullptr;
        // a passenger's position isn't synced
        if (!remote || !remote->IsActive() || remote->GetState() == PLAYER_STATE_PASSENGER)
            continue;
        CVehicle* vehicle = remote->GetPlayerPed()->IsInVehicle() ? remote->GetVehicle() : nullptr;
        CVector position = vehicle ? vehicle->GetPosition() : remote->GetPlayerPed()->GetPosition();
        float distance = (position - local->GetPosition()).Magnitude();
        if (distance > PLAYER_INFO_DISTANCE)
            continue;
        const CVector& off = remote->GetPositionInaccuracy();
        float maxOff = (std::max)({off.x, off.y, off.z});
        uint32 color = maxOff > 2.0f ? 0xffd4358b : maxOff > 1.0f ? 0xffd4d435 : 0xff35d48b;
        char text[256];
        // a driver's goes under the five lines of the vehicle's label
        snprintf(text, sizeof(text), "%s[id: %d, %s%s, ping: %u]\nHealth: %.1f Armour: %.1f\nDistance: %.2fm\nOff: %.3f %.3f %.3f",
                 vehicle && distance <= VEHICLE_INFO_DISTANCE ? "\n\n\n\n\n" : "", i, GetRemotePlayerState(remote->GetState()), remote->IsPaused() ? ", paused" : "",
                 (unsigned)players->GetPlayerPing((uint16)i), remote->GetReportedHealth(), remote->GetReportedArmour(), distance, off.x, off.y, off.z);
        pLabel->Draw(&position, text, color, true, false);
    }
}

// /ctd: what the local camera is reported to look at
static void DrawCameraTargetLabels()
{
    CPlayerPool* players = pNetGame->GetPlayerPool();
    CLocalPlayer* local = players ? players->GetLocalPlayer() : nullptr;
    if (!local)
        return;
    static const char* formats[4] = {"CAMERA_TARGET_TYPE_OBJECT: ID(%u)", "CAMERA_TARGET_TYPE_VEHICLE: ID(%u)", "CAMERA_TARGET_TYPE_PLAYER: ID(%u)",
                                     "CAMERA_TARGET_TYPE_ACTOR: ID(%u)"};
    for (int kind = 0; kind < 4; kind++)
    {
        uint16 id = local->GetCameraTarget(kind);
        if (id == 0xffff)
            continue;
        CEntity* entity = nullptr;
        if (kind == 0 && pNetGame->GetObjectPool())
            entity = pNetGame->GetObjectPool()->GetAt(id);
        else if (kind == 1 && pNetGame->GetVehiclePool())
            entity = pNetGame->GetVehiclePool()->GetAt(id);
        else if (kind == 2)
        {
            CRemotePlayer* remote = players->GetSlotState(id) ? players->GetAt(id) : nullptr;
            entity = remote ? (CEntity*)remote->GetPlayerPed() : nullptr;
        }
        else if (kind == 3 && pNetGame->GetActorPool())
            entity = pNetGame->GetActorPool()->GetAt(id);
        if (!entity)
            continue;
        char text[257];
        snprintf(text, sizeof(text), formats[kind], (unsigned)id);
        CVector position = entity->GetPosition();
        pLabel->Draw(&position, text, 0xffd47b75, true, false);
    }
}

void ClientDrawDebugLabels()
{
    if (!pNetGame || !pLabel || (!g_bShowVehicleInfo && !g_bCameraTargetLabels))
        return;
    if (g_bShowVehicleInfo)
    {
        DrawVehicleInfoLabels();
        if (CConsole::GetOption(CONSOLE_DEBUG))
            DrawPlayerInfoLabels();
    }
    if (g_bCameraTargetLabels)
        DrawCameraTargetLabels();
}

// empty in samp too
void cmdCmpStat(char*) {}

void cmdInterior(char*)
{
    CPlayerPed* ped = FindPlayerPed();
    if (ped)
        pChatWindow->AddDebugMessage("Current Interior: %u", ped->GetAreaCode());
}

static void cmdSendChat(char* text)
{
    NetSendChat(text);
}

static void cmdSendCommand(char* text)
{
    NetSendCommand(text);
}

void SetupCommands()
{
    pCmdWindow->SetDefaultCommand(cmdSendChat);
    pCmdWindow->SetSendCommand(cmdSendCommand);
    pCmdWindow->AddCommand("quit", cmdQuit);
    pCmdWindow->AddCommand("q", cmdQuit);
    pCmdWindow->AddCommand("save", cmdSavePos);
    pCmdWindow->AddCommand("rs", cmdRawSave);
    pCmdWindow->AddCommand("rcon", cmdRcon);
    pCmdWindow->AddCommand("mem", cmdMem);
    pCmdWindow->AddCommand("fpslimit", cmdFpsLimit);
    pCmdWindow->AddCommand("pagesize", cmdPageSize);
    pCmdWindow->AddCommand("fontsize", cmdFontSize);
    pCmdWindow->AddCommand("nametagstatus", cmdNameTagStatus);
    pCmdWindow->AddCommand("timestamp", cmdTimestamp);
    pCmdWindow->AddCommand("headmove", cmdHeadMove);
    pCmdWindow->AddCommand("testdw", cmdTestDeathWindow);
    pCmdWindow->AddCommand("interior", cmdInterior);
    pCmdWindow->AddCommand("togobjlight", cmdToggleObjectLight);
    pCmdWindow->AddCommand("cmpstat", cmdCmpStat);
    pCmdWindow->AddCommand("dl", cmdDebugLabels);
    pCmdWindow->AddCommand("ctd", cmdCameraTargetLabels);
    pCmdWindow->AddCommand("audiomsg", cmdAudioMsg);
}
