#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Radio/RadioStations.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/World.h"
#include "Commands.h"
#include "CustomScript.h"
#include "Script.h"

#include <stdio.h>
#include <string.h>

int8 CRunningScript::ProcessCommands1000To1099(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObj;
    CPlayerInfo* pPlayer;
    CVector TempCoors, NewCoors;
    CVector TempVec;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    int loop;
    float NewTraction;
    float Distance;
    int32 IntegerDistance;

    switch (CurrCommand)
    {
        case COMMAND_FLASH_RADAR_BLIP:
            return 0;
        case COMMAND_SET_GENERATE_CARS_AROUND_CAMERA:
            return 0;
        case COMMAND_CLEAR_SMALL_PRINTS:
            CMessages::ClearSmallMessagesOnly();
            return 0;
        case COMMAND_SET_UPSIDEDOWN_CAR_NOT_DAMAGED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = true;
            else
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
            return 0;
        case COMMAND_CAN_PLAYER_START_MISSION:
            CollectParameters(1);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            LatestCmpFlagResult = pPlayer->pPed->CanPlayerStartMission() != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_MAKE_PLAYER_SAFE_FOR_CUTSCENE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_USE_TEXT_COMMANDS:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::UseTextCommands = 2;
            else
                CTheScripts::UseTextCommands = 1;
            return 0;
        case COMMAND_GET_CAR_COLOURS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->m_colour1;
            ScriptParams[1] = pVehicle->m_colour2;
            StoreParameters(2);
            return 0;
        case COMMAND_SET_ALL_CARS_CAN_BE_DAMAGED:
            CollectParameters(1);
            if (ScriptParams[0])
                CWorld::SetAllCarsCanBeDamaged(true);
            else
            {
                CWorld::SetAllCarsCanBeDamaged(false);
                CWorld::ExtinguishAllCarFiresInArea(FindPlayerCoors(), 4000.0f);
            }
            return 0;
        case COMMAND_SET_CAR_CAN_BE_DAMAGED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->SetCanBeDamaged(true);
            else
            {
                pVehicle->ExtinguishCarFire();
                pVehicle->SetCanBeDamaged(false);
            }
            return 0;
        case COMMAND_SET_DRUNK_INPUT_DELAY:
            CollectParameters(2);
            CPad::GetPad(ScriptParams[0])->SetDrunkInputDelay(ScriptParams[1]);
            return 0;
        case COMMAND_SET_CHAR_MONEY:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_OFFSET_FROM_OBJECT_IN_WORLD_COORDS:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempVec = CVector(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3]);
            TempCoors = Multiply3x3(pObj->GetMatrix(), TempVec);
            TempCoors += pObj->GetPosition();
            *(CVector*)&ScriptParams[0] = TempCoors;
            StoreParameters(3);
            return 0;
        case COMMAND_GET_OFFSET_FROM_CAR_IN_WORLD_COORDS:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempVec = CVector(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3]);
            TempCoors = Multiply3x3(pVehicle->GetMatrix(), TempVec);
            TempCoors += pVehicle->GetPosition();
            *(CVector*)&ScriptParams[0] = TempCoors;
            StoreParameters(3);
            return 0;
        case COMMAND_BLOW_UP_RC_BUGGY:
            return 0;
        case COMMAND_IS_FRENCH_GAME:
            return 0;
        case COMMAND_IS_GERMAN_GAME:
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_CLEAR_MISSION_AUDIO:
            CollectParameters(1);
            AudioEngine.ClearMissionAudio(ScriptParams[0] - 1);            // the script counts mission audio slots from 1
            return 0;
        case COMMAND_SET_FREE_HEALTH_CARE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_LOAD_AND_LAUNCH_MISSION:
            return 0;
        case COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_OBJECT_DRAW_LAST:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObj->m_nFlags.bDrawLast = true;
            else
                pObj->m_nFlags.bDrawLast = false;
            return 0;
        case COMMAND_GET_AMMO_IN_CHAR_WEAPON:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = 0;
            for (loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
            {
                if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
                    ScriptParams[0] = pPed->m_WeaponSlots[loop].m_nAmmoTotal;
            }
            StoreParameters(1);
            return 0;
        case COMMAND_SET_NEAR_CLIP:
            CollectParameters(1);
            TheCamera.SetNearClipScript(*(float*)&ScriptParams[0]);
            return 0;
        case COMMAND_SET_RADIO_CHANNEL:
            CollectParameters(1);
            if (ScriptParams[0] != -1)
            {
                if (ScriptParams[0] == RS_MP3 - 1)
                    ScriptParams[0] = RS_OFF - 1;
                AudioEngine.RetuneRadio(ScriptParams[0] + 1);
            }
            return 0;
        case COMMAND_SET_CAR_TRACTION:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            NewTraction = *(float*)&ScriptParams[1];
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                ((CAutomobile*)pVehicle)->m_fExtraTractionMult = NewTraction;
            else
                ((CBike*)pVehicle)->m_fExtraTractionMult = NewTraction;
            return 0;
        case COMMAND_ARE_MEASUREMENTS_IN_METRES:
            if (FrontEndMenuManager.IsMetric())
                UpdateCompareFlag(TRUE);
            else
                UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_CONVERT_METRES_TO_FEET:
            CollectParameters(1);
            Distance = *(float*)&ScriptParams[0];
            *(float*)&ScriptParams[0] = Distance / SCRIPT_METRES_PER_FOOT;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAR_AVOID_LEVEL_TRANSITIONS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_AREA_OF_CHARS:
            CollectParameters(6);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MinZ = *(float*)&ScriptParams[2];

            MaxX = *(float*)&ScriptParams[3];
            MaxY = *(float*)&ScriptParams[4];
            MaxZ = *(float*)&ScriptParams[5];

            if (MinX > MaxX)
            {
                temp_float = MinX;
                MinX = MaxX;
                MaxX = temp_float;
            }

            if (MinY > MaxY)
            {
                temp_float = MinY;
                MinY = MaxY;
                MaxY = temp_float;
            }

            if (MinZ > MaxZ)
            {
                temp_float = MinZ;
                MinZ = MaxZ;
                MaxZ = temp_float;
            }

            CWorld::ClearPedsFromArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
            return 0;
        case COMMAND_SET_TOTAL_NUMBER_OF_MISSIONS:
            CollectParameters(1);
            CStats::SetStatValue(TOTAL_MISSIONS, ScriptParams[0]);
            return 0;
        case COMMAND_CONVERT_METRES_TO_FEET_INT:
            CollectParameters(1);
            IntegerDistance = ScriptParams[0];
            Distance = IntegerDistance / SCRIPT_METRES_PER_FOOT;
            ScriptParams[0] = Distance;
            StoreParameters(1);
            return 0;
        case COMMAND_REGISTER_FASTEST_TIME:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REGISTER_HIGHEST_SCORE:
            return 0;
        case COMMAND_WARP_CHAR_INTO_CAR_AS_PASSENGER:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            int iTargetDoor = 0;
            const int iSeat = ScriptParams[2];
            if (iSeat >= 0)
                iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
            pPed->GetPedIntelligence()->FlushImmediately(false);
            CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
            task.SetIsWarpingPedIntoCar();
            task.ProcessPed(pPed);
            return 0;
        }
        case COMMAND_IS_CAR_PASSENGER_SEAT_FREE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (ScriptParams[1] < pVehicle->m_nMaxPassengers)
            {
                if (pVehicle->pPassengers[ScriptParams[1]] == NULL)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CHAR_IN_CAR_PASSENGER_SEAT:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pPassengers[ScriptParams[1]]);
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_IS_CHRIS_CRIMINAL:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bChrisCriminal = true;
            else
                pPed->m_nPedFlags.bChrisCriminal = false;
            return 0;
        case COMMAND_START_CREDITS:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STOP_CREDITS:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ARE_CREDITS_FINISHED:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_MUSIC_DOES_FADE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLAYER_HOOKER:
            return 0;
        case COMMAND_PLAY_END_OF_GAME_TUNE:
            return 0;
        case COMMAND_STOP_END_OF_GAME_TUNE:
            return 0;
        case COMMAND_GET_CAR_MODEL:
            CollectParameters(1);
            ScriptParams[0] = CPools::GetVehiclePool().GetAt(ScriptParams[0])->GetModelIndex();
            StoreParameters(1);
            return 0;
        case COMMAND_ARE_ANY_CAR_CHEATS_ACTIVATED:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_CHAR_SUFFERS_CRITICAL_HITS:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bNoCriticalHits = false;
            else
                pPed->m_nPedFlags.bNoCriticalHits = true;
            return 0;
        case COMMAND_IS_CHAR_SITTING_IN_CAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle == pVehicle)
                {
                    CTask* pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
                    if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE || pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                        LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_SITTING_IN_ANY_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                CTask* pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE || pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_ON_FOOT:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = TRUE;
            if (pPed->m_nPedFlags.bInVehicle || pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) ||
                pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER))
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands1100To1199(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObj;
    CPlayerInfo* pPlayer;
    CVector TempCoors;
    CVector TempVec;
    float NewX, NewY, NewZ;
    char FileName[50];
    uint8 CharLoop;
    char* pString;
    char TextLabel[10];
    uint32 loop;
    float HeadingLimit;
    CRunningScript *pCurrent, *pNextOne;
    float PercentageToStopMoving, PercentageToCatchUp;
    CBaseModelInfo* pBaseInfo;
    bool bPickupFound;
    CPad* pPad;
    int32 *pGlobalVar, *pLocalVar;
    int32 ActualIndex, PickupIndex;

    switch (CurrCommand)
    {
        case COMMAND_LOAD_SPLASH_SCREEN:
            return 0;
        case COMMAND_SET_JAMES_CAR_ON_PATH_TO_PLAYER:
            return 0;
        case COMMAND_LOAD_END_OF_GAME_TUNE:
            return 0;
        case COMMAND_SET_OBJECT_ROTATION:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            CWorld::Remove(pObj);
            pObj->SetOrientation(DEGTORAD(*(float*)&ScriptParams[1]), DEGTORAD(*(float*)&ScriptParams[2]), DEGTORAD(*(float*)&ScriptParams[3]));
            pObj->UpdateRwMatrix();
            pObj->UpdateRwFrame();
            CWorld::Add(pObj);
            return 0;
        case COMMAND_GET_DEBUG_CAMERA_COORDINATES:
            *(float*)&ScriptParams[0] = TheCamera.Cams[2].Source.x;
            *(float*)&ScriptParams[1] = TheCamera.Cams[2].Source.y;
            *(float*)&ScriptParams[2] = TheCamera.Cams[2].Source.z;
            StoreParameters(3);
            return 0;
        case COMMAND_IS_PLAYER_TARGETTING_CHAR:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPlayer->pPed->GetWeaponLockOnTarget())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypePed())
                {
                    if (pPlayer->pPed->GetWeaponLockOnTarget() == pPed)
                        LatestCmpFlagResult = TRUE;
                }
            }
            if (TheCamera.m_bUseMouse3rdPerson && pPlayer->pPed->GetPadFromPlayer()->GetTarget())
            {
                if (pPlayer->pPed->m_pMouseLockOnRecruitPed && pPlayer->pPed->m_pMouseLockOnRecruitPed == pPed)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_PLAYER_TARGETTING_OBJECT:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPlayer->pPed->GetWeaponLockOnTarget())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypeObject())
                {
                    if (pPlayer->pPed->GetWeaponLockOnTarget() == pObj)
                        LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME:
            ReadTextLabelFromScript(FileName, SCRIPT_TEXT_LABEL_LENGTH);
            for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
            {
                if (FileName[CharLoop] >= 'A' && FileName[CharLoop] <= 'Z')
                    FileName[CharLoop] += 'a' - 'A';
            }
            pCurrent = CTheScripts::pActiveScripts;
            while (pCurrent)
            {
                pNextOne = pCurrent->pNext;
                if (strcmp(pCurrent->ScriptName, FileName) == 0)
                {
                    if (CCustomScript* pCustom = CCustomScripts::AsCustom(pCurrent))
                    {
                        CCustomScripts::Terminate(pCustom);
                        pCurrent = pNextOne;
                        continue;
                    }
                    pCurrent->RemoveScriptFromList(&CTheScripts::pActiveScripts);
                    pCurrent->AddScriptToList(&CTheScripts::pIdleScripts);
                    pCurrent->ShutdownThisScript();
                }
                pCurrent = pNextOne;
            }
            return 0;
        case COMMAND_DISPLAY_TEXT_WITH_NUMBER:
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = *(float*)&ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = *(float*)&ScriptParams[1];
            CollectParameters(1);
            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;
            if (CTheScripts::NumberOfIntroTextLinesThisFrame < NUM_INTRO_TEXT_LINES)
                CTheScripts::NumberOfIntroTextLinesThisFrame++;
            return 0;
        case COMMAND_DISPLAY_TEXT_WITH_2_NUMBERS:
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = *(float*)&ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = *(float*)&ScriptParams[1];
            CollectParameters(2);
            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = ScriptParams[1];
            if (CTheScripts::NumberOfIntroTextLinesThisFrame < NUM_INTRO_TEXT_LINES)
                CTheScripts::NumberOfIntroTextLinesThisFrame++;
            return 0;
        case COMMAND_FAIL_CURRENT_MISSION:
            CTheScripts::FailCurrentMission = 2;
            return 0;
        case COMMAND_GET_CLOSEST_OBJECT_OF_TYPE:
            return 0;
        case COMMAND_SET_INTERPOLATION_PARAMETERS:
            CollectParameters(2);
            PercentageToStopMoving = *(float*)&ScriptParams[0];
            PercentageToCatchUp = 100.0f - PercentageToStopMoving;
            TheCamera.SetParametersForScriptInterpolation(PercentageToStopMoving, PercentageToCatchUp, ScriptParams[1]);
            return 0;
        case COMMAND_GET_DEBUG_CAMERA_POINT_AT:
            TempCoors.x = TheCamera.Cams[2].Source.x + TheCamera.Cams[2].Front.x;
            *(float*)&ScriptParams[0] = TempCoors.x;
            TempCoors.y = TheCamera.Cams[2].Source.y + TheCamera.Cams[2].Front.y;
            *(float*)&ScriptParams[1] = TempCoors.y;
            TempCoors.z = TheCamera.Cams[2].Source.z + TheCamera.Cams[2].Front.z;
            *(float*)&ScriptParams[2] = TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_ATTACH_CHAR_TO_CAR:
            CollectParameters(8);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            NewX = *(float*)&ScriptParams[2];
            NewY = *(float*)&ScriptParams[3];
            NewZ = *(float*)&ScriptParams[4];
            HeadingLimit = DEGTORAD(*(float*)&ScriptParams[6]);
            pPed->AttachPedToEntity(pVehicle, CVector(NewX, NewY, NewZ), ScriptParams[5], HeadingLimit, (eWeaponType)ScriptParams[7]);
            return 0;
        case COMMAND_DETACH_CHAR_FROM_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
            {
                if (pPed->m_pAttachToEntity)
                    pPed->DettachPedFromEntity();
            }
            return 0;
        case COMMAND_SET_CAR_STAY_IN_FAST_LANE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_CHAR_LAST_WEAPON_DAMAGE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
                pPed->LastDamagedWeaponType = -1;
            return 0;
        case COMMAND_CLEAR_CAR_LAST_WEAPON_DAMAGE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
                pVehicle->LastDamagedWeaponType = -1;
            return 0;
        case COMMAND_GET_RANDOM_COP_IN_AREA:
            return 0;
        case COMMAND_GET_DRIVER_OF_CAR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->pDriver)
                ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pDriver);
            else
                ScriptParams[0] = -1;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_NUMBER_OF_FOLLOWERS:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GIVE_REMOTE_CONTROLLED_MODEL_TO_PLAYER:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CURRENT_CHAR_WEAPON:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pPed->GetWeapon()->m_eWeaponType;
            StoreParameters(1);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_2D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_2D:
        case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_2D:
        case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D:
            LocateCharObjectCommand(CurrCommand);
            return 0;
        case COMMAND_SET_CAR_TEMP_ACTION:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->DriverlessControl.SetTempAction(ScriptParams[1], ScriptParams[2]);
            return 0;
        case COMMAND_IS_CHAR_ON_ANY_BIKE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CAN_CHAR_SEE_DEAD_CHAR:
        {
            ePedType PedType;
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            PedType = (ePedType)ScriptParams[1];
            const uint32 N = pPed->GetPedIntelligence()->GetMaxNumPedsInRange();
            CEntity** ppNearbyEntities = pPed->GetPedIntelligence()->GetNearbyPeds();
            LatestCmpFlagResult = FALSE;
            for (loop = 0; loop < N; loop++)
            {
                CEntity* pNearbyEntity = ppNearbyEntities[loop];
                if (pNearbyEntity)
                {
                    CPed* pNearbyPed = (CPed*)pNearbyEntity;
                    if (!pNearbyPed->IsAlive())
                    {
                        if (CPedGeometryAnalyser::CanPedTargetPed(*pPed, *pNearbyPed, true))
                        {
                            LatestCmpFlagResult = TRUE;
                            break;
                        }
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_SET_ENTER_CAR_RANGE_MULTIPLIER:
            return 0;
        case COMMAND_SET_THREAT_REACTION_RANGE_MULTIPLIER:
            return 0;
        case COMMAND_GET_REMOTE_CONTROLLED_CAR:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_PC_VERSION:
            UpdateCompareFlag(TRUE);
            return 0;
        case COMMAND_IS_MODEL_AVAILABLE:
            CollectParameters(1);
            pBaseInfo = (uint32)ScriptParams[0] < NUM_STOCK_MODEL_INFOS ? CModelInfo::GetModelInfo(ScriptParams[0]) : NULL;
            if (pBaseInfo)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SHUT_CHAR_UP:
            // ped speech is cut
            CollectParameters(2);
            return 0;
        case COMMAND_SET_ENABLE_RC_DETONATE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_RANDOM_ROUTE_SEED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->ForcedRandomSeed = ScriptParams[1];
            return 0;
        case COMMAND_IS_ANY_PICKUP_AT_COORDS:
        {
            CVector vecFirst, vecDiff;

            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];

            vecFirst = CVector(NewX, NewY, NewZ);

            bPickupFound = FALSE;
            LatestCmpFlagResult = FALSE;
            PickupIndex = 0;
            while (PickupIndex < NUMPICKUPS && !bPickupFound)
            {
                if (CPickups::aPickUps[PickupIndex].Type != PICKUP_NONE)
                {
                    vecDiff = CPickups::aPickUps[PickupIndex].GetCoors() - vecFirst;
                    if (vecDiff.Magnitude() < 0.5f)
                        bPickupFound = TRUE;
                }
                PickupIndex++;
            }
            if (bPickupFound)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_REMOVE_ALL_CHAR_WEAPONS:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->ClearWeapons();
            return 0;
        case COMMAND_HAS_CHAR_GOT_WEAPON:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            for (loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
            {
                if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
                {
                    LatestCmpFlagResult = TRUE;
                    break;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_TANK_DETONATE_CARS:
            return 0;
        case COMMAND_GET_POSITION_OF_ANALOGUE_STICKS:
            CollectParameters(1);
            pPad = CPad::GetPad(ScriptParams[0]);
            ScriptParams[0] = pPad->NewState.LeftStickX;
            ScriptParams[1] = pPad->NewState.LeftStickY;
            ScriptParams[2] = pPad->NewState.RightStickX;
            ScriptParams[3] = pPad->NewState.RightStickY;
            StoreParameters(4);
            return 0;
        case COMMAND_IS_CAR_ON_FIRE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pVehicle->m_pFire)
                LatestCmpFlagResult = TRUE;
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
                LatestCmpFlagResult = TRUE;
            if (pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CAR_TYRE_BURST:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            // the script names a car's wheel (0-3) or 4 for any of them
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                if (ScriptParams[1] == SCRIPT_ANY_WHEEL)
                {
                    for (loop = 0; loop < 2; loop++)
                    {
                        if (((CBike*)pVehicle)->m_nWheelStatus[loop] == DT_WHEEL_BURST)
                            LatestCmpFlagResult = TRUE;
                    }
                }
                else
                {
                    // a bike has two wheels, front (0) and rear (1): the car's wheels 2 and 3 fold onto them
                    if (ScriptParams[1] == 2)
                        ScriptParams[1] = 0;
                    else if (ScriptParams[1] == 3)
                        ScriptParams[1] = 1;
                    if (((CBike*)pVehicle)->m_nWheelStatus[ScriptParams[1]] == DT_WHEEL_BURST)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
            {
                if (ScriptParams[1] == SCRIPT_ANY_WHEEL)
                {
                    for (loop = 0; loop < MAX_WHEELS; loop++)
                    {
                        if (((CAutomobile*)pVehicle)->Damage.GetWheelStatus(loop) == DT_WHEEL_BURST)
                            LatestCmpFlagResult = TRUE;
                    }
                }
                else if (((CAutomobile*)pVehicle)->Damage.GetWheelStatus(ScriptParams[1]) == DT_WHEEL_BURST)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_INITIALISE_OBJECT_PATH:
            return 0;
        case COMMAND_SET_OBJECT_PATH_SPEED:
            return 0;
        case COMMAND_SET_OBJECT_PATH_POSITION:
            return 0;
        case COMMAND_CLEAR_OBJECT_PATH:
            return 0;
        case COMMAND_HELI_GOTO_COORDS:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_INT_VAR_EQUAL_TO_CONSTANT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar == ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_EQUAL_TO_CONSTANT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar == ScriptParams[0]);
            return 0;
        case COMMAND_GET_DEAD_CHAR_PICKUP_COORDS:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_PROTECTION_PICKUP:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
            {
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
                NewZ += 0.5f;
            }
            PickupIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
            ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MODEL_BIGDOLLAR, PICKUP_ASSET_REVENUE, ScriptParams[3], ScriptParams[4], false, NULL);
            StoreParameters(1);
            return 0;
        case COMMAND_IS_CHAR_IN_ANY_BOAT:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BOAT)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_IN_ANY_HELI:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_HELI)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_IN_ANY_PLANE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_PLANE)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_IN_WATER:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed && pPed->m_nPhysicalFlags.bIsInWater)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_VAR_INT_TO_CONSTANT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar = ScriptParams[0];
            return 0;
        case COMMAND_SET_LVAR_INT_TO_CONSTANT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar = ScriptParams[0];
            return 0;
    }
    return -1;
}
