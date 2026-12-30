#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/KeyGen.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Events/EventGroup.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/Player.h"
#include "../Peds/Tasks/TaskAnims.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Peds/Tasks/TaskPlayer.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Birds.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Interiors/InteriorManager.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pools.h"
#include "../World/Ropes.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/Shadows.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Script.h"

#include <new>
#include <string.h>

void CRunningScript::PlayAnimScriptCommand(int32 CurrCommand)
{
    char AnimName[24], AnimGroupName[16];
    CTask* pTask;
    bool bRepositionWhenFinished = FALSE;
    bool bInterruptable = TRUE;

    CollectParameters(1);
    const int iPedID = ScriptParams[0];
    ReadTextLabelFromScript(AnimName, sizeof(AnimName));
    ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);

    switch (CurrCommand)
    {
        case COMMAND_TASK_PLAY_ANIM:
        case COMMAND_TASK_PLAY_ANIM_SECONDARY:
            CollectParameters(6);
            break;
        case COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE:
            bInterruptable = FALSE;
            CollectParameters(6);
            break;
        case COMMAND_TASK_PLAY_ANIM_WITH_FLAGS:
            CollectParameters(8);
            bInterruptable = (ScriptParams[6] != 0);
            bRepositionWhenFinished = (ScriptParams[7] != 0);
            break;
    }

    const float fBlendDelta = *(float*)&ScriptParams[0];
    const int iTime = ScriptParams[5];

    int32 flags = ABA_FLAG_ISPARTIAL;
    if (ScriptParams[1] || (iTime > 0 && ScriptParams[4] == 0))
    {
        flags |= ABA_FLAG_ISLOOPED;
    }
    if (ScriptParams[2])
    {
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    }
    if (ScriptParams[3])
    {
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    }
    if (ScriptParams[4] == 0)
    {
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    }
    if (CurrCommand == COMMAND_TASK_PLAY_ANIM_SECONDARY)
    {
        flags |= ABA_FLAG_USER3;
    }

    // no sequences
    bool bRunInSequence = false;

    if (iTime > 0)
    {
        pTask = new CTaskSimpleRunNamedAnim(AnimName, AnimGroupName, flags, fBlendDelta, iTime, !bInterruptable, bRunInSequence, bRepositionWhenFinished, false);
    }
    else
    {
        pTask = new CTaskSimpleRunNamedAnim(AnimName, AnimGroupName, flags, fBlendDelta, -1, !bInterruptable, bRunInSequence, bRepositionWhenFinished, false);
    }

    if (CurrCommand == COMMAND_TASK_PLAY_ANIM_SECONDARY)
    {
        // run the anim as the ped's secondary partial anim task, straight on the ped
        CPed* pPed = iPedID != -1 ? CPools::GetPedPool().GetAt(iPedID) : NULL;
        if (pPed == NULL)
        {
            delete pTask;
            return;
        }
        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        if (iVacantSlot >= 0)
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, pTask);
        return;
    }

    GivePedScriptedTask(iPedID, pTask, CurrCommand);
}

void CTheScripts::ReinitialiseSwitchStatementData()
{
    NumberOfEntriesStillToReadForSwitch = 0;
    ValueToCheckInSwitchStatement = 0;
    SwitchDefaultExists = FALSE;
    SwitchDefaultAddress = 0;
    NumberOfEntriesInSwitchTable = 0;
}

void CTheScripts::AddToSwitchJumpTable(int32 NewValue, int32 NewAddress)
{
    SwitchJumpTable[NumberOfEntriesInSwitchTable].Value = NewValue;
    SwitchJumpTable[NumberOfEntriesInSwitchTable].Address = NewAddress;
    NumberOfEntriesInSwitchTable++;
}

void CTheScripts::UseSwitchJumpTable(int32* pJumpAddress)
{
    bool bFound;
    uint8 Lowest, Highest, CurrentCheckIndex;

    *pJumpAddress = 0;

    Lowest = 0;
    Highest = NumberOfEntriesInSwitchTable - 1;
    bFound = FALSE;

    while (!bFound && Highest - Lowest > 1)
    {
        CurrentCheckIndex = (Lowest + Highest) / 2;
        if (ValueToCheckInSwitchStatement == SwitchJumpTable[CurrentCheckIndex].Value)
        {
            *pJumpAddress = SwitchJumpTable[CurrentCheckIndex].Address;
            bFound = TRUE;
        }
        else if (ValueToCheckInSwitchStatement > SwitchJumpTable[CurrentCheckIndex].Value)
        {
            Lowest = CurrentCheckIndex;
        }
        else
        {
            Highest = CurrentCheckIndex;
        }
    }

    if (!bFound)
    {
        if (ValueToCheckInSwitchStatement == SwitchJumpTable[Highest].Value)
        {
            *pJumpAddress = SwitchJumpTable[Highest].Address;
        }
        else if (ValueToCheckInSwitchStatement == SwitchJumpTable[Lowest].Value)
        {
            *pJumpAddress = SwitchJumpTable[Lowest].Address;
        }
        else
        {
            *pJumpAddress = SwitchDefaultAddress;
        }
    }

    ReinitialiseSwitchStatementData();
}

void CScriptResourceManager::Initialise()
{
    int32 loop;

    for (loop = 0; loop < NUM_SCRIPT_RESOURCES; loop++)
    {
        ScriptResources[loop].ResourceIndex = -1;
        ScriptResources[loop].ResourceType = SCRIPT_RESOURCE_NONE;
        ScriptResources[loop].pUsedBy = NULL;
    }
}

void CScriptResourceManager::AddToResourceManager(int32 Index, uint32 Type, CRunningScript* pScriptUsingThisResource)
{
    int32 loop = 0, free_index = -1;

    while (loop < NUM_SCRIPT_RESOURCES)
    {
        if (ScriptResources[loop].ResourceIndex == Index && ScriptResources[loop].ResourceType == Type && ScriptResources[loop].pUsedBy == pScriptUsingThisResource)
        {
            return;
        }

        if (ScriptResources[loop].ResourceType == SCRIPT_RESOURCE_NONE)
        {
            free_index = loop;
        }
        loop++;
    }

    if (free_index != -1)
    {
        ScriptResources[free_index].ResourceIndex = Index;
        ScriptResources[free_index].ResourceType = Type;
        ScriptResources[free_index].pUsedBy = pScriptUsingThisResource;
    }
}

bool CScriptResourceManager::RemoveFromResourceManager(int32 Index, uint32 Type, CRunningScript* pScriptFreeingThisResource)
{
    uint32 loop;
    int32 found_index = -1;
    uint32 number_of_other_scripts_using_this_resource = 0;

    loop = 0;
    while (loop < NUM_SCRIPT_RESOURCES)
    {
        if (ScriptResources[loop].ResourceIndex == Index && ScriptResources[loop].ResourceType == Type)
        {
            if (ScriptResources[loop].pUsedBy == pScriptFreeingThisResource)
            {
                found_index = loop;
            }
            else
            {
                number_of_other_scripts_using_this_resource++;
            }
        }
        loop++;
    }

    if (found_index != -1)
    {
        ScriptResources[found_index].ResourceIndex = -1;
        ScriptResources[found_index].ResourceType = SCRIPT_RESOURCE_NONE;
        ScriptResources[found_index].pUsedBy = NULL;
    }

    if (number_of_other_scripts_using_this_resource <= 0)
    {
        return TRUE;
    }
    return FALSE;
}

void CTheScripts::InitialiseConnectLodObjects(uint16 ArrayIndex)
{
    ScriptConnectLodsObjects[ArrayIndex].Object1ID = -1;
    ScriptConnectLodsObjects[ArrayIndex].Object2ID = -1;
}

void CTheScripts::InitialiseAllConnectLodObjects()
{
    uint16 loop;

    for (loop = 0; loop < NUM_CONNECT_LODS_OBJECTS; loop++)
    {
        InitialiseConnectLodObjects(loop);
    }
}

void CTheScripts::AddToListOfConnectedLodObjects(CObject* pObject1, CObject* pObject2)
{
    int32 loop = 0;
    int32 free_index = -1;

    int32 Obj1Id = CPools::GetObjectPool().GetIndex(pObject1);
    int32 Obj2Id = CPools::GetObjectPool().GetIndex(pObject2);

    while (loop < NUM_CONNECT_LODS_OBJECTS)
    {
        if (ScriptConnectLodsObjects[loop].Object1ID == Obj1Id && ScriptConnectLodsObjects[loop].Object2ID == Obj2Id)
        {
            return;
        }
        if (ScriptConnectLodsObjects[loop].Object1ID == -1)
        {
            free_index = loop;
        }
        loop++;
    }

    if (free_index != -1)
    {
        ScriptConnectLodsObjects[free_index].Object1ID = Obj1Id;
        ScriptConnectLodsObjects[free_index].Object2ID = Obj2Id;
    }
}

void CTheScripts::ScriptConnectLodsFunction(int32 ObjectId1, int32 ObjectId2)
{
    CObject *pObj, *pSecondObj;

    pObj = CPools::GetObjectPool().GetAt(ObjectId1);
    pSecondObj = CPools::GetObjectPool().GetAt(ObjectId2);

    pObj->SetLod(pSecondObj);
    pSecondObj->AddLodChild();
    CWorld::Remove(pSecondObj);
    pSecondObj->SetupBigBuilding();
    CWorld::Add(pSecondObj);
}

int8 CRunningScript::ProcessCommands2100To2199(int32 CurrCommand)
{
    CPed* pPed;
    CVehicle *pVehicle, *pTrailer;
    CObject* pObj;
    float NewX, NewY, NewZ;
    float XComponent, YComponent, ZComponent;
    bool LatestCmpFlagResult;
    CVector TempVec, vCarUp, vecTarget;
    int32* pGlobalVar;
    CZone* pZone;
    float FloatDamage;
    uint8 MaxPossibleParametersForThisCommand = 0;
    uint32 loop;
    int32 JumpAddress;
    int32 ModelIndex;
    uint16 GlobalVarIndex;
    CVector TempCoors;
    char AnimName[24];
    CAnimBlendAssociation* pAnim;
    float temp_float;
    CTask* pTask;
    int32 ActualIndex;
    int32 FXSystemIndex;

    switch (CurrCommand)
    {
        case COMMAND_DO_CAMERA_BUMP:
            CollectParameters(2);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            TheCamera.Cams[TheCamera.ActiveCam].DoCamBump(NewX, NewY);
            return 0;
        case COMMAND_GET_CURRENT_DATE:
            ScriptParams[0] = CClock::ms_nGameClockDays;
            ScriptParams[1] = CClock::ms_nGameClockMonths;
            StoreParameters(2);
            return 0;
        case COMMAND_SET_OBJECT_ANIM_SPEED:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, AnimName);
            CollectParameters(1);
            if (pAnim)
            {
                pAnim->SetSpeed(*(float*)&ScriptParams[0]);
            }
            return 0;
        case COMMAND_IS_OBJECT_PLAYING_ANIM:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            LatestCmpFlagResult = FALSE;
            if (pObj->m_pRwObject && pObj->m_pRwObject->type == rw::Clump::ID && RpAnimBlendClumpIsInitialized((rw::Clump*)pObj->m_pRwObject))
            {
                if (RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, AnimName))
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_OBJECT_ANIM_PLAYING_FLAG:
            return 0;
        case COMMAND_GET_OBJECT_ANIM_CURRENT_TIME:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, AnimName);
            temp_float = 0.0f;
            if (pAnim)
            {
                temp_float = pAnim->GetCurrentTime();
                temp_float = temp_float / pAnim->GetTotalTime();
            }
            ScriptParams[0] = *(int32*)&temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_OBJECT_ANIM_CURRENT_TIME:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, AnimName);
            CollectParameters(1);
            if (pAnim)
            {
                pAnim->SetCurrentTime(*(float*)&ScriptParams[0] * pAnim->GetTotalTime());
            }
            return 0;
        case COMMAND_GET_OBJECT_ANIM_TOTAL_TIME:
            return 0;
        case COMMAND_SET_CHAR_VELOCITY:
            CollectParameters(4);
            CPools::GetPedPool()
                .GetAt(ScriptParams[0])
                ->SetMoveSpeed(*(float*)&ScriptParams[1] / TIMER_STEPS_PER_SECOND, *(float*)&ScriptParams[2] / TIMER_STEPS_PER_SECOND,
                               *(float*)&ScriptParams[3] / TIMER_STEPS_PER_SECOND);
            return 0;
        case COMMAND_GET_CHAR_VELOCITY:
        {
            CollectParameters(1);
            const CVector& TempVel = CPools::GetPedPool().GetAt(ScriptParams[0])->GetMoveSpeed();
            *(float*)&ScriptParams[0] = TempVel.x * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[1] = TempVel.y * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[2] = TempVel.z * TIMER_STEPS_PER_SECOND;
            StoreParameters(3);
        }
            return 0;
        case COMMAND_SET_CHAR_ROTATION:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            CWorld::Remove(pPed);
            pPed->SetOrientation(DEGTORAD(*(float*)&ScriptParams[1]), DEGTORAD(*(float*)&ScriptParams[2]), DEGTORAD(*(float*)&ScriptParams[3]));
            CWorld::Add(pPed);
            return 0;
        case COMMAND_GET_CAR_UPRIGHT_VALUE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            vCarUp = pVehicle->GetMatrix().GetUp();
            ScriptParams[0] = *(int32*)&vCarUp.z;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_VEHICLE_AREA_VISIBLE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetAreaCode(ScriptParams[1]);
            return 0;
        case COMMAND_SELECT_WEAPONS_FOR_VEHICLE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_SelectedWeapon = ScriptParams[1];
            return 0;
        case COMMAND_GET_CITY_PLAYER_IS_IN:
            CollectParameters(1);
            ScriptParams[0] = CTheZones::GetLevelPlayerIsIn();
            StoreParameters(1);
            return 0;
        case COMMAND_GET_NAME_OF_ZONE:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            TempVec = CVector(NewX, NewY, NewZ);
            pZone = CTheZones::FindSmallestZoneForPosition(&TempVec, TRUE);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            strncpy((char*)pGlobalVar, (char*)&pZone->TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            return 0;
        case COMMAND_IS_VAR_TEXT_LABEL_EMPTY:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            LatestCmpFlagResult = FALSE;
            if (strcmp((char*)pGlobalVar, "") == 0)
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_LVAR_TEXT_LABEL_EMPTY:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            LatestCmpFlagResult = FALSE;
            if (strcmp((char*)pGlobalVar, "") == 0)
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_VAR_TEXT_LABEL16_EMPTY:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            LatestCmpFlagResult = FALSE;
            if (strcmp((char*)pGlobalVar, "") == 0)
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_LVAR_TEXT_LABEL16_EMPTY:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            LatestCmpFlagResult = FALSE;
            if (strcmp((char*)pGlobalVar, "") == 0)
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SWITCH:
            return 0;
        case COMMAND_ENDSWITCH:
            return 0;
        case COMMAND_CASE:
            return 0;
        case COMMAND_DEFAULT:
            return 0;
        case COMMAND_BREAK:
            return 0;
        case COMMAND_ACTIVATE_INTERIOR_PEDS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_VEHICLE_CAN_BE_TARGETTED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nVehicleFlags.bVehicleCanBeTargetted = TRUE;
            }
            else
            {
                pVehicle->m_nVehicleFlags.bVehicleCanBeTargetted = FALSE;
            }
            return 0;
        case COMMAND_GET_GROUP_LEADER:
            return 0;
        case COMMAND_TASK_FOLLOW_FOOTSTEPS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DAMAGE_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            FloatDamage = (float)ScriptParams[1];
            if (ScriptParams[2])
            {
                if (FloatDamage <= pPed->m_nArmour)
                {
                    pPed->m_nArmour -= FloatDamage;
                    FloatDamage = 0.0f;
                }
                else
                {
                    FloatDamage -= pPed->m_nArmour;
                    pPed->m_nArmour = 0.0f;
                }
            }
            pPed->m_nHealth -= FloatDamage;
            if (pPed->m_nHealth <= 0.0f)
            {
                pPed->m_nHealth = 0.0f;
                pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false);
                CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
            return 0;
        case COMMAND_SET_CAR_CAN_BE_VISIBLY_DAMAGED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bCanBeVisiblyDamaged = TRUE;
            }
            else
            {
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bCanBeVisiblyDamaged = FALSE;
            }
            return 0;
        case COMMAND_SET_HELI_REACHED_TARGET_DISTANCE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_SOUND_LEVEL_AT_COORDS:
        {
            CollectParameters(4);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_ALLOWED_TO_DUCK:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->m_nPedFlags.bNotAllowedToDuck = FALSE;
            }
            else
            {
                pPed->m_nPedFlags.bNotAllowedToDuck = TRUE;
            }
            return 0;
        case COMMAND_SET_WATER_CONFIGURATION:
            return 0;
        case COMMAND_SET_HEADING_FOR_ATTACHED_PLAYER:
            CollectParameters(3);
            CTheScripts::fCameraHeadingWhenPlayerIsAttached = DEGTORAD(*(float*)&ScriptParams[1]);
            CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = DEGTORAD(*(float*)&ScriptParams[2]);
            return 0;
        case COMMAND_TASK_WALK_ALONGSIDE_CHAR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_EMERGENCY_SERVICES_CAR:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_TASK_KINDA_STAY_IN_SAME_PLACE:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];

            if (-1 != iPedID)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                CTaskSimpleSetKindaStayInSamePlace task(ScriptParams[1] != 0);
                task.ProcessPed(pPed);
            }
            else
            {
                pTask = new CTaskSimpleSetKindaStayInSamePlace(ScriptParams[1] != 0);
                GivePedScriptedTask(-1, pTask, CurrCommand);
            }
        }
            return 0;
        case COMMAND_TASK_USE_ATTRACTOR_ADVANCED:
            return 0;
        case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD_SHOOTING:
            return 0;
        case COMMAND_START_PLAYBACK_RECORDED_CAR_LOOPED:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_START_PLAYBACK_RECORDED_CAR_USING_AI_LOOPED:
            return 0;
        case COMMAND_SET_CHAR_AREA_VISIBLE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->SetAreaCode(ScriptParams[1]);
            // back outside: the ped no longer came in through an entry exit
            if (ScriptParams[1] == AREA_MAIN_MAP)
            {
                pPed->m_pLastEntryExit = NULL;
                if (pPed->IsPlayer())
                {
                    CEntryExitManager::ClearEntryExitStack();
                    CTimeCycle::StopExtraColour(false);
                }
            }
            return 0;
        case COMMAND_IS_ATTACHED_PLAYER_HEADING_ACHIEVED:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached == 0.0f)
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_MODEL_NAME_FOR_DEBUG_ONLY:
            return 0;
        case COMMAND_TASK_USE_NEARBY_ENTRY_EXIT:
            return 0;
        case COMMAND_ENABLE_ENTRY_EXIT_PLAYER_GROUP_WARPING:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CLOSEST_STEALABLE_OBJECT:
        {
            int16 NumOfEntities;
            CEntity* pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
            CEntity* pClosestObj;
            float ClosestDist;
            CVector ObjPos, DiffVector;
            float Radius;
            float ObjDistance;

            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            Radius = *(float*)&ScriptParams[3];
            pClosestObj = NULL;
            ClosestDist = (Radius * 2.0f);
            CWorld::FindObjectsInRange(CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, false, false, false, true, false);
            for (loop = 0; loop < (uint32)NumOfEntities; loop++)
            {
                pObj = (CObject*)pEntityArray[loop];
                if (pObj->GetIsTypeObject() && pObj->m_nObjectFlags.bIsStealable)
                {
                    ObjPos = pObj->GetPosition();
                    DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                    ObjDistance = DiffVector.Magnitude();
                    if (ObjDistance < ClosestDist)
                    {
                        pClosestObj = pObj;
                        ClosestDist = ObjDistance;
                    }
                }
            }
            if (pClosestObj)
            {
                ScriptParams[0] = CPools::GetObjectPool().GetIndex((CObject*)pClosestObj);
            }
            else
            {
                ScriptParams[0] = -1;
            }
            StoreParameters(1);
        }
            return 0;
        case COMMAND_IS_PROCEDURAL_INTERIOR_ACTIVE:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (g_interiorMan.IsGroupActive(ScriptParams[0]))
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CLEAR_THIS_VIEW_INTEGER_VARIABLE:
            GlobalVarIndex = GetIndexOfGlobalVariable();
            return 0;
        case COMMAND_CLEAR_THIS_VIEW_FLOAT_VARIABLE:
            GlobalVarIndex = GetIndexOfGlobalVariable();
            return 0;
        case COMMAND_CLEAR_ALL_VIEW_VARIABLES:
            return 0;
        case COMMAND_CLEAR_THIS_INTEGER_WATCHPOINT:
            GlobalVarIndex = GetIndexOfGlobalVariable();
            return 0;
        case COMMAND_CLEAR_THIS_FLOAT_WATCHPOINT:
            GlobalVarIndex = GetIndexOfGlobalVariable();
            return 0;
        case COMMAND_CLEAR_ALL_BREAKPOINTS:
            return 0;
        case COMMAND_CLEAR_ALL_WATCHPOINTS:
            return 0;
        case COMMAND_IS_THIS_MODEL_A_TRAIN:
            return 0;
        case COMMAND_GET_VEHICLE_CHAR_IS_STANDING_ON:
            return 0;
        case COMMAND_SWITCH_START:
        case COMMAND_SWITCH_CONTINUED:
            if (CurrCommand == COMMAND_SWITCH_START)
            {
                CollectParameters(4);
                CTheScripts::ValueToCheckInSwitchStatement = ScriptParams[0];
                CTheScripts::NumberOfEntriesStillToReadForSwitch = ScriptParams[1] * 2;
                if (ScriptParams[2])
                {
                    CTheScripts::SwitchDefaultExists = TRUE;
                }
                else
                {
                    CTheScripts::SwitchDefaultExists = FALSE;
                }
                CTheScripts::SwitchDefaultAddress = ScriptParams[3];
                MaxPossibleParametersForThisCommand = SWITCH_START_MAX_CASES * 2;
            }
            else if (CurrCommand == COMMAND_SWITCH_CONTINUED)
            {
                MaxPossibleParametersForThisCommand = SWITCH_CONTINUED_MAX_CASES * 2;
            }
            CollectParameters(MaxPossibleParametersForThisCommand);
            if (CTheScripts::NumberOfEntriesStillToReadForSwitch > MaxPossibleParametersForThisCommand)
            {
                for (loop = 0; loop < MaxPossibleParametersForThisCommand; loop += 2)
                {
                    CTheScripts::AddToSwitchJumpTable(ScriptParams[loop], ScriptParams[loop + 1]);
                }
                CTheScripts::NumberOfEntriesStillToReadForSwitch -= MaxPossibleParametersForThisCommand;
            }
            else
            {
                for (loop = 0; loop < CTheScripts::NumberOfEntriesStillToReadForSwitch; loop += 2)
                {
                    CTheScripts::AddToSwitchJumpTable(ScriptParams[loop], ScriptParams[loop + 1]);
                }
                CTheScripts::NumberOfEntriesStillToReadForSwitch = 0;
            }
            if (CTheScripts::NumberOfEntriesStillToReadForSwitch == 0)
            {
                CTheScripts::UseSwitchJumpTable(&JumpAddress);
                UpdatePC(JumpAddress);
            }
            return 0;
        case COMMAND_REMOVE_CAR_RECORDING:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_ZONE_POPULATION_RACE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_OBJECT_ONLY_DAMAGED_BY_PLAYER:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pObj->m_nPhysicalFlags.bOnlyDamagedByPlayer = TRUE;
            }
            else
            {
                pObj->m_nPhysicalFlags.bOnlyDamagedByPlayer = FALSE;
            }
            return 0;
        case COMMAND_CREATE_BIRDS:
            CollectParameters(8);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            XComponent = *(float*)&ScriptParams[3];
            YComponent = *(float*)&ScriptParams[4];
            ZComponent = *(float*)&ScriptParams[5];
            TempVec = CVector(NewX, NewY, NewZ);
            vecTarget = CVector(XComponent, YComponent, ZComponent);
            CBirds::CreateNumberOfBirds(TempVec, vecTarget, ScriptParams[6], ScriptParams[7], false);
            return 0;
        case COMMAND_GET_VEHICLE_DIRT_LEVEL:
            return 0;
        case COMMAND_SET_VEHICLE_DIRT_LEVEL:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetBodyDirtLevel(*(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_SET_GANG_WARS_ACTIVE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_GANG_WAR_GOING_ON:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GIVE_PLAYER_CLOTHES_OUTSIDE_SHOP:
        {
            CollectParameters(1);
            {
                char Label[SCRIPT_TEXT_LABEL16_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL16_LENGTH);
            }
            {
                char Label[SCRIPT_TEXT_LABEL16_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL16_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_LOADED_SHOP:
            CShopping::RemoveLoadedShop();
            return 0;
        case COMMAND_SET_GROUP_SEQUENCE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_DROPS_WEAPONS_WHEN_DEAD:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->m_nPedFlags.bDoesntDropWeaponsWhenDead = FALSE;
            }
            else
            {
                pPed->m_nPedFlags.bDoesntDropWeaponsWhenDead = TRUE;
            }
            return 0;
        case COMMAND_SET_CHAR_NEVER_LEAVES_GROUP:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->m_nPedFlags.bNeverLeavesGroup = TRUE;
            }
            else
            {
                pPed->m_nPedFlags.bNeverLeavesGroup = FALSE;
            }
            return 0;
        case COMMAND_DRAW_RECT_WITH_TITLE:
            return 0;
        case COMMAND_SET_PLAYER_FIRE_BUTTON:
            CollectParameters(2);
            if (ScriptParams[1])
            {
                CPad::GetPad(ScriptParams[0])->bDisablePlayerFireWeapon = FALSE;
            }
            else
            {
                CPad::GetPad(ScriptParams[0])->bDisablePlayerFireWeapon = TRUE;
            }
            return 0;
        case COMMAND_SET_ATTRACTOR_RADIUS:
            return 0;
        case COMMAND_ATTACH_FX_SYSTEM_TO_CHAR_BONE:
            CollectParameters(3);
            FXSystemIndex = ScriptParams[0];
            pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);
            if (ActualIndex >= 0)
            {
                if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
                {
                    CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->AttachToBone(pPed, ScriptParams[2]);
                }
            }
            return 0;
        case COMMAND_REGISTER_ATTRACTOR_SCRIPT_BRAIN_FOR_CODE_USE:
        {
            CollectParameters(1);
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CONST_INT:
            return 0;
        case COMMAND_CONST_FLOAT:
            return 0;
        case COMMAND_SET_HEADING_LIMIT_FOR_ATTACHED_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            temp_float = *(float*)&ScriptParams[2];
            pPed->m_nAttachLookDirn = ScriptParams[1];
            pPed->m_fAttachHeadingLimit = DEGTORAD(temp_float);
            return 0;
        case COMMAND_ADD_BLIP_FOR_DEAD_CHAR:
        {
            int32 BlipIndex;

            CollectParameters(1);
            BlipIndex = CRadar::GetActualBlipArrayIndex(CollectNextParameterWithoutIncreasingPC());
            BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_CHAR, ScriptParams[0], BLIP_COLOUR_GREEN, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_GET_DEAD_CHAR_COORDINATES:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = NULL;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                pVehicle = pPed->m_pMyVehicle;
            }
            if (pVehicle)
            {
                TempCoors = pVehicle->GetPosition();
            }
            else
            {
                pPed->GetBonePosition(TempCoors, BONETAG_PELVIS, false);
            }
            ScriptParams[0] = *(int32*)&TempCoors.x;
            ScriptParams[1] = *(int32*)&TempCoors.y;
            ScriptParams[2] = *(int32*)&TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_TASK_PLAY_ANIM_WITH_FLAGS:
            PlayAnimScriptCommand(CurrCommand);
            return 0;
        case COMMAND_SET_VEHICLE_AIR_RESISTANCE_MULTIPLIER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            temp_float = *(float*)&ScriptParams[1];
            if (pVehicle->pHandling)
            {
                if (pVehicle->pHandling->fDragCoeff > 0.01f)
                {
                    pVehicle->m_fAirResistance = pVehicle->pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
                }
                else
                {
                    pVehicle->m_fAirResistance = pVehicle->pHandling->fDragCoeff;
                }
                pVehicle->m_fAirResistance *= temp_float;
            }
            return 0;
        case COMMAND_SET_CAR_COORDINATES_NO_OFFSET:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetCoordsOfScriptCar(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], false, false);
            return 0;
        case COMMAND_SET_USES_COLLISION_OF_CLOSEST_OBJECT_OF_TYPE:
        {
            int16 NumOfEntities;
            CEntity* pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
            CEntity* pClosestObj;
            float ClosestDist;
            CVector ObjPos, DiffVector;
            float Radius;
            uint16 entity;
            float ObjDistance;

            CollectParameters(6);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
            {
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            }
            Radius = *(float*)&ScriptParams[3];
            pClosestObj = NULL;
            ClosestDist = Radius * 2.0f;
            ModelIndex = ScriptParams[4];
            if (ModelIndex < 0)
            {
                ModelIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
            }
            CWorld::FindObjectsOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, true, false, false, true,
                                             true);
            for (entity = 0; entity < NumOfEntities; entity++)
            {
                ObjPos = pEntityArray[entity]->GetPosition();
                DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                ObjDistance = DiffVector.Magnitude();
                if (ObjDistance < ClosestDist)
                {
                    pClosestObj = pEntityArray[entity];
                    ClosestDist = ObjDistance;
                }
            }
            if (pClosestObj)
            {
                if (ScriptParams[5])
                {
                    pClosestObj->m_nFlags.bUsesCollision = TRUE;
                }
                else
                {
                    pClosestObj->m_nFlags.bUsesCollision = FALSE;
                }
            }
        }
            return 0;
        case COMMAND_SET_TIME_ONE_DAY_FORWARD:
            CClock::OffsetClockByADay(TRUE);
            return 0;
        case COMMAND_SET_TIME_ONE_DAY_BACK:
            return 0;
        case COMMAND_SET_TIMER_BEEP_COUNTDOWN_TIME:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(1);
            OnscreenTimer.SetClockBeepCountdownSecs(VarIndex, ScriptParams[0]);
            return 0;
        }
        case COMMAND_TASK_SIT_IN_RESTAURANT:
            return 0;
        case COMMAND_GET_RANDOM_ATTRACTOR_ON_CLOSEST_OBJECT_OF_TYPE:
            return 0;
        case COMMAND_ATTACH_TRAILER_TO_CAB:
            CollectParameters(2);
            pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            if (pTrailer && pVehicle)
            {
                pTrailer->SetTowLink(pVehicle, true);
            }
            return 0;
        case COMMAND_ADD_INTERESTING_ENTITY_FOR_CHAR:
            return 0;
        case COMMAND_CLEAR_INTERESTING_ENTITIES_FOR_CHAR:
            return 0;
        case COMMAND_GET_CLOSEST_ATTRACTOR:
            return 0;
        case COMMAND_IS_VEHICLE_TOUCHING_OBJECT:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pVehicle)
            {
                if (pVehicle->GetHasCollidedWith(pObj))
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands2000To2099(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    float NewX, NewY, NewZ;
    CVector TempCoors, vecDiff, TempVec;
    CVector VelocityVector;
    float fRadius;
    float XComponent, YComponent, ZComponent;
    float MinX, MaxX, MinY, MaxY, MinZ, MaxZ;
    int32 ModelIndex;
    int32 ActualIndex;
    CObject *pObj, *pSecondObj;
    CPlayerInfo* pPlayer;
    char* pString;
    char TextLabel[10];
    char LongTextLabel[18];
    int32* pGlobalVar;
    int32* pLocalVar;
    float fraction, temp_float;
    int32 temp_int, fraction_int;
    char AnimName[24], AnimGroupName[16];
    CTask* pTask;
    CRGBA tempRGBA;

    switch (CurrCommand)
    {
        case COMMAND_GET_CURRENT_DAY_OF_WEEK:
            ScriptParams[0] = CClock::CurrentDay;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CURRENT_DAY_OF_WEEK:
            return 0;
        case COMMAND_ACTIVATE_INTERIORS:
            return 0;
        case COMMAND_REGISTER_SCRIPT_BRAIN_FOR_CODE_USE:
        {
            CollectParameters(1);
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REGISTER_OBJECT_SCRIPT_BRAIN_FOR_CODE_USE:
            return 0;
        case COMMAND_APPLY_FORCE_TO_CAR:
            CollectParameters(7);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempVec.x = *(float*)&ScriptParams[1];
            TempVec.y = *(float*)&ScriptParams[2];
            TempVec.z = *(float*)&ScriptParams[3];
            TempCoors.x = *(float*)&ScriptParams[4];
            TempCoors.y = *(float*)&ScriptParams[5];
            TempCoors.z = *(float*)&ScriptParams[6];
            TempCoors += Multiply3x3(pVehicle->GetMatrix(), pVehicle->m_vecCOM);
            vecDiff = TempVec;
            vecDiff.Normalise();
            fRadius = 1.0f /
                      (1.0f / pVehicle->m_fMass + CrossProduct(TempCoors - Multiply3x3(pVehicle->GetMatrix(), pVehicle->m_vecCOM), vecDiff).MagnitudeSqr() / pVehicle->m_fTurnMass);
            TempVec *= fRadius;
            pVehicle->ApplyForce(TempVec, TempCoors, true);
            return 0;
        case COMMAND_IS_INT_LVAR_EQUAL_TO_INT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pGlobalVar == *pLocalVar);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_EQUAL_TO_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            LatestCmpFlagResult = TRUE;
            if (*(float*)pGlobalVar != *(float*)pLocalVar)
            {
                LatestCmpFlagResult = FALSE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_TO_CAR_ROTATION_VELOCITY:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempVec = pVehicle->GetTurnSpeed();
            XComponent = *(float*)&ScriptParams[1];
            YComponent = *(float*)&ScriptParams[2];
            ZComponent = *(float*)&ScriptParams[3];
            XComponent /= TIMER_STEPS_PER_SECOND;
            YComponent /= TIMER_STEPS_PER_SECOND;
            ZComponent /= TIMER_STEPS_PER_SECOND;
            XComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
            YComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
            ZComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
            VelocityVector = CVector(XComponent, YComponent, ZComponent);
            VelocityVector = Multiply3x3(pVehicle->GetMatrix(), VelocityVector);
            TempVec.x += VelocityVector.x;
            TempVec.y += VelocityVector.y;
            TempVec.z += VelocityVector.z;
            if (pVehicle->m_nFlags.bIsStatic)
            {
                pVehicle->SetIsStatic(false);
                pVehicle->AddToMovingList();
            }
            pVehicle->SetTurnSpeed(TempVec);
            return 0;
        case COMMAND_SET_CAR_ROTATION_VELOCITY:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            XComponent = *(float*)&ScriptParams[1];
            YComponent = *(float*)&ScriptParams[2];
            ZComponent = *(float*)&ScriptParams[3];
            XComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            YComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            ZComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            VelocityVector = CVector(XComponent, YComponent, ZComponent);
            VelocityVector = Multiply3x3(pVehicle->GetMatrix(), VelocityVector);
            if (pVehicle->m_nFlags.bIsStatic)
            {
                pVehicle->SetIsStatic(false);
                pVehicle->AddToMovingList();
            }
            pVehicle->SetTurnSpeed(VelocityVector.x / TIMER_STEPS_PER_SECOND, VelocityVector.y / TIMER_STEPS_PER_SECOND, VelocityVector.z / TIMER_STEPS_PER_SECOND);
            return 0;
        case COMMAND_GET_CAR_ROTATION_VELOCITY:
            return 0;
        case COMMAND_SET_CHAR_SHOOT_RATE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nShootRate = ScriptParams[1];
            return 0;
        case COMMAND_IS_MODEL_IN_CDIMAGE:
            CollectParameters(1);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ModelIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
            }
            LatestCmpFlagResult = FALSE;
            if (CStreaming::IsObjectInCdImage(ModelIndex))
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_OIL_PUDDLES_IN_AREA:
            CollectParameters(4);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MaxX = *(float*)&ScriptParams[2];
            MaxY = *(float*)&ScriptParams[3];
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
            CShadows::RemoveOilInArea(MinX, MaxX, MinY, MaxY);
            return 0;
        case COMMAND_SET_BLIP_AS_FRIENDLY:
            CollectParameters(2);
            CRadar::SetBlipFriendly(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_TASK_SWIM_TO_COORD:
        {
            CollectParameters(4);
            const int iPedID = ScriptParams[0];
            const float x = *(float*)&ScriptParams[1];
            const float y = *(float*)&ScriptParams[2];
            const float z = *(float*)&ScriptParams[3];
            CVector vTarget(x, y, z);

            pPed = NULL;
            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
            }

            if (pPed && pPed->GetPedIntelligence()->GetTaskSwim())
            {
                pPed->GetPedIntelligence()->GetTaskSwim()->SetTargetPos(vTarget);
            }
            else
            {
                pTask = new CTaskSimpleSwim(&vTarget, NULL);
                GivePedScriptedTask(iPedID, pTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_TASK_GO_STRAIGHT_TO_COORD_WITHOUT_STOPPING:
            return 0;
        case COMMAND_GET_BEAT_INFO_FOR_CURRENT_TRACK:
            return 0;
        case COMMAND_GET_MODEL_DIMENSIONS:
        {
            CollectParameters(1);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ModelIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
            }
            CColModel& ColMod = CModelInfo::GetColModel(ModelIndex);
            TempVec = ColMod.GetBoundBox().m_vecMin;
            ScriptParams[0] = *(int32*)&TempVec.x;
            ScriptParams[1] = *(int32*)&TempVec.y;
            ScriptParams[2] = *(int32*)&TempVec.z;
            TempVec = ColMod.GetBoundBox().m_vecMax;
            ScriptParams[3] = *(int32*)&TempVec.x;
            ScriptParams[4] = *(int32*)&TempVec.y;
            ScriptParams[5] = *(int32*)&TempVec.z;
            StoreParameters(6);
            return 0;
        }
        case COMMAND_COPY_CHAR_DECISION_MAKER:
        {
            CollectParameters(1);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_COPY_GROUP_DECISION_MAKER:
        {
            CollectParameters(1);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_DRIVE_POINT_ROUTE_ADVANCED:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_RELATIONSHIP_SET:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_HAS_CHAR_SPOTTED_CAR:
            return 0;
        case COMMAND_SET_ROPE_HEIGHT_FOR_HELI:
            return 0;
        case COMMAND_GET_ROPE_HEIGHT_FOR_HELI:
            return 0;
        case COMMAND_IS_CAR_LOWRIDER:
            return 0;
        case COMMAND_IS_PERFORMANCE_CAR:
            return 0;
        case COMMAND_SET_CAR_ALWAYS_CREATE_SKIDS:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nVehicleFlags.bAlwaysSkidMarks = true;
            }
            else
            {
                pVehicle->m_nVehicleFlags.bAlwaysSkidMarks = false;
            }
            return 0;
        case COMMAND_GET_CITY_FROM_COORDS:
        {
            CollectParameters(3);
            const CVector tempVec(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1], *(float*)&ScriptParams[2]);
            ScriptParams[0] = CTheZones::GetLevelFromPosition(&tempVec);
            StoreParameters(1);
            return 0;
        }
        case COMMAND_HAS_OBJECT_OF_TYPE_BEEN_SMASHED:
        {
            int32 i;
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
            {
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            }
            TempCoors = CVector(NewX, NewY, NewZ);
            fRadius = *(float*)&ScriptParams[3];
            ModelIndex = ScriptParams[4];
            if (ModelIndex < 0)
            {
                ModelIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
            }
            LatestCmpFlagResult = FALSE;
            CObjectPool& ObjPool = CPools::GetObjectPool();
            CObject* pObject;
            i = ObjPool.GetSize();
            while ((i--) && !LatestCmpFlagResult)
            {
                pObject = ObjPool.GetSlot(i);
                if (pObject && pObject->m_nObjectFlags.bHasBeenShattered && (int32)pObject->GetModelIndex() == ModelIndex)
                {
                    vecDiff = TempCoors - pObject->GetPosition();
                    if (vecDiff.Magnitude() <= fRadius)
                    {
                        LatestCmpFlagResult = TRUE;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_IS_PLAYER_PERFORMING_WHEELIE:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (pPlayer->pPed->m_nPedFlags.bInVehicle)
            {
                if (pPlayer->pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
                {
                    if (pPlayer->nBikeRearWheelCounter > 0)
                    {
                        LatestCmpFlagResult = TRUE;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_PLAYER_PERFORMING_STOPPIE:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (pPlayer->pPed->m_nPedFlags.bInVehicle)
            {
                if (pPlayer->pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
                {
                    if (pPlayer->nBikeFrontWheelCounter > 0)
                    {
                        LatestCmpFlagResult = TRUE;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_CHECKPOINT_COORDS:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            TempCoors = CVector(NewX, NewY, NewZ);
            ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_CHECKPOINT);
            if (ActualIndex >= 0)
            {
                if (CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint)
                {
                    CCheckpoints::UpdatePos(CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint->m_nIdentifier, TempCoors);
                }
            }
            return 0;
        case COMMAND_SET_ONSCREEN_TIMER_DISPLAY:
            return 0;
        case COMMAND_CONTROL_CAR_HYDRAULICS:
            CollectParameters(5);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->m_nSpecialColModel < 0)
            {
                pVehicle->GetSpecialColModel();
            }
            if (pVehicle->m_nSpecialColModel > -1)
            {
                CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[0] = *(float*)&ScriptParams[1];
                CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[1] = *(float*)&ScriptParams[2];
                CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[2] = *(float*)&ScriptParams[3];
                CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[3] = *(float*)&ScriptParams[4];
            }
            return 0;
        case COMMAND_GET_GROUP_SIZE:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_OBJECT_COLLISION_DAMAGE_EFFECT:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                if (pObj->m_nStoredCollisionDamageEffect)
                {
                    pObj->m_nCollisionDamageEffect = pObj->m_nStoredCollisionDamageEffect;
                    pObj->m_nStoredCollisionDamageEffect = D_EFFECT_NONE;
                }
            }
            else
            {
                if (pObj->m_nCollisionDamageEffect)
                {
                    pObj->m_nStoredCollisionDamageEffect = pObj->m_nCollisionDamageEffect;
                    pObj->m_nCollisionDamageEffect = D_EFFECT_NONE;
                }
            }
            return 0;
        case COMMAND_SET_CAR_FOLLOW_CAR:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLAYER_ENTERED_QUARRY_CRANE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLAYER_ENTERED_LAS_VEGAS_CRANE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_ENTRY_EXIT:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            if (ScriptParams[0])
            {
                CEntryExitManager::SetEnabledByName(TextLabel, true);
            }
            else
            {
                CEntryExitManager::SetEnabledByName(TextLabel, false);
            }
            return 0;
        case COMMAND_DISPLAY_TEXT_WITH_FLOAT:
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            {
                float x = *(float*)&ScriptParams[0];
                float y = *(float*)&ScriptParams[1];
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = x;
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = y;
            }
            CollectParameters(2);
            temp_float = *(float*)&ScriptParams[0];
            temp_int = (int32)temp_float;
            fraction = temp_float - temp_int;
            fraction_int = (int32)(fraction * CMaths::Pow(10.0f, ScriptParams[1]));
            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = temp_int;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = fraction_int;
            if (CTheScripts::NumberOfIntroTextLinesThisFrame < NUM_INTRO_TEXT_LINES)
                CTheScripts::NumberOfIntroTextLinesThisFrame++;
            return 0;
        case COMMAND_DOES_GROUP_EXIST:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GIVE_MELEE_ATTACK_TO_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nExtraMeleeCombo != ScriptParams[1])
            {
                pPed->m_nExtraMeleeCombo = ScriptParams[1];
                pPed->m_nExtraMeleeComboFlags = 0;
            }
            switch (ScriptParams[2])
            {
                case 1:
                    pPed->m_nExtraMeleeComboFlags = 0;
                    break;
                case 2:
                    pPed->m_nExtraMeleeComboFlags |= 0x1;
                    break;
                case 3:
                    pPed->m_nExtraMeleeComboFlags |= 0x2;
                    break;
                case 4:
                    pPed->m_nExtraMeleeComboFlags |= 0x4;
                    break;
                case 5:
                    pPed->m_nExtraMeleeComboFlags |= 0x8;
                    break;
                case 6:
                    pPed->m_nExtraMeleeComboFlags |= 0xf;
                    break;
            }
            return 0;
        case COMMAND_SET_CAR_HYDRAULICS:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->AddVehicleUpgrade(MODEL_HYDRALICS);
            }
            else
            {
                pVehicle->RemoveVehicleUpgrade(MODEL_HYDRALICS);
            }
            return 0;
        case COMMAND_IS_2PLAYER_GAME_GOING_ON:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GET_CAMERA_FOV:
            *(float*)&ScriptParams[0] = TheCamera.Cams[TheCamera.ActiveCam].FOV;
            StoreParameters(1);
            return 0;
        case COMMAND_DOES_CAR_HAVE_HYDRAULICS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                if (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_TASK_CHAR_SLIDE_TO_COORD_AND_PLAY_ANIM:
        {
            CollectParameters(6);
            const int iPedID = ScriptParams[0];
            const float x = *(float*)&ScriptParams[1];
            const float y = *(float*)&ScriptParams[2];
            const float z = *(float*)&ScriptParams[3];
            const float heading = DEGTORAD(*(float*)&ScriptParams[4]);
            float speed = *(float*)&ScriptParams[5];
            if (speed < 0.0f)
            {
                speed = 0.1f;
            }
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
            CollectParameters(6);
            const float fBlendDelta = *(float*)&ScriptParams[0];
            const int iTime = ScriptParams[5];
            int32 flags = ABA_FLAG_ISPARTIAL;
            if (ScriptParams[1] || iTime > 0)
            {
                flags |= ABA_FLAG_ISLOOPED;
            }
            if (ScriptParams[2])
            {
                flags |= ABA_FLAG_CANEXTRACTVELOCITY;
            }
            if (ScriptParams[3])
            {
                flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
            }
            if (ScriptParams[4] == 0)
            {
                flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
            }
            bool bRunInSequence = false;
            if (CTaskSequences::ms_iActiveSequence >= 0)
            {
                bRunInSequence = true;
            }
            CVector v(x, y, z);

            pTask = new CTaskComplexSequence;
            ((CTaskComplexSequence*)pTask)
                ->AddTask(new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, v, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                                                 CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
            if (iTime > 0)
            {
                ((CTaskComplexSequence*)pTask)->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed, AnimName, AnimGroupName, flags, fBlendDelta, bRunInSequence, iTime));
            }
            else
            {
                ((CTaskComplexSequence*)pTask)->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed, AnimName, AnimGroupName, flags, fBlendDelta, bRunInSequence, -1));
            }
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_ALLOCATE_SCRIPT_TO_OBJECT:
            return 0;
        case COMMAND_GET_TOTAL_NUMBER_OF_PEDS_KILLED_BY_PLAYER:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_TWO_PLAYER_CAM_MODE_SAME_CAR_SHOOTING:
            return 0;
        case COMMAND_SET_TWO_PLAYER_CAM_MODE_SAME_CAR_NO_SHOOTING:
            return 0;
        case COMMAND_SET_TWO_PLAYER_CAM_MODE_NOT_BOTH_IN_CAR:
            return 0;
        case COMMAND_GET_LEVEL_DESIGN_COORDS_FOR_OBJECT:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempCoors = pObj->FindTriggerPointCoors(ScriptParams[1]);
            ScriptParams[0] = *(int32*)&TempCoors.x;
            ScriptParams[1] = *(int32*)&TempCoors.y;
            ScriptParams[2] = *(int32*)&TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_SAVE_TEXT_LABEL_TO_DEBUG_FILE:
            ReadTextLabelFromScript(LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH);
            return 0;
        case COMMAND_GET_CHAR_BREATH:
            return 0;
        case COMMAND_SET_CHAR_BREATH:
            return 0;
        case COMMAND_GET_CHAR_HIGHEST_PRIORITY_EVENT:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ARE_PATHS_LOADED_FOR_CAR:
            return 0;
        case COMMAND_GET_PARKING_NODE_IN_AREA:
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
            TempVec = ThePaths.FindParkingNodeInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ);
            ScriptParams[0] = *(int32*)&TempVec.x;
            ScriptParams[1] = *(int32*)&TempVec.y;
            ScriptParams[2] = *(int32*)&TempVec.z;
            StoreParameters(3);
            return 0;
        case COMMAND_GET_CAR_CHAR_IS_USING:
        {
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle)
                {
                    pVehicle = pPed->m_pMyVehicle;
                }
                else
                {
                    pVehicle = NULL;
                }
            }
            else
            {
                pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                if (pTask == NULL)
                {
                    pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                }
                if (pTask)
                {
                    pVehicle = ((CTaskComplexEnterCar*)pTask)->GetTargetVehicle();
                }
                else
                {
                    pVehicle = NULL;
                }
            }
            if (pVehicle)
            {
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pVehicle);
            }
            else
            {
                ScriptParams[0] = -1;
            }
            StoreParameters(1);
        }
            return 0;
        case COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE:
            PlayAnimScriptCommand(CurrCommand);
            return 0;
        case COMMAND_FORCE_NEXT_DIE_ANIM:
            return 0;
        case COMMAND_ADD_STUNT_JUMP:
        {
            CollectParameters(16);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_OBJECT_COORDINATES_AND_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
            {
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            }
            pObj->SetMoveSpeed((CVector(NewX, NewY, NewZ) - pObj->GetPosition()) / CTimer::GetTimeStep());
            if (pObj->m_vecMoveSpeed.x < -1.0f)
            {
                pObj->m_vecMoveSpeed.x = -1.0f;
            }
            if (pObj->m_vecMoveSpeed.x > 1.0f)
            {
                pObj->m_vecMoveSpeed.x = 1.0f;
            }
            if (pObj->m_vecMoveSpeed.y < -1.0f)
            {
                pObj->m_vecMoveSpeed.y = -1.0f;
            }
            if (pObj->m_vecMoveSpeed.y > 1.0f)
            {
                pObj->m_vecMoveSpeed.y = 1.0f;
            }
            if (pObj->m_vecMoveSpeed.z < -1.0f)
            {
                pObj->m_vecMoveSpeed.z = -1.0f;
            }
            if (pObj->m_vecMoveSpeed.z > 1.0f)
            {
                pObj->m_vecMoveSpeed.z = 1.0f;
            }
            MarkSurroundingEntitiesForCollisionWithTrain(CVector(NewX, NewY, NewZ), 25.0f, pObj, false);
            pObj->Teleport(CVector(NewX, NewY, NewZ), false);
            CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObj);
            return 0;
        case COMMAND_SET_CHAR_KINDA_STAY_IN_SAME_PLACE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->SetKindaStayInSamePlaceFlag(true);
            }
            else
            {
                pPed->SetKindaStayInSamePlaceFlag(false);
            }
            return 0;
        case COMMAND_TASK_FOLLOW_PATROL_ROUTE:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_IN_AIR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bIsInTheAir)
            {
                LatestCmpFlagResult = TRUE;
            }
            else if (!pPed->m_nPedFlags.bIsStanding && (pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike))
            {
                if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() && pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CHAR_HEIGHT_ABOVE_GROUND:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            TempCoors = pPed->GetPosition();
            temp_float = CWorld::FindGroundZFor3DCoord(TempCoors.x, TempCoors.y, TempCoors.z, NULL, NULL);
            temp_float = TempCoors.z - temp_float;
            *(float*)&ScriptParams[0] = temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_WEAPON_SKILL:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nWeaponSkill = ScriptParams[1];
            return 0;
        case COMMAND_ARE_PATHS_LOADED_IN_AREA:
            return 0;
        case COMMAND_SET_TEXT_EDGE:
            CollectParameters(5);
            tempRGBA = CRGBA(ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4]);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadowColour = tempRGBA;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextEdge = ScriptParams[0];
            return 0;
        case COMMAND_SET_CAR_ENGINE_BROKEN:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nVehicleFlags.bEngineBroken = TRUE;
                pVehicle->m_nVehicleFlags.bEngineOn = FALSE;
            }
            else
            {
                pVehicle->m_nVehicleFlags.bEngineBroken = FALSE;
            }
            return 0;
        case COMMAND_IS_THIS_MODEL_A_BOAT:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CModelInfo::IsVehicleOfType(ScriptParams[0], VEHICLE_TYPE_BOAT))
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_THIS_MODEL_A_PLANE:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CModelInfo::IsVehicleOfType(ScriptParams[0], VEHICLE_TYPE_PLANE))
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_THIS_MODEL_A_HELI:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CModelInfo::IsVehicleOfType(ScriptParams[0], VEHICLE_TYPE_HELI))
            {
                LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_3D_COORD_IN_ZONE:
            return 0;
        case COMMAND_SET_FIRST_PERSON_IN_CAR_CAMERA_MODE:
            CollectParameters(1);
            if (ScriptParams[0])
            {
                TheCamera.m_bDisableFirstPersonInCar = FALSE;
            }
            else
            {
                TheCamera.m_bDisableFirstPersonInCar = TRUE;
                TheCamera.m_nCarZoom = ZOOM_TWO;
            }
            return 0;
        case COMMAND_TASK_GREET_PARTNER:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CLOSEST_PICKUP_COORDS_TO_COORD:
            return 0;
        case COMMAND_SET_HELI_BLADES_FULL_SPEED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            {
                // a heli keeps its rotor speed in m_aWheelAngularVelocity[1]
                ((CHeli*)pVehicle)->m_aWheelAngularVelocity[1] = 0.22f;
            }
            else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                ((CPlane*)pVehicle)->m_fEngineSpeed = 0.18f;
            }
            return 0;
        case COMMAND_DISPLAY_HUD:
            CollectParameters(1);
            CTheScripts::bDisplayHud = (ScriptParams[0] != 0);
            return 0;
        case COMMAND_CONNECT_LODS:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pSecondObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            CTheScripts::ScriptConnectLodsFunction(ScriptParams[0], ScriptParams[1]);
            CTheScripts::AddToListOfConnectedLodObjects(pObj, pSecondObj);
            return 0;
        case COMMAND_SET_MAX_FIRE_GENERATIONS:
            CollectParameters(1);
            gFireManager.m_nMaxGenerationsAllowed = ScriptParams[0];
            return 0;
        case COMMAND_TASK_DIE_NAMED_ANIM:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
            CollectParameters(2);
            const float fBlendDelta = *(float*)&ScriptParams[0];
            int32 flags = ABA_FLAG_ISPARTIAL;
            if (ScriptParams[1])
            {
                flags |= ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY;
            }
            pTask = new CTaskSimpleDie(AnimName, AnimGroupName, flags, fBlendDelta, 1.0f);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLAYER_DUCK_BUTTON:
            CollectParameters(2);
            if (ScriptParams[1])
            {
                CPad::GetPad(ScriptParams[0])->bDisablePlayerDuck = FALSE;
            }
            else
            {
                CPad::GetPad(ScriptParams[0])->bDisablePlayerDuck = TRUE;
            }
            return 0;
        case COMMAND_SET_POOL_TABLE_COORDS:
            CollectParameters(6);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MinZ = *(float*)&ScriptParams[2];
            MaxX = *(float*)&ScriptParams[3];
            MaxY = *(float*)&ScriptParams[4];
            MaxZ = *(float*)&ScriptParams[5];
            CWorld::SnookerTableMax = CVector(MaxX, MaxY, MaxZ);
            CWorld::SnookerTableMin = CVector(MinX, MinY, MinZ);
            return 0;
        case COMMAND_IS_AUDIO_BUILD:
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_CLEAR_QUEUED_DIALOGUE:
            return 0;
        case COMMAND_HAS_OBJECT_BEEN_PHOTOGRAPHED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
    }
    return -1;
}
