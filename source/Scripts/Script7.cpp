#include "../Animation/AnimManager.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Entities/AEPedSpeechAudioEntity.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColStore.h"
#include "../Core/KeyGen.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Wanted.h"
#include "../Renderer/MBlur.h"
#include "../Renderer/World/Coronas.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Ropes.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/World.h"
#include "Commands.h"
#include "Script.h"

#include <limits>

int8 CRunningScript::ProcessCommands1200To1299(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObj;
    CPlayerInfo* pPlayer;
    CVector TempCoors, NewCoors;
    float NewX, NewY, NewZ;
    float HeadingLimit;
    float CarSpeed;
    char AnimBlockName[16];
    int32 *pGlobalVar, *pLocalVar;
    int32 BlipIndex, ActualIndex;
    CNodeAddress Node1, Node2;
    float Orientation;
    CNodeAddress ResultNode;
    CAnimBlock* pAnimBlock;
    int32 AnimBlockIndex;
    const float NoGroundZ = SCRIPT_FIND_GROUND_Z;
    const int32 AnimBlockNameLength = 16;
    const int32 TextLabelLength = SCRIPT_TEXT_LABEL_LENGTH;
    const float NodeSearchDist = PF_HUGE_DIST;
    const float CoronaRange = 150.0f;
    const float CoronaFadeSpeed = 15.0f;
    const int32 StandStillTime = SCRIPT_STAND_STILL_FOREVER;
    const float StandStillBlendDelta = 8.0f;
    int32 AmmoTotal;
    float temp_float;

    switch (CurrCommand)
    {
        case COMMAND_IS_INT_VAR_GREATER_THAN_CONSTANT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar > ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_THAN_CONSTANT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar > ScriptParams[0]);
            return 0;
        case COMMAND_IS_CONSTANT_GREATER_THAN_INT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(ScriptParams[0] > *pGlobalVar);
            return 0;
        case COMMAND_IS_CONSTANT_GREATER_THAN_INT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(ScriptParams[0] > *pLocalVar);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_OR_EQUAL_TO_CONSTANT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar >= ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_OR_EQUAL_TO_CONSTANT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar >= ScriptParams[0]);
            return 0;
        case COMMAND_IS_CONSTANT_GREATER_OR_EQUAL_TO_INT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(ScriptParams[0] >= *pGlobalVar);
            return 0;
        case COMMAND_IS_CONSTANT_GREATER_OR_EQUAL_TO_INT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(ScriptParams[0] >= *pLocalVar);
            return 0;
        case COMMAND_GET_CHAR_WEAPON_IN_SLOT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pPed->m_WeaponSlots[ScriptParams[1] - 1].m_eWeaponType;
            AmmoTotal = pPed->m_WeaponSlots[ScriptParams[1] - 1].m_nAmmoTotal;
            ScriptParams[1] = AmmoTotal;
            ScriptParams[2] = CPickups::ModelForWeapon((eWeaponType)ScriptParams[0]);
            StoreParameters(3);
            return 0;
        case COMMAND_GET_CLOSEST_STRAIGHT_ROAD:
        {
            CollectParameters(5);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(7);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_CAR_FORWARD_SPEED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CarSpeed = *(float*)&ScriptParams[1];
            pVehicle->m_vecMoveSpeed = pVehicle->GetMatrix().GetForward() * (CarSpeed / 60.0f);
            // a heli keeps its rotor speed in m_aWheelAngularVelocity[1]: start it at full speed
            if ((pVehicle->pHandling->mFlags & MF_IS_HELI) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                ((CAutomobile*)pVehicle)->m_aWheelAngularVelocity[1] = 0.22f;
            return 0;
        case COMMAND_SET_AREA_VISIBLE:
            CollectParameters(1);
            CGame::currArea = ScriptParams[0];
            CStreaming::RemoveBuildingsNotInArea(ScriptParams[0]);
            return 0;
        case COMMAND_SET_CUTSCENE_ANIM_TO_LOOP:
            return 0;
        case COMMAND_MARK_CAR_AS_CONVOY_CAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bPartOfConvoy = true;
            else
                pVehicle->m_nVehicleFlags.bPartOfConvoy = false;
            return 0;
        case COMMAND_RESET_HAVOC_CAUSED_BY_PLAYER:
        case COMMAND_GET_HAVOC_CAUSED_BY_PLAYER:
            return 0;
        case COMMAND_CREATE_SCRIPT_ROADBLOCK:
        {
            CollectParameters(7);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_ALL_SCRIPT_ROADBLOCKS:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            TempCoors = CVector(NewX, NewY, NewZ);
            NewCoors = Multiply3x3(pPed->GetMatrix(), TempCoors);
            NewCoors += pPed->GetPosition();
            *(float*)&ScriptParams[0] = NewCoors.x;
            *(float*)&ScriptParams[1] = NewCoors.y;
            *(float*)&ScriptParams[2] = NewCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_HAS_CHAR_BEEN_PHOTOGRAPHED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SWITCH_SECURITY_CAMERA:
            return 0;
        case COMMAND_IS_CHAR_IN_FLYING_VEHICLE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_PLANE || pPed->m_pMyVehicle->GetVehicleAppearance() == APR_HELI)
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_COORD:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= NoGroundZ)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ActualIndex = CollectNextParameterWithoutIncreasingPC();
            CRadar::GetActualBlipArrayIndex(ActualIndex);
            BlipIndex = CRadar::SetShortRangeCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), BLIP_COLOUR_RED_ALT, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_HELI_ORIENTATION:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            Orientation = *(float*)&ScriptParams[1];
            Orientation = Orientation + 90.0f;
            Orientation = DEGTORAD(Orientation);
            while (Orientation < 0.0f)
                Orientation += TWOPI;
            while (Orientation > TWOPI)
                Orientation -= TWOPI;
            ((CAutomobile*)pVehicle)->SetHeliOrientation(Orientation);
            return 0;
        case COMMAND_CLEAR_HELI_ORIENTATION:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ((CAutomobile*)pVehicle)->ClearHeliOrientation();
            return 0;
        case COMMAND_PLANE_GOTO_COORDS:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NTH_CLOSEST_CAR_NODE:
        {
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= NoGroundZ)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ResultNode = ThePaths.FindNthNodeClosestToCoors(CVector(NewX, NewY, NewZ), 0, NodeSearchDist, false, true, ScriptParams[3] - 1, false, false, NULL);
            bool bSuccess;
            CVector Temp = ThePaths.FindNodeCoorsForScript(ResultNode, &bSuccess);
            if (bSuccess)
            {
                ScriptParams[0] = *(int32*)&Temp.x;
                ScriptParams[1] = *(int32*)&Temp.y;
                ScriptParams[2] = *(int32*)&Temp.z;
                LatestCmpFlagResult = true;
            }
            else
            {
                temp_float = 0.0f;
                ScriptParams[0] = *(int32*)&temp_float;
                ScriptParams[1] = *(int32*)&temp_float;
                ScriptParams[2] = *(int32*)&temp_float;
                LatestCmpFlagResult = false;
            }
            StoreParameters(3);
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_DRAW_WEAPONSHOP_CORONA:
            CollectParameters(9);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= NoGroundZ)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            CCoronas::RegisterCorona((uintptr_t)this + (uintptr_t)PCPointer, NULL, ScriptParams[6], ScriptParams[7], ScriptParams[8], 255, CVector(NewX, NewY, NewZ),
                                     *(float*)&ScriptParams[3], CoronaRange, ScriptParams[4], ScriptParams[5], CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, 0.2f, false, CoronaFadeSpeed, false, false);
            return 0;
        case COMMAND_SET_ENABLE_RC_DETONATE_ON_CONTACT:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FREEZE_CHAR_POSITION:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPhysicalFlags.bCoorsFrozenByScript = true;
            else
                pPed->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            return 0;
        case COMMAND_SET_CHAR_DROWNS_IN_WATER:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bDrownsInWater = true;
            else
                pPed->m_nPedFlags.bDrownsInWater = false;
            return 0;
        case COMMAND_SET_OBJECT_RECORDS_COLLISIONS:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObj->SetUsesCollisionRecords(true);
            else
                pObj->SetUsesCollisionRecords(false);
            return 0;
        case COMMAND_HAS_OBJECT_COLLIDED_WITH_ANYTHING:
            CollectParameters(1);
            LatestCmpFlagResult = false;
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (pObj->m_nNoOfCollisionRecords > 0)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_RC_BUGGY:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CHAR_ARMOUR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = (int32)pPed->m_nArmour;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_HELI_STABILISER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bHeliMinimumTilt = true;
            else
                pVehicle->m_nVehicleFlags.bHeliMinimumTilt = false;
            return 0;
        case COMMAND_SET_CAR_STRAIGHT_LINE_DISTANCE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_POP_CAR_BOOT:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ((CAutomobile*)pVehicle)->PopBoot();
            return 0;
        case COMMAND_SHUT_PLAYER_UP:
            CollectParameters(2);
            return 0;
        case COMMAND_SET_PLAYER_MOOD:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REQUEST_COLLISION:
            CollectParameters(2);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            CColStore::RequestCollision(CVector(NewX, NewY, 0.0f), CGame::currArea);
            return 0;
        case COMMAND_LOCATE_OBJECT_2D:
        case COMMAND_LOCATE_OBJECT_3D:
            LocateObjectCommand(CurrCommand);
            return 0;
        case COMMAND_IS_OBJECT_IN_WATER:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pObj && pObj->m_nPhysicalFlags.bIsInWater)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_OBJECT_IN_AREA_2D:
        case COMMAND_IS_OBJECT_IN_AREA_3D:
            ObjectInAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_TASK_TOGGLE_DUCK:
        {
            CollectParameters(2);
            CTask* pTask = new CTaskSimpleDuckToggle(ScriptParams[1]);
            GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
            return 0;
        }
        case COMMAND_REQUEST_ANIMATION:
            ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
            AnimBlockIndex = CAnimManager::GetAnimationBlockIndex(AnimBlockName);
            CStreaming::RequestAnimations(AnimBlockIndex, STRFLAG_MISSION_REQUIRED);
            CTheScripts::ScriptResourceManager.AddToResourceManager(AnimBlockIndex, SCRIPT_RESOURCE_ANIMATION, this);
            return 0;
        case COMMAND_HAS_ANIMATION_LOADED:
            ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
            pAnimBlock = CAnimManager::GetAnimationBlock(AnimBlockName);
            LatestCmpFlagResult = false;
            if (pAnimBlock->m_loaded == true)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_ANIMATION:
            ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
            AnimBlockIndex = CAnimManager::GetAnimationBlockIndex(AnimBlockName);
            if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(AnimBlockIndex, SCRIPT_RESOURCE_ANIMATION, this))
                CStreaming::SetMissionDoesntRequireAnimations(AnimBlockIndex);
            return 0;
        case COMMAND_IS_CHAR_WAITING_FOR_WORLD_COLLISION:
            CollectParameters(1);
            LatestCmpFlagResult = false;
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nFlags.bIsStaticWaitingForCollision)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CAR_WAITING_FOR_WORLD_COLLISION:
            CollectParameters(1);
            LatestCmpFlagResult = false;
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ATTACH_CHAR_TO_OBJECT:
            CollectParameters(8);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            NewCoors = CVector(*(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]);
            HeadingLimit = DEGTORAD(*(float*)&ScriptParams[6]);
            pPed->AttachPedToEntity(pObj, NewCoors, ScriptParams[5], HeadingLimit, (eWeaponType)ScriptParams[7]);
            return 0;
        case COMMAND_SET_CHAR_AS_PLAYER_FRIEND:
            return 0;
        case COMMAND_DISPLAY_NTH_ONSCREEN_COUNTER_WITH_STRING:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(2);
            char Label[TextLabelLength + 1];
            ReadTextLabelFromScript(Label, TextLabelLength);
            OnscreenTimer.AddCounter(VarIndex, ScriptParams[0], Label, ScriptParams[1] - 1);
            return 0;
        }
        case COMMAND_ADD_SET_PIECE:
        {
            CollectParameters(13);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_EXTRA_COLOURS:
            CollectParameters(2);
            if (ScriptParams[1])
                CTimeCycle::StartExtraColour(ScriptParams[0] - 1, true);
            else
                CTimeCycle::StartExtraColour(ScriptParams[0] - 1, false);
            return 0;
        case COMMAND_CLEAR_EXTRA_COLOURS:
            CollectParameters(1);
            if (ScriptParams[0])
                CTimeCycle::StopExtraColour(true);
            else
                CTimeCycle::StopExtraColour(false);
            return 0;
        case COMMAND_GET_WHEELIE_STATS:
            CollectParameters(1);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            ScriptParams[0] = pPlayer->nBestCarTwoWheelsTimeMs;
            *(float*)&ScriptParams[1] = pPlayer->fBestCarTwoWheelsDistM;
            ScriptParams[2] = pPlayer->nBestBikeWheelieTimeMs;
            *(float*)&ScriptParams[3] = pPlayer->fBestBikeWheelieDistM;
            ScriptParams[4] = pPlayer->nBestBikeStoppieTimeMs;
            *(float*)&ScriptParams[5] = pPlayer->fBestBikeStoppieDistM;
            StoreParameters(6);
            pPlayer->nBestCarTwoWheelsTimeMs = 0;
            pPlayer->fBestCarTwoWheelsDistM = 0.0f;
            pPlayer->nBestBikeWheelieTimeMs = 0;
            pPlayer->fBestBikeWheelieDistM = 0.0f;
            pPlayer->nBestBikeStoppieTimeMs = 0;
            pPlayer->fBestBikeStoppieDistM = 0.0f;
            return 0;
        case COMMAND_BURST_CAR_TYRE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                // a bike has two wheels, front (0) and rear (1): the car's wheels 2 and 3 fold onto them
                if (ScriptParams[1] == 2)
                    ScriptParams[1] = 0;
                else if (ScriptParams[1] == 3)
                    ScriptParams[1] = 1;
                pVehicle->BurstTyre(ScriptParams[1], true);
            }
            else
                pVehicle->BurstTyre(ScriptParams[1], true);
            return 0;
        case COMMAND_IS_PLAYER_WEARING:
        {
            char TextureName[SCRIPT_TEXT_LABEL16_LENGTH];
            CollectParameters(2);
            int32 clothesId = ScriptParams[1];
            uint32 texKey = CWorld::Players[ScriptParams[0]].PlayerPedData.m_pClothes->GetTexture(clothesId);
            ReadTextLabelFromScript(TextureName, SCRIPT_TEXT_LABEL16_LENGTH);
            if (texKey == CKeyGen::GetUppercaseKey(TextureName))
                LatestCmpFlagResult = true;
            else
                LatestCmpFlagResult = false;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_SET_PLAYER_CAN_DO_DRIVE_BY:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (ScriptParams[1])
                pPlayer->bCanDoDriveBy = true;
            else
                pPlayer->bCanDoDriveBy = false;
            return 0;
        case COMMAND_CREATE_SWAT_ROPE:
        {
            CollectParameters(5);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_MODEL_COMPONENTS:
            CollectParameters(3);
            CVehicleModelInfo::SetComponentsToUse(ScriptParams[1], ScriptParams[2]);
            return 0;
        case COMMAND_SWITCH_LIFT_CAMERA:
            return 0;
        case COMMAND_CLOSE_ALL_CAR_DOORS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ((CAutomobile*)pVehicle)->CloseAllDoors();
            return 0;
        case COMMAND_GET_DISTANCE_BETWEEN_COORDS_2D:
        {
            CVector2D vecFirst2D, vecSecond2D, vecDiff2D;
            CollectParameters(4);
            vecFirst2D.x = *(float*)&ScriptParams[0];
            vecFirst2D.y = *(float*)&ScriptParams[1];
            vecSecond2D.x = *(float*)&ScriptParams[2];
            vecSecond2D.y = *(float*)&ScriptParams[3];
            vecDiff2D = vecFirst2D - vecSecond2D;
            *(float*)&ScriptParams[0] = vecDiff2D.Magnitude();
            StoreParameters(1);
            return 0;
        }
        case COMMAND_GET_DISTANCE_BETWEEN_COORDS_3D:
        {
            CVector vecFirst3D, vecSecond3D, vecDiff3D;
            CollectParameters(6);
            vecFirst3D.x = *(float*)&ScriptParams[0];
            vecFirst3D.y = *(float*)&ScriptParams[1];
            vecFirst3D.z = *(float*)&ScriptParams[2];
            vecSecond3D.x = *(float*)&ScriptParams[3];
            vecSecond3D.y = *(float*)&ScriptParams[4];
            vecSecond3D.z = *(float*)&ScriptParams[5];
            vecDiff3D = vecFirst3D - vecSecond3D;
            *(float*)&ScriptParams[0] = vecDiff3D.Magnitude();
            StoreParameters(1);
            return 0;
        }
        case COMMAND_POP_CAR_BOOT_USING_PHYSICS:
            return 0;
        case COMMAND_SORT_OUT_OBJECT_COLLISION_WITH_CAR:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            pObj->m_pNOCollisionVehicle = pVehicle;
            return 0;
        case COMMAND_GET_MAX_WANTED_LEVEL:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PRINT_HELP_FOREVER:
        {
            char Label[TextLabelLength + 1];
            ReadTextLabelFromScript(Label, TextLabelLength);
            if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
                CHud::SetHelpMessage(TheText.Get(Label), false, true);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        }
        case COMMAND_PRINT_HELP_FOREVER_WITH_NUMBER:
        {
            char Label[TextLabelLength + 1];
            ReadTextLabelFromScript(Label, TextLabelLength);
            CollectParameters(1);
            if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
                CHud::SetHelpMessageWithNumber(TheText.Get(Label), ScriptParams[0], false, true);
            return 0;
        }
    }
    return -1;
}

int8 CRunningScript::ProcessCommands1300To1399(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pSecondVehicle;
    CObject* pObj;
    CPlayerInfo* pPlayer;
    float NewX, NewY, NewZ;
    char TextLabel[10];
    int32 PickupIndex, BlipIndex, ActualIndex;
    CVector TempCoors;
    char* pString;
    int32 CarPoolIndex, RandomCarIndex;
    CVector PlayerPos;

    switch (CurrCommand)
    {
        case COMMAND_LOAD_AND_LAUNCH_MISSION_EXCLUSIVE:
            return 0;
        case COMMAND_CREATE_LOCKED_PROPERTY_PICKUP:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            PickupIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
            PickupIndex = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MODEL_PROPERTY_LOCKED, PICKUP_PROPERTY_LOCKED, 0, 0, false, TextLabel);
            ScriptParams[0] = PickupIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_CREATE_FORSALE_PROPERTY_PICKUP:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            PickupIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
            ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MODEL_PROPERTY_FSALE, PICKUP_PROPERTY_FORSALE, ScriptParams[3], 0, false, TextLabel);
            StoreParameters(1);
            return 0;
        case COMMAND_FREEZE_CAR_POSITION:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nPhysicalFlags.bInfiniteMass = true;
                pVehicle->m_nPhysicalFlags.bInfiniteMassFixed = true;
                pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = true;
                pVehicle->SkipPhysics();
                pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                pVehicle->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            }
            else
            {
                pVehicle->m_nPhysicalFlags.bInfiniteMass = false;
                pVehicle->m_nPhysicalFlags.bInfiniteMassFixed = false;
                pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            }
            return 0;
        case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = false;
            if (pPed)
            {
                if (pPed->pLastDamageEntity)
                {
                    if (pPed->pLastDamageEntity == pSecondPed)
                        LatestCmpFlagResult = true;
                    if (pSecondPed->m_nPedFlags.bInVehicle)
                    {
                        if (pPed->pLastDamageEntity == pSecondPed->m_pMyVehicle)
                            LatestCmpFlagResult = true;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = false;
            if (pPed)
            {
                if (pPed->pLastDamageEntity)
                {
                    if (pPed->pLastDamageEntity == pVehicle)
                        LatestCmpFlagResult = true;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_CHAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] != -1)
                pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = false;
            if (pVehicle)
            {
                if (pVehicle->pLastDamageEntity)
                {
                    if (ScriptParams[1] != -1)
                    {
                        if (pVehicle->pLastDamageEntity == pSecondPed)
                            LatestCmpFlagResult = true;
                        if (pSecondPed->m_nPedFlags.bInVehicle)
                        {
                            if (pVehicle->pLastDamageEntity == pSecondPed->m_pMyVehicle)
                                LatestCmpFlagResult = true;
                        }
                    }
                    else
                    {
                        if (pVehicle->pLastDamageEntity->GetIsTypePed())
                            LatestCmpFlagResult = true;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_CAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] != -1)
                pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = false;
            if (pVehicle)
            {
                if (pVehicle->pLastDamageEntity)
                {
                    if (ScriptParams[1] != -1)
                    {
                        if (pVehicle->pLastDamageEntity == pSecondVehicle)
                            LatestCmpFlagResult = true;
                    }
                    else
                    {
                        if (pVehicle->pLastDamageEntity->GetIsTypeVehicle())
                            LatestCmpFlagResult = true;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_RADIO_CHANNEL:
            ScriptParams[0] = AudioEngine.GetCurrentRadioStationID() - 1; // the script's channels have no police band
            StoreParameters(1);
            return 0;
        case COMMAND_IS_CHAR_DROWNING_IN_WATER:
        case COMMAND_DISABLE_CUTSCENE_SHADOWS:
        case COMMAND_HAS_GLASS_BEEN_SHATTERED_NEARBY:
        case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_BONE:
        case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_COMPONENT:
            return 0;
        case COMMAND_SET_CHAR_STAY_IN_CAR_WHEN_JACKED:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bStayInCarOnJack = true;
            else
                pPed->m_nPedFlags.bStayInCarOnJack = false;
            return 0;
        case COMMAND_SET_PLAYER_DRUNKENNESS:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pPlayer->PlayerPedData.m_nDrunkenness = ScriptParams[1];
            pPlayer->PlayerPedData.m_bFadeDrunkenness = false;
            if (pPlayer->PlayerPedData.m_nDrunkenness == 0)
                CMBlur::ClearDrunkBlur();
            return 0;
        case COMMAND_GET_RANDOM_CAR_OF_TYPE_IN_AREA_NO_SAVE:
            CollectParameters(5);
            CarPoolIndex = CPools::GetVehiclePool().GetSize();
            RandomCarIndex = -1;
            while (CarPoolIndex-- && RandomCarIndex == -1)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
                if (pVehicle)
                {
                    if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                    {
                        if ((pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) && pVehicle->CanBeDeleted())
                        {
                            if (pVehicle->IsWithinArea(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3]))
                            {
                                RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                                pVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
                            }
                        }
                    }
                }
            }
            ScriptParams[0] = RandomCarIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAN_BURST_CAR_TYRES:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bTyresDontBurst = false;
            else
                pVehicle->m_nVehicleFlags.bTyresDontBurst = true;
            return 0;
        case COMMAND_SET_PLAYER_AUTO_AIM:
            return 0;
        case COMMAND_FIRE_HUNTER_GUN:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REMOVE_EVERYTHING_FOR_HUGE_CUTSCENE:
            return 0;
        case COMMAND_IS_CHAR_TOUCHING_VEHICLE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = false;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetHasCollidedWith(pVehicle))
                    LatestCmpFlagResult = true;
            }
            else
            {
                if (pPed->GetHasCollidedWith(pVehicle))
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CHECK_FOR_PED_MODEL_AROUND_PLAYER:
            return 0;
        case COMMAND_SET_CHAR_CAN_BE_SHOT_IN_VEHICLE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bCanBeShotInVehicle = true;
            else
                pPed->m_nPedFlags.bCanBeShotInVehicle = false;
            return 0;
        case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_VEHICLE:
            return 0;
        case COMMAND_LOAD_MISSION_TEXT:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_TONIGHTS_EVENT:
            return 0;
        case COMMAND_CLEAR_CHAR_LAST_DAMAGE_ENTITY:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
                pPed->pLastDamageEntity = NULL;
            return 0;
        case COMMAND_CLEAR_CAR_LAST_DAMAGE_ENTITY:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
                pVehicle->pLastDamageEntity = NULL;
            return 0;
        case COMMAND_FREEZE_OBJECT_POSITION:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pObj->m_nPhysicalFlags.bInfiniteMass = true;
                pObj->m_nPhysicalFlags.bCoorsFrozenByScript = true;
            }
            else
            {
                pObj->m_nPhysicalFlags.bInfiniteMass = false;
                pObj->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            }
            return 0;
        case COMMAND_SET_PLAYER_HAS_MET_DEBBIE_HARRY:
        case COMMAND_SET_RIOT_INTENSITY:
            return 0;
        case COMMAND_REMOVE_WEAPON_FROM_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->ClearWeapon((eWeaponType)ScriptParams[1]);
            return 0;
        case COMMAND_SET_UP_TAXI_SHORTCUT:
        case COMMAND_CLEAR_TAXI_SHORTCUT:
            return 0;
        case COMMAND_CREATE_CLOTHES_PICKUP:
            return 0;
        case COMMAND_MAKE_PLAYER_FIRE_PROOF:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (ScriptParams[1])
                pPlayer->FireProof = true;
            else
                pPlayer->FireProof = false;
            return 0;
        case COMMAND_INCREASE_PLAYER_MAX_HEALTH:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pPlayer->MaxHealth += ScriptParams[1];
            pPlayer->pPed->m_nHealth = pPlayer->MaxHealth;
            return 0;
        case COMMAND_INCREASE_PLAYER_MAX_ARMOUR:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pPlayer->MaxArmour += ScriptParams[1];
            pPlayer->pPed->m_nArmour = pPlayer->MaxArmour;
            return 0;
        case COMMAND_CREATE_RANDOM_CHAR_AS_DRIVER:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_RANDOM_CHAR_AS_PASSENGER:
        {
            CollectParameters(2);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ENSURE_PLAYER_HAS_DRIVE_BY_WEAPON:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (pPlayer->pPed->m_nPedFlags.bInVehicle)
            {
                if (pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType)
                {
                    if (pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal < ScriptParams[1])
                        pPlayer->pPed->SetAmmo(pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType, ScriptParams[1]);
                }
                else
                {
                    pPlayer->pPed->GiveWeapon(WEAPONTYPE_MICRO_UZI, ScriptParams[1], true);
                    if (pPlayer->pPed->m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
                        pPlayer->pPed->m_eStoredWeapon = pPlayer->pPed->GetWeapon()->GetWeaponType();
                    pPlayer->pPed->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
                }
            }
            return 0;
        case COMMAND_MAKE_HELI_COME_CRASHING_DOWN:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ADD_EXPLOSION_NO_SOUND:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ScriptParams[3], CVector(NewX, NewY, NewZ), 0, false, -1.0f, false);
            return 0;
        case COMMAND_SET_OBJECT_AREA_VISIBLE:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pObj->SetAreaCode(ScriptParams[1]);
            return 0;
        case COMMAND_SET_CHAR_NEVER_TARGETTED:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bNeverEverTargetThisPed = true;
            else
                pPed->m_nPedFlags.bNeverEverTargetThisPed = false;
            return 0;
        case COMMAND_LOAD_UNCOMPRESSED_ANIM:
            return 0;
        case COMMAND_WAS_CUTSCENE_SKIPPED:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_IS_CHAR_IN_ANY_POLICE_VEHICLE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                // model 430 is the police boat (Predator)
                if (pPed->m_pMyVehicle->IsLawEnforcementVehicle() && pPed->m_pMyVehicle->GetModelIndex() != MODEL_PREDATOR)
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DOES_CHAR_EXIST:
            CollectParameters(1);
            LatestCmpFlagResult = false;
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DOES_VEHICLE_EXIST:
            CollectParameters(1);
            LatestCmpFlagResult = false;
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_CONTACT_POINT:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ActualIndex = CollectNextParameterWithoutIncreasingPC();
            CRadar::GetActualBlipArrayIndex(ActualIndex);
            BlipIndex = CRadar::SetShortRangeCoordBlip(BLIPTYPE_CONTACT, CVector(NewX, NewY, NewZ), 2, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_ALL_TAXIS_HAVE_NITRO:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FREEZE_CAR_POSITION_AND_DONT_LOAD_COLLISION:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nPhysicalFlags.bInfiniteMass = true;
                pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = true;
                if (IsThisAMissionScript)
                {
                    CWorld::Remove(pVehicle);
                    pVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
                    CWorld::Add(pVehicle);
                }
            }
            else
            {
                pVehicle->m_nPhysicalFlags.bInfiniteMass = false;
                pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = false;
                pVehicle->m_nNoOfStaticFrames = 0;
            }
            return 0;
        case COMMAND_FREEZE_CHAR_POSITION_AND_DONT_LOAD_COLLISION:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->m_nPhysicalFlags.bCoorsFrozenByScript = true;
                if (IsThisAMissionScript)
                {
                    CWorld::Remove(pPed);
                    pPed->m_nFlags.bIsStaticWaitingForCollision = true;
                    CWorld::Add(pPed);
                }
            }
            else
                pPed->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            return 0;
    }
    return -1;
}
