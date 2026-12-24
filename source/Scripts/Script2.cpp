#include "../Audio/AudioEngine.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Respawn.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Wanted.h"
#include "../Renderer/World/Shadows.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pools.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Script.h"

#include <string.h>

int8 CRunningScript::ProcessCommands300To399(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed* pPed;
    CVector TempCoors;
    CObject* pObj;
    char ZoneLabel[10];
    uint64 FindZoneInt;
    int32 BlipIndex;
    int32 ActualIndex;
    float NewX, NewY, NewZ;
    float CosOfRot, SinOfRot;
    float fHeading;
    float NewHeading;

    switch (CurrCommand)
    {
        case COMMAND_IS_CAR_MODEL:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->m_nModelIndex == ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CREATE_CAR_GENERATOR:
        {
            CollectParameters(12);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_CAR_GENERATOR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DISPLAY_ONSCREEN_TIMER:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(1);
            OnscreenTimer.AddClock(VarIndex, NULL, ScriptParams[0] != 0);
            return 0;
        }
        case COMMAND_CLEAR_ONSCREEN_TIMER:
            OnscreenTimer.ClearClock(GetIndexOfGlobalVariable());
            return 0;
        case COMMAND_DISPLAY_ONSCREEN_COUNTER:
            break;
        case COMMAND_CLEAR_ONSCREEN_COUNTER:
            OnscreenTimer.ClearCounter(GetIndexOfGlobalVariable());
            return 0;
        case COMMAND_IS_CHAR_IN_ZONE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
            FindZoneInt = 0;
            strcpy((char*)&FindZoneInt, ZoneLabel);
            if (pPed->IsPlayer())
            {
            }
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                TempCoors = pPed->m_pMyVehicle->GetPosition();
            else
                TempCoors = pPed->GetPosition();
            LatestCmpFlagResult = CTheZones::DoesPointLieWithinZoneWithGivenName(&TempCoors, FindZoneInt, ZONE_NAVIGATION) != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_POINT_CAMERA_AT_CAR:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
                TheCamera.TakeControl(pVehicle, ScriptParams[1], ScriptParams[2], 1);
            return 0;
        case COMMAND_POINT_CAMERA_AT_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
            {
                if (pPed->IsPlayer())
                    TheCamera.TakeControl(NULL, ScriptParams[1], ScriptParams[2], 1);
                else
                    TheCamera.TakeControl(pPed, ScriptParams[1], ScriptParams[2], 1);
            }
            return 0;
        case COMMAND_RESTORE_CAMERA:
            TheCamera.Restore();
            return 0;
        case COMMAND_SHAKE_PAD:
            CollectParameters(3);
            CPad::GetPad(ScriptParams[0])->StartShake(ScriptParams[1], ScriptParams[2], 0);
            return 0;
        case COMMAND_SET_TIME_SCALE:
            CollectParameters(1);
            CTimer::SetTimeScale(*(float*)&ScriptParams[0]);
            return 0;
        case COMMAND_SET_FIXED_CAMERA_POSITION:
            CollectParameters(6);
            TheCamera.SetCamPositionForFixedMode(CVector(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1], *(float*)&ScriptParams[2]),
                                                 CVector(*(float*)&ScriptParams[3], *(float*)&ScriptParams[4], *(float*)&ScriptParams[5]));
            return 0;
        case COMMAND_POINT_CAMERA_AT_POINT:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            TheCamera.TakeControlNoEntity(CVector(NewX, NewY, NewZ), ScriptParams[3], 1);
            return 0;
        case COMMAND_ADD_BLIP_FOR_CAR_OLD:
            CollectParameters(3);
            // the blip's old index is looked up but not used (also in the other ADD_BLIP commands)
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            ScriptParams[0] = CRadar::SetEntityBlip(BLIPTYPE_CAR, ScriptParams[0], ScriptParams[1], (eBlipDisplay)ScriptParams[2], ScriptName);
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_BLIP_FOR_CHAR_OLD:
            return 0;
        case COMMAND_REMOVE_BLIP:
            CollectParameters(1);
            CRadar::ClearBlip(ScriptParams[0]);
            return 0;
        case COMMAND_CHANGE_BLIP_COLOUR:
            CollectParameters(2);
            CRadar::ChangeBlipColour(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_DIM_BLIP:
            return 0;
        case COMMAND_ADD_BLIP_FOR_COORD_OLD:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            ScriptParams[0] = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), ScriptParams[3], (eBlipDisplay)ScriptParams[4], ScriptName);
            StoreParameters(1);
            return 0;
        case COMMAND_CHANGE_BLIP_SCALE:
            CollectParameters(2);
            CRadar::ChangeBlipScale(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_SET_FADING_COLOUR:
            CollectParameters(3);
            TheCamera.SetFadeColour(ScriptParams[0], ScriptParams[1], ScriptParams[2]);
            return 0;
        case COMMAND_DO_FADE:
            CollectParameters(2);
            TheCamera.Fade(ScriptParams[0] / 1000.0f, ScriptParams[1]);
            if (ScriptParams[1] == CCamera::FADE_IN)
            {
                if (IsThisAMissionScript)
                    CTheScripts::bScriptHasFadedOut = false;
            }
            else
            {
                if (IsThisAMissionScript)
                    CTheScripts::bScriptHasFadedOut = true;
            }
            return 0;
        case COMMAND_GET_FADING_STATUS:
            LatestCmpFlagResult = TheCamera.GetFading() != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_HOSPITAL_RESTART:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            NewHeading = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            CRespawn::SetPoint(CVector(NewX, NewY, NewZ), NewHeading);
            return 0;
        case COMMAND_ADD_POLICE_RESTART:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_OVERRIDE_NEXT_RESTART:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DRAW_SHADOW:
            CollectParameters(10);
            TempCoors.x = *(float*)&ScriptParams[1];
            TempCoors.y = *(float*)&ScriptParams[2];
            TempCoors.z = *(float*)&ScriptParams[3];

            if (*(float*)&ScriptParams[4] == 0.0f)
            {
                CosOfRot = *(float*)&ScriptParams[5];
                SinOfRot = 0.0f;
            }
            else
            {
                CosOfRot = CMaths::Cos(*(float*)&ScriptParams[4]) * *(float*)&ScriptParams[5];
                SinOfRot = CMaths::Sin(*(float*)&ScriptParams[4]) * *(float*)&ScriptParams[5];
            }
            CShadows::StoreShadowToBeRendered(ScriptParams[0], &TempCoors, -SinOfRot, CosOfRot, CosOfRot, SinOfRot, ScriptParams[6], ScriptParams[7], ScriptParams[8],
                                              ScriptParams[9]);
            return 0;
        case COMMAND_GET_CHAR_HEADING:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (pVehicle)
                fHeading = pVehicle->GetHeading() * 180.0f / PI;
            else
                fHeading = pPed->GetHeading() * 180.0f / PI;
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            ScriptParams[0] = *(int32*)&fHeading;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_HEADING:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            fHeading = *(float*)&ScriptParams[1];
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (!pVehicle)
            {
                pPed->m_fCurrentHeading = DEGTORAD(fHeading);
                pPed->m_fDesiredHeading = DEGTORAD(fHeading);
                pPed->SetHeading(DEGTORAD(fHeading));
                pPed->UpdateRwMatrix();
            }
            return 0;
        case COMMAND_GET_CAR_HEADING:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            fHeading = pVehicle->GetHeading();
            fHeading = RADTODEG(fHeading);
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            ScriptParams[0] = *(int32*)&fHeading;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAR_HEADING:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            fHeading = *(float*)&ScriptParams[1];
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            pVehicle->SetHeading(DEGTORAD(fHeading));
            pVehicle->UpdateRwMatrix();
            return 0;
        case COMMAND_GET_OBJECT_HEADING:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            fHeading = pObj->GetHeading();
            fHeading = RADTODEG(fHeading);
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            ScriptParams[0] = *(int32*)&fHeading;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_OBJECT_HEADING:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            CWorld::Remove(pObj);
            fHeading = *(float*)&ScriptParams[1];
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            pObj->SetHeading(DEGTORAD(fHeading));
            pObj->UpdateRwMatrix();
            pObj->UpdateRwFrame();
            CWorld::Add(pObj);
            return 0;
        case COMMAND_IS_CHAR_TOUCHING_OBJECT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (pVehicle)
            {
                if (pVehicle->GetHasCollidedWith(pObj))
                    LatestCmpFlagResult = TRUE;
            }
            else if (pPed->GetHasCollidedWith(pObj))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_CHAR_AMMO:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->SetAmmo((eWeaponType)ScriptParams[1], ScriptParams[2]);
            return 0;
        case COMMAND_DECLARE_MISSION_FLAG:
        {
            int8 ArgType;
            uint16 VarIndex;

            ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            CTheScripts::OnAMissionFlag = VarIndex;
            return 0;
        }
        case COMMAND_DECLARE_MISSION_FLAG_FOR_CONTACT:
            return 0;
        case COMMAND_IS_CHAR_HEALTH_GREATER:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nHealth > ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CAR_HEALTH_GREATER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->m_nHealth > ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_BLIP_FOR_CAR:
            CollectParameters(1);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_CAR, ScriptParams[0], 0, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_BLIP_FOR_CHAR:
            CollectParameters(1);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_CHAR, ScriptParams[0], 1, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_BLIP_FOR_OBJECT:
            CollectParameters(1);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_OBJECT, ScriptParams[0], 6, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_BLIP_FOR_CONTACT_POINT:
            return 0;
        case COMMAND_ADD_BLIP_FOR_COORD:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), 5, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_CHANGE_BLIP_DISPLAY:
            CollectParameters(2);
            CRadar::ChangeBlipDisplay(ScriptParams[0], (eBlipDisplay)ScriptParams[1]);
            return 0;
        case COMMAND_ADD_ONE_OFF_SOUND:
        {
            CVector vPosition;

            CollectParameters(4);
            vPosition.x = *(float*)&ScriptParams[0];
            vPosition.y = *(float*)&ScriptParams[1];
            vPosition.z = *(float*)&ScriptParams[2];
            AudioEngine.ReportMissionAudioEvent(ScriptParams[3], vPosition);
            return 0;
        }
        case COMMAND_ADD_CONTINUOUS_SOUND:
            CollectParameters(4);
            StoreParameters(1);
            return 0;
        case COMMAND_REMOVE_SOUND:
            CollectParameters(1);
            return 0;
        case COMMAND_IS_CAR_STUCK_ON_ROOF:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CTheScripts::UpsideDownCars.HasCarBeenUpsideDownForAWhile(ScriptParams[0]))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands400To499(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObj;
    CPlayerInfo* pPlayer;
    CVector TempCoors;
    CVector Diff;
    char* pString;
    char TextLabel[10];
    float NewX, NewY, NewZ;
    uint32 loop;
    uint32 CurrentTime;
    int32 WeaponSlot;
    float MaxX;
    float MaxY;
    float MaxZ;
    float MinX;
    float MinY;
    float MinZ;
    float temp_float;

    switch (CurrCommand)
    {
        case COMMAND_ADD_UPSIDEDOWN_CAR_CHECK:
            CollectParameters(1);
            CTheScripts::UpsideDownCars.AddCarToCheck(ScriptParams[0]);
            return 0;
        case COMMAND_REMOVE_UPSIDEDOWN_CAR_CHECK:
            CollectParameters(1);
            CTheScripts::UpsideDownCars.RemoveCarFromCheck(ScriptParams[0]);
            return 0;
        case COMMAND_IS_CHAR_IN_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_IN_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D:
            CharInAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_IS_CAR_STOPPED_IN_AREA_2D:
        case COMMAND_IS_CAR_STOPPED_IN_AREA_3D:
            CarInAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_LOCATE_CAR_2D:
        case COMMAND_LOCATE_STOPPED_CAR_2D:
        case COMMAND_LOCATE_CAR_3D:
        case COMMAND_LOCATE_STOPPED_CAR_3D:
            LocateCarCommand(CurrCommand);
            return 0;
        case COMMAND_GIVE_WEAPON_TO_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            WeaponSlot = pPed->GiveWeapon((eWeaponType)ScriptParams[1], ScriptParams[2], true);
            if (pPed->IsPlayer())
            {
                pPed->GetPlayerData()->m_nChosenWeapon = WeaponSlot;
            }
            else
            {
                pPed->SetCurrentWeapon(WeaponSlot);
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                    pPed->RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
            }
            return 0;
        case COMMAND_SET_PLAYER_CONTROL:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (ScriptParams[1])
                pPlayer->MakePlayerSafe(false, 10.0f);
            else
                pPlayer->MakePlayerSafe(true, 10.0f);
            return 0;
        case COMMAND_FORCE_WEATHER:
            CollectParameters(1);
            CWeather::ForceWeather(ScriptParams[0]);
            return 0;
        case COMMAND_FORCE_WEATHER_NOW:
            CollectParameters(1);
            CWeather::ForceWeatherNow(ScriptParams[0]);
            return 0;
        case COMMAND_RELEASE_WEATHER:
            CWeather::ReleaseWeather();
            return 0;
        case COMMAND_SET_CURRENT_CHAR_WEAPON:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] == 0)
            {
                if (pPed->IsPlayer())
                    pPed->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
                else
                    pPed->SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
            }
            else
            {
                for (loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
                {
                    if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
                    {
                        if (pPed->IsPlayer())
                            pPed->GetPlayerData()->m_nChosenWeapon = loop;
                        else
                            pPed->SetCurrentWeapon(loop);
                    }
                }
            }
            return 0;
        case COMMAND_GET_OBJECT_COORDINATES:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempCoors = pObj->GetPosition();
            ScriptParams[0] = *(int32*)&TempCoors.x;
            ScriptParams[1] = *(int32*)&TempCoors.y;
            ScriptParams[2] = *(int32*)&TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_SET_OBJECT_COORDINATES:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            pObj->Teleport(CVector(NewX, NewY, NewZ), false);
            CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObj);
            return 0;
        case COMMAND_GET_GAME_TIMER:
            CurrentTime = CTimer::GetTimeInMilliseconds();
            ScriptParams[0] = CurrentTime;
            StoreParameters(1);
            return 0;
        case COMMAND_STORE_WANTED_LEVEL:
            CollectParameters(1);
            ScriptParams[0] = FindPlayerWanted(ScriptParams[0])->GetWantedLevel();
            StoreParameters(1);
            return 0;
        case COMMAND_IS_CAR_STOPPED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (CTheScripts::IsVehicleStopped(pVehicle))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_MARK_CHAR_AS_NO_LONGER_NEEDED:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            CTheScripts::CleanUpThisPed(pPed);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_MARK_CAR_AS_NO_LONGER_NEEDED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CTheScripts::CleanUpThisVehicle(pVehicle);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CAR);
            return 0;
        case COMMAND_MARK_OBJECT_AS_NO_LONGER_NEEDED:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            CObject::CleanUpThisObject(pObj);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
            return 0;
        case COMMAND_DONT_REMOVE_CHAR:
            CollectParameters(1);
            CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_DONT_REMOVE_OBJECT:
            CollectParameters(1);
            CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
            return 0;
        case COMMAND_CREATE_CHAR_AS_PASSENGER:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            GetCorrectPedModelIndexForEmergencyServiceType(ScriptParams[1], &ScriptParams[2]);
            // no cop or emergency peds: every type is a civilian one
            pPed = new CCivilianPed((ePedType)ScriptParams[1], ScriptParams[2]);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
            if (pVehicle->m_nVehicleFlags.bIsBus)
                pPed->m_nPedFlags.bRenderPedInCar = false;
            {
                int iTargetDoor = 0;
                const int iSeat = ScriptParams[3];

                if (iSeat >= 0)
                    iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
                CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
                task.SetIsWarpingPedIntoCar();
                task.ProcessPed(pPed);
            }
            CWorld::Add(pPed);
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
            StoreParameters(1);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_PRINT_WITH_NUMBER_BIG:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(3);
            // the script numbers the big message styles from 1
            CMessages::AddBigMessageWithNumber(pString, ScriptParams[1], ScriptParams[2] - 1, ScriptParams[0], -1, -1, -1, -1, -1);
            return 0;
        case COMMAND_PRINT_WITH_NUMBER:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(3);
            CMessages::AddMessageWithNumber(pString, ScriptParams[1], ScriptParams[2], ScriptParams[0], -1, -1, -1, -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_WITH_NUMBER_NOW:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(3);
            CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[1], ScriptParams[2], ScriptParams[0], -1, -1, -1, -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_SWITCH_ROADS_ON:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_ROADS_OFF:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NUMBER_OF_PASSENGERS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->m_nNumPassengers;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_MAXIMUM_NUMBER_OF_PASSENGERS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->m_nMaxPassengers;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAR_DENSITY_MULTIPLIER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_HEAVY:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
            {
                if (ScriptParams[1])
                {
                    pVehicle->m_nPhysicalFlags.bExtraHeavy = true;
                    pVehicle->m_fMass = pVehicle->pHandling->fMass * 3.0f;
                    pVehicle->m_fTurnMass = pVehicle->pHandling->fTurnMass * 5.0f;
                    pVehicle->m_fBuoyancyConstant = pVehicle->pHandling->fBuoyancyConstant * 2.0f;
                }
                else
                {
                    pVehicle->m_nPhysicalFlags.bExtraHeavy = false;
                    pVehicle->m_fMass = pVehicle->pHandling->fMass;
                    pVehicle->m_fTurnMass = pVehicle->pHandling->fTurnMass;
                    pVehicle->m_fBuoyancyConstant = pVehicle->pHandling->fBuoyancyConstant;
                }
            }
            return 0;
        case COMMAND_SET_MAX_WANTED_LEVEL:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CAR_IN_AIR_PROPER:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = TRUE;
            if (pVehicle->m_nNoOfCollisionRecords > 0)
                for (loop = 0; loop < pVehicle->m_nNoOfCollisionRecords; loop++)
                {
                    if (pVehicle->m_aCollisionRecordPtrs[loop])
                    {
                        if (pVehicle->m_aCollisionRecordPtrs[loop]->GetIsTypeBuilding() || pVehicle->m_aCollisionRecordPtrs[loop]->GetIsTypeVehicle())
                            LatestCmpFlagResult = FALSE;
                    }
                }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}
