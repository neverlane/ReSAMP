#include "Offline.h"

#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Radar.h"
#include "../GUI/Gui.h"
#include "../GUI/Windows/ChatWindow.h"
#include "../GUI/Windows/CmdWindow.h"
#include "../ModelInfo/ModelUtil.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"

#include <stdlib.h>

#define OFFLINE_NUM_WEATHERS 256
#define OFFLINE_CAR_AHEAD 4.0f

// the last car /car made, it goes when the next one comes if nobody is in it
static CEntity* s_pLastCar;

static bool ReadNumber(const char* params, int* pValue)
{
    char* end;
    long value = strtol(params, &end, 10);
    if (end == params)
        return false;
    *pValue = (int)value;
    return true;
}

static void RemoveLastCar()
{
    CVehicle* pVehicle = (CVehicle*)s_pLastCar;
    if (!pVehicle)
        return;
    if (pVehicle->pDriver)
        return;
    for (int i = 0; i < MAX_PASSENGERS; i++)
        if (pVehicle->pPassengers[i])
            return;
    CLEAR_REFERENCE(s_pLastCar);
    s_pLastCar = NULL;
    CVehicle::DestroyScriptVehicle(pVehicle);
}

static void CmdCar(char* params)
{
    int iModel;
    CPlayerPed* pPed = FindPlayerPed();
    if (!pPed || !ReadNumber(params, &iModel))
    {
        pChatWindow->AddInfoMessage("usage: /car <model id>");
        return;
    }
    if (!IsValidVehicleModel(iModel) || IsTrainPartModel(iModel) || !LoadModel(iModel))
    {
        pChatWindow->AddInfoMessage("no vehicle model %d", iModel);
        return;
    }
    if (pPed->IsInVehicle())
        pPed->RemoveFromVehicle();
    RemoveLastCar();

    CVector vecPos = pPed->GetPosition() + pPed->GetMatrix().GetForward() * OFFLINE_CAR_AHEAD;
    CVehicle* pVehicle = CVehicle::CreateScriptVehicle(iModel, vecPos, pPed->GetHeading() * 180.0f / 3.14159265f);
    if (!pVehicle)
    {
        pChatWindow->AddInfoMessage("no room for vehicle %d", iModel);
        return;
    }
    pVehicle->SetAreaCode(pPed->GetAreaCode());
    pPed->PutIntoVehicle(pVehicle, 0);
    if (s_pLastCar)
        CLEAR_REFERENCE(s_pLastCar);
    s_pLastCar = pVehicle;
    REGISTER_REFERENCE(s_pLastCar, &s_pLastCar);
    pChatWindow->AddInfoMessage("vehicle %d spawned", iModel);
}

static void CmdSkin(char* params)
{
    int iSkin;
    CPlayerPed* pPed = FindPlayerPed();
    if (!pPed || !ReadNumber(params, &iSkin))
    {
        pChatWindow->AddInfoMessage("usage: /skin <model id>");
        return;
    }
    if (!IsValidPedModel(iSkin))
    {
        pChatWindow->AddInfoMessage("no skin %d", iSkin);
        return;
    }
    pPed->SetSkin(iSkin);
    if ((int32)pPed->GetModelIndex() == iSkin)
        pChatWindow->AddInfoMessage("skin set to %d", iSkin);
    else
        pChatWindow->AddInfoMessage("skin %d couldn't be loaded", iSkin);
}

static void CmdGun(char* params)
{
    int iWeapon;
    CPlayerPed* pPed = FindPlayerPed();
    if (!pPed || !ReadNumber(params, &iWeapon))
    {
        pChatWindow->AddInfoMessage("usage: /gun <weapon id>");
        return;
    }
    if (!pPed->GiveAndArmWeapon(iWeapon, 9999))
        pChatWindow->AddInfoMessage("no weapon %d", iWeapon);
    else
        pChatWindow->AddInfoMessage("weapon %d given", iWeapon);
}

static void CmdTime(char* params)
{
    int iHour;
    if (!ReadNumber(params, &iHour) || iHour < 0 || iHour > 23)
    {
        pChatWindow->AddInfoMessage("usage: /time <hour 0-23>");
        return;
    }
    CClock::SetGameClock((uint8)iHour, 0, CClock::ms_nGameClockDays);
    pChatWindow->AddInfoMessage("time set to %02d:00", iHour);
}

static void CmdWeather(char* params)
{
    int iWeather;
    if (!ReadNumber(params, &iWeather) || iWeather < 0 || iWeather >= OFFLINE_NUM_WEATHERS)
    {
        pChatWindow->AddInfoMessage("usage: /weather <id 0-255>");
        return;
    }
    CWeather::ForceWeatherNow((int16)iWeather);
    pChatWindow->AddInfoMessage("weather set to %d", iWeather);
}

static void CmdJetpack(char* params)
{
    CPlayerPed* pPed = FindPlayerPed();
    if (!pPed)
        return;
    if (pPed->IsInVehicle())
        pPed->RemoveFromVehicle();
    pPed->SetJetpack(true);
    pChatWindow->AddInfoMessage("jetpack on");
}

static void CmdUnknown(char* text)
{
    pChatWindow->AddInfoMessage("unknown command %s", text);
}

void OfflineStartup()
{
    // the chat with its own commands and these, nothing goes to a server
    GuiInitialise();
    pCmdWindow->SetSendCommand(CmdUnknown);
    pCmdWindow->AddCommand("car", CmdCar);
    pCmdWindow->AddCommand("skin", CmdSkin);
    pCmdWindow->AddCommand("gun", CmdGun);
    pCmdWindow->AddCommand("time", CmdTime);
    pCmdWindow->AddCommand("weather", CmdWeather);
    pCmdWindow->AddCommand("jetpack", CmdJetpack);

    pChatWindow->AddInfoMessage("offline mode, commands:");
    pChatWindow->AddInfoMessage("/car <model id>");
    pChatWindow->AddInfoMessage("/skin <model id>");
    pChatWindow->AddInfoMessage("/gun <weapon id>");
    pChatWindow->AddInfoMessage("/time <hour>");
    pChatWindow->AddInfoMessage("/weather <id>");
    pChatWindow->AddInfoMessage("/jetpack");
    pChatWindow->AddInfoMessage("a waypoint on the map teleports you once the menu closes");
}

// the waypoint set on the map takes the player there once the menu closes, then it goes
static void TeleportToWaypoint()
{
    int32 hBlip = FrontEndMenuManager.waypoint_blip;
    if (!hBlip)
        return;
    int32 iIndex = CRadar::GetActualBlipArrayIndex(hBlip);
    CPlayerPed* pPed = FindPlayerPed();
    if (iIndex < 0 || !pPed)
        return;
    CVector vecPos = CRadar::ms_RadarTrace[iIndex].position;
    CRadar::ClearBlip(hBlip);
    FrontEndMenuManager.waypoint_blip = 0;

    // the ground's collision is streamed in first, far away it isn't there yet
    vecPos.z = 0.0f;
    CStreaming::LoadSceneCollision(vecPos);
    vecPos.z = CWorld::FindGroundZForCoord(vecPos.x, vecPos.y);
    CVehicle* pVehicle = pPed->IsInVehicle() ? pPed->m_pMyVehicle : NULL;
    if (pVehicle && pVehicle->pDriver == pPed)
        pVehicle->SetCoordsOfScriptCar(vecPos.x, vecPos.y, vecPos.z, false, true);
    else
        pPed->TeleportTo(vecPos + CVector(0.0f, 0.0f, 1.0f));
    pChatWindow->AddInfoMessage("teleported to %.1f %.1f %.1f", vecPos.x, vecPos.y, vecPos.z);
}

void OfflineProcess()
{
    TeleportToWaypoint();
}
