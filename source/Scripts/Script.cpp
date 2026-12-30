#include "Script.h"

#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Entities/AEScriptAudioEntity.h"
#include "../Collision/ColStore.h"
#include "../Core/General.h"
#include "../Core/Log.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskManager.h"
#include "../Peds/Tasks/TaskPlayer.h"
#include "../Plugins/PluginManager.h"
#include "../Renderer/Font.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite2d.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../World/2dEffect.h"
#include "../World/Buildings/IplStore.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Garages.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/PostEffects.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "CustomScript.h"
#include "ScriptConsole.h"

#include <stdio.h>
#include <string.h>

CRunningScript CTheScripts::ScriptsArray[NUM_SCRIPTS];
CRunningScript* CTheScripts::pActiveScripts;
CRunningScript* CTheScripts::pIdleScripts;
uint8 CTheScripts::ScriptSpace[SIZE_SCRIPT_SPACE];
int32 CTheScripts::LocalVariablesForCurrentMission[NUM_MISSION_LOCAL_VARIABLES];
CMissionCleanup CTheScripts::MissionCleanUp;
CUpsideDownCarCheck CTheScripts::UpsideDownCars;
CStuckCarCheck CTheScripts::StuckCars;
CScriptResourceManager CTheScripts::ScriptResourceManager;
uint32 CTheScripts::OnAMissionFlag;
UsedObjects CTheScripts::UsedObjectArray[NUM_USED_OBJECTS];
script_sphere_struct CTheScripts::ScriptSphereArray[NUM_SCRIPT_SPHERES];
intro_text_line CTheScripts::IntroTextLines[NUM_INTRO_TEXT_LINES + 1];
uint16 CTheScripts::NumberOfIntroTextLinesThisFrame;
uint8 CTheScripts::UseTextCommands;
bool CTheScripts::bUseMessageFormatting;
uint16 CTheScripts::MessageCentre;
uint16 CTheScripts::MessageWidth;
intro_script_rectangle CTheScripts::IntroRectangles[NUM_INTRO_RECTANGLES + 1];
uint16 CTheScripts::NumberOfIntroRectanglesThisFrame;
CSprite2d CTheScripts::ScriptSprites[NUM_SCRIPT_SPRITES];
building_swap_struct CTheScripts::BuildingSwapArray[NUM_BUILDING_SWAPS];
invisibility_setting_struct CTheScripts::InvisibilitySettingArray[NUM_INVISIBILITY_SETTINGS];
anim_group_attached_to_char CTheScripts::ScriptAttachedAnimGroups[NUM_ATTACHED_ANIM_GROUPS];
connect_lods_objects CTheScripts::ScriptConnectLodsObjects[NUM_CONNECT_LODS_OBJECTS];
bool CTheScripts::StoreVehicleWasRandom;
int32 CTheScripts::StoreVehicleIndex;
uint8 CTheScripts::FailCurrentMission;
bool CTheScripts::bMiniGameInProgress;
bool CTheScripts::bDisplayNonMiniGameHelpMessages;
uint8 CTheScripts::RadarZoomValue;
bool CTheScripts::RadarShowBlipOnAllLevels;
bool CTheScripts::HideAllFrontEndMapBlips;
bool CTheScripts::bDisplayHud;
float CTheScripts::fCameraHeadingWhenPlayerIsAttached;
float CTheScripts::fCameraHeadingStepWhenPlayerIsAttached;
bool CTheScripts::bEnableCraneRaise;
bool CTheScripts::bEnableCraneLower;
bool CTheScripts::bEnableCraneRelease;
EScriptCrossHair CTheScripts::bDrawCrossHair;
int32 CTheScripts::ForceRandomCarModel;
bool CTheScripts::bAddNextMessageToPreviousBriefs;
bool CTheScripts::bScriptHasFadedOut;
bool CTheScripts::bDrawOddJobTitleBeforeFade;
bool CTheScripts::bDrawSubtitlesBeforeFade;
int16 CTheScripts::CardStack[NUM_CARDS_IN_STACK];
int16 CTheScripts::CardStackPosition;
script_effect_struct CTheScripts::ScriptEffectSystemArray[NUM_SCRIPT_EFFECT_SYSTEMS];
script_searchlight_struct CTheScripts::ScriptSearchLightArray[NUM_SCRIPT_SEARCHLIGHTS];
uint16 CTheScripts::NumberOfScriptSearchLights;
script_checkpoint_struct CTheScripts::ScriptCheckpointArray[NUM_SCRIPT_CHECKPOINTS];
uint16 CTheScripts::NumberOfScriptCheckpoints;
script_unique_thing_struct CTheScripts::ScriptSequenceTaskArray[NUM_SCRIPT_SEQUENCE_TASKS];
uint16 CTheScripts::NumberOfEntriesStillToReadForSwitch;
int32 CTheScripts::ValueToCheckInSwitchStatement;
bool CTheScripts::SwitchDefaultExists;
int32 CTheScripts::SwitchDefaultAddress;
uint16 CTheScripts::NumberOfEntriesInSwitchTable;
jump_table_entry CTheScripts::SwitchJumpTable[NUM_SWITCH_JUMP_TABLE_ENTRIES];

int32 ScriptParams[NUM_SCRIPT_PARAMS];

void CMissionCleanup::Process()
{
    uint16 loop;
    cleanup_entity_struct* Curr;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObject;
    CPlayerInfo* pPlayer;
    int32 ActualIndex;

    DoFadeScrewUpCheck();

    CGarages::NoResprays = false;
    CCullZones::bMilitaryZonesDisabled = false;

    TheCamera.SetWideScreenOff();
    TheCamera.m_bDisableFirstPersonInCar = false;
    TheCamera.InitialiseScriptableComponents();
    TheCamera.ResetDuckingSystem(NULL);
    gCurDistForCam = 1.0f;
    gAllowScriptedFixedCameraCollision = false;

    CTheScripts::bDrawCrossHair = SCRIPT_CROSSHAIR_OFF;

    CEntryExitManager::DisableAllEntryExits(false);

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        CTimeCycle::StopExtraColour(false);
    }

    for (loop = 0; loop < NUM_MISSION_AUDIO_SLOTS; loop++)
        AudioEngine.ClearMissionAudio(loop);

    gFireManager.m_nMaxGenerationsAllowed = 99999;

    CTheScripts::ForceRandomCarModel = -1;

    CHud::m_ItemToFlash = -1;
    CHud::bScriptDontDisplayRadar = false;
    CHud::bScriptDontDisplayAreaName = false;

    FrontEndMenuManager.bPauseWhenInWidescreen = false;

    CTheScripts::RadarZoomValue = 0;
    CTheScripts::RadarShowBlipOnAllLevels = false;
    CTheScripts::HideAllFrontEndMapBlips = false;

    CTheScripts::bDisplayHud = true;
    CTheScripts::fCameraHeadingWhenPlayerIsAttached = 0.0f;
    CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;

    CTheScripts::bEnableCraneRaise = true;
    CTheScripts::bEnableCraneLower = true;
    CTheScripts::bEnableCraneRelease = true;

    CTheScripts::bUseMessageFormatting = false;
    CTheScripts::MessageCentre = 0;
    CTheScripts::MessageWidth = 0;

    CTheScripts::bDrawOddJobTitleBeforeFade = true;
    CTheScripts::bDrawSubtitlesBeforeFade = true;

    pPlayer = &CWorld::Players[0];

    pPlayer->pPed->FireDamageMultiplier = 1.0f;

    pPlayer->PlayerPedData.m_bFadeDrunkenness = true;

    CPad::GetPad(0)->SetDrunkInputDelay(0);
    CPad::GetPad(0)->bApplyBrakes = false;
    CPad::GetPad(0)->bDisablePlayerEnterCar = false;
    CPad::GetPad(0)->bDisablePlayerDuck = false;
    CPad::GetPad(0)->bDisablePlayerFireWeapon = false;
    CPad::GetPad(0)->bDisablePlayerFireWeaponWithL1 = false;
    CPad::GetPad(0)->bDisablePlayerCycleWeapon = false;
    CPad::GetPad(0)->bDisablePlayerJump = false;
    pPlayer->bCanDoDriveBy = true;

    CTask* pTaskPrimary = pPlayer->pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
    if (pTaskPrimary && pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
    {
        CTaskComplexUseMobilePhone* pTaskPhone = (CTaskComplexUseMobilePhone*)pTaskPrimary;
        pTaskPhone->Stop(CWorld::Players[0].pPed);
    }

    gFireManager.ClearAllScriptFireFlags();

    CTheScripts::StoreVehicleIndex = -1;
    CTheScripts::StoreVehicleWasRandom = true;

    CTheScripts::UpsideDownCars.Init();
    CTheScripts::StuckCars.Init();

    CVehicle::ms_forceVehicleLightsOff = false;

    if (!CTheScripts::bMiniGameInProgress)
    {
        TheCamera.Restore();

        CWorld::Players[0].MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);
    }

    Curr = cleanup_entities;
    for (loop = 0; loop < NUM_MISSION_CLEANUP_ENTITIES; loop++)
    {
        if (Curr->Type != CLEANUP_UNUSED)
        {
            switch (Curr->Type)
            {
                case CLEANUP_CAR:
                    pVehicle = CPools::GetVehiclePool().GetAt(Curr->Id);
                    if (pVehicle)
                    {
                        CTheScripts::CleanUpThisVehicle(pVehicle);
                    }
                    break;
                case CLEANUP_CHAR:
                    pPed = CPools::GetPedPool().GetAt(Curr->Id);
                    if (pPed)
                    {
                        CTheScripts::CleanUpThisPed(pPed);
                    }
                    break;
                case CLEANUP_OBJECT:
                    pObject = CPools::GetObjectPool().GetAt(Curr->Id);
                    if (pObject)
                    {
                        CObject::CleanUpThisObject(pObject);
                    }
                    break;
                case CLEANUP_EFFECT_SYSTEM:
                    ActualIndex = CTheScripts::GetActualScriptThingIndex(Curr->Id, SCRIPT_THING_EFFECT_SYSTEM);
                    if (ActualIndex >= 0)
                    {
                        if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
                        {
                            CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->Kill();
                            CTheScripts::RemoveScriptEffectSystem(Curr->Id);
                        }
                    }
                    break;
                case CLEANUP_SEARCHLIGHT:
                    ActualIndex = CTheScripts::GetActualScriptThingIndex(Curr->Id, SCRIPT_THING_SEARCHLIGHT);
                    if (ActualIndex >= 0)
                    {
                        CTheScripts::RemoveScriptSearchLight(Curr->Id);
                    }
                    break;
                case CLEANUP_CHECKPOINT:
                    ActualIndex = CTheScripts::GetActualScriptThingIndex(Curr->Id, SCRIPT_THING_CHECKPOINT);
                    if (ActualIndex >= 0)
                    {
                        CTheScripts::RemoveScriptCheckpoint(Curr->Id);
                    }
                    break;
                case CLEANUP_TEXTURE_DICTIONARY:
                    CTheScripts::RemoveScriptTextureDictionary();
                    break;
                case CLEANUP_SEQUENCE_TASK:
                    ActualIndex = CTheScripts::GetActualScriptThingIndex(Curr->Id, SCRIPT_THING_SEQUENCE_TASK);
                    if (ActualIndex >= 0)
                    {
                        CTaskSequences::ms_taskSequence[ActualIndex].SetCanBeEmptied(true);
                        CTaskSequences::ms_bIsOpened[ActualIndex] = false;
                        CTheScripts::ScriptSequenceTaskArray[ActualIndex].bUsed = false;
                    }
                    break;
            }
            RemoveEntityFromList(Curr->Id, Curr->Type);
        }
        Curr++;
    }
}

void CMissionCleanup::Init()
{
    uint16 loop;

    Count = 0;

    for (loop = 0; loop < NUM_MISSION_CLEANUP_ENTITIES; loop++)
    {
        cleanup_entities[loop].Type = CLEANUP_UNUSED;
        cleanup_entities[loop].Id = 0;
    }
}

cleanup_entity_struct* CMissionCleanup::FindFree()
{
    uint16 Index = 0;
    cleanup_entity_struct* Curr = cleanup_entities;

    while (Index < NUM_MISSION_CLEANUP_ENTITIES)
    {
        if (Curr->Type == CLEANUP_UNUSED)
        {
            return Curr;
        }
        Curr++;
        Index++;
    }

    return NULL;
}

void CMissionCleanup::AddEntityToList(int32 Id, uint8 Type)
{
    cleanup_entity_struct* Curr = FindFree();

    if (Curr)
    {
        Curr->Id = Id;
        Curr->Type = Type;
        Count++;
    }
}

void CUpsideDownCarCheck::Init()
{
    uint16 loop;

    for (loop = 0; loop < NUM_UPSIDEDOWN_CARS; loop++)
    {
        Cars[loop].CarID = -1;
        Cars[loop].UpsideDownTimer = 0;
    }
}

bool CUpsideDownCarCheck::AreAnyCarsUpsideDown()
{
    uint16 loop;

    for (loop = 0; loop < NUM_UPSIDEDOWN_CARS; loop++)
    {
        if (Cars[loop].CarID >= 0)
        {
            if (Cars[loop].UpsideDownTimer > UPSIDEDOWN_CAR_TIME)
                return true;
        }
    }
    return false;
}

void CUpsideDownCarCheck::AddCarToCheck(int32 NewCarID)
{
    uint16 loop = 0;

    while (loop < NUM_UPSIDEDOWN_CARS && Cars[loop].CarID >= 0)
        loop++;

    if (loop < NUM_UPSIDEDOWN_CARS)
    {
        Cars[loop].CarID = NewCarID;
        Cars[loop].UpsideDownTimer = 0;
    }
}

void CUpsideDownCarCheck::RemoveCarFromCheck(int32 RemoveCarID)
{
    uint16 loop;

    for (loop = 0; loop < NUM_UPSIDEDOWN_CARS; loop++)
    {
        if (Cars[loop].CarID == RemoveCarID)
        {
            Cars[loop].CarID = -1;
            Cars[loop].UpsideDownTimer = 0;
        }
    }
}

bool CUpsideDownCarCheck::HasCarBeenUpsideDownForAWhile(int32 CheckCarID)
{
    uint16 loop;

    for (loop = 0; loop < NUM_UPSIDEDOWN_CARS; loop++)
    {
        if (Cars[loop].CarID == CheckCarID)
        {
            if (Cars[loop].UpsideDownTimer > UPSIDEDOWN_CAR_TIME)
                return true;
            return false;
        }
    }
    return false;
}

void CStuckCarCheck::ResetArrayElement(uint16 Index)
{
    Cars[Index].CarID = -1;
    Cars[Index].LastPos = CVector(STUCK_CAR_NO_LAST_POS, STUCK_CAR_NO_LAST_POS, STUCK_CAR_NO_LAST_POS);
    Cars[Index].LastChecked = -1;
    Cars[Index].StuckRadius = 0.0f;
    Cars[Index].CheckTime = 0;
    Cars[Index].bStuck = false;
    Cars[Index].bWarpCar = false;
    Cars[Index].bWarpIfStuckFlag = false;
    Cars[Index].bWarpIfUpsideDownFlag = false;
    Cars[Index].bWarpIfInWaterFlag = false;
    Cars[Index].NumberOfNodesToCheck = 0;
}

void CStuckCarCheck::Init()
{
    uint16 loop;

    for (loop = 0; loop < NUM_STUCK_CARS; loop++)
        ResetArrayElement(loop);
}

void CStuckCarCheck::RemoveCarFromCheck(int32 RemoveCarID)
{
    uint16 loop;

    for (loop = 0; loop < NUM_STUCK_CARS; loop++)
    {
        if (Cars[loop].CarID == RemoveCarID)
            ResetArrayElement(loop);
    }
}

bool CStuckCarCheck::HasCarBeenStuckForAWhile(int32 CheckCarID)
{
    uint16 loop;

    for (loop = 0; loop < NUM_STUCK_CARS; loop++)
    {
        if (Cars[loop].CarID == CheckCarID)
        {
            if (Cars[loop].bStuck)
                return true;
            return false;
        }
    }
    return false;
}

bool CStuckCarCheck::IsCarInStuckCarArray(int32 CheckCarID)
{
    uint16 loop;

    for (loop = 0; loop < NUM_STUCK_CARS; loop++)
    {
        if (Cars[loop].CarID == CheckCarID)
            return true;
    }
    return false;
}

int32* CRunningScript::GetPointerToLocalVariable(uint32 VarIndex)
{
    if (ThisMustBeTheOnlyMissionRunning)
    {
        return &CTheScripts::LocalVariablesForCurrentMission[VarIndex];
    }
    else
    {
        return &Locals[VarIndex];
    }
}

int32* CRunningScript::GetPointerToLocalArrayElement(uint32 BaseAddress, uint16 ElementNumber, uint8 SizeOfEachElement)
{
    uint32 VarIndex;

    VarIndex = BaseAddress + ElementNumber * SizeOfEachElement;

    if (ThisMustBeTheOnlyMissionRunning)
    {
        return &CTheScripts::LocalVariablesForCurrentMission[VarIndex];
    }
    else
    {
        return &Locals[VarIndex];
    }
}

void CRunningScript::ReadArrayInformation(int32 bUpdatePC, uint16* pReturnArrayBaseAddress, int32* pReturnArrayIndex)
{
    uint8* TempPCPointer = PCPointer;
    uint16 VarIndex;
    uint16 ArrayInfo;
    int32 ArrayIndex;
    int32* pLocalVariable;

    *pReturnArrayBaseAddress = CTheScripts::ReadUInt16FromScript(TempPCPointer);
    VarIndex = CTheScripts::ReadUInt16FromScript(TempPCPointer);
    ArrayInfo = CTheScripts::ReadUInt16FromScript(TempPCPointer);
    if (ArrayInfo & ARRAY_INDEX_IS_GLOBAL)
    {
        ArrayIndex = *(int32*)&CTheScripts::ScriptSpace[VarIndex];
    }
    else
    {
        pLocalVariable = GetPointerToLocalVariable(VarIndex);
        ArrayIndex = *pLocalVariable;
    }
    *pReturnArrayIndex = ArrayIndex;

    if (bUpdatePC)
    {
        PCPointer = TempPCPointer;
    }
}

void CRunningScript::ReadTextLabelFromScript(char* pStringToFill, uint8 MaxStringLength)
{
    int8 ArgType;
    uint16 VarIndex;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int16 LengthOfString;
    uint8 CharLoop;
    int32* pLocalVariable;

    ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    switch (ArgType)
    {
        case ARGLIST_TEXT_LABEL:
            for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
            {
                pStringToFill[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
            }
            break;
        case ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[VarIndex], SCRIPT_TEXT_LABEL_LENGTH);
            break;
        case ARGLIST_LOCAL_TEXT_LABEL_VARIABLE:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            strncpy(pStringToFill, (char*)GetPointerToLocalVariable(VarIndex), SCRIPT_TEXT_LABEL_LENGTH);
            break;
        case ARGLIST_GLOBAL_TEXT_LABEL_ARRAY:
        case ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY:
            ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
            if (ArgType == ARGLIST_GLOBAL_TEXT_LABEL_ARRAY)
            {
                strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[ArrayBaseAddress + SCRIPT_TEXT_LABEL_LENGTH * ArrayIndex], SCRIPT_TEXT_LABEL_LENGTH);
            }
            else
            {
                if (MaxStringLength < SCRIPT_TEXT_LABEL16_LENGTH)
                {
                    strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[ArrayBaseAddress + SCRIPT_TEXT_LABEL16_LENGTH * ArrayIndex], MaxStringLength);
                }
                else
                {
                    strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[ArrayBaseAddress + SCRIPT_TEXT_LABEL16_LENGTH * ArrayIndex], SCRIPT_TEXT_LABEL16_LENGTH);
                }
            }
            break;
        case ARGLIST_LOCAL_TEXT_LABEL_ARRAY:
        case ARGLIST_LOCAL_TEXT_LABEL16_ARRAY:
            ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
            if (ArgType == ARGLIST_LOCAL_TEXT_LABEL_ARRAY)
            {
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 2);
                strncpy(pStringToFill, (char*)pLocalVariable, SCRIPT_TEXT_LABEL_LENGTH);
            }
            else
            {
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 4);
                if (MaxStringLength < SCRIPT_TEXT_LABEL16_LENGTH)
                {
                    strncpy(pStringToFill, (char*)pLocalVariable, MaxStringLength);
                }
                else
                {
                    strncpy(pStringToFill, (char*)pLocalVariable, SCRIPT_TEXT_LABEL16_LENGTH);
                }
            }
            break;
        case ARGLIST_LONG_TEXT_LABEL:
            LengthOfString = CTheScripts::ReadInt8FromScript(PCPointer);
            for (CharLoop = 0; CharLoop < LengthOfString; CharLoop++)
            {
                int8 character = CTheScripts::ReadInt8FromScript(PCPointer);
                if (CharLoop < MaxStringLength)
                    pStringToFill[CharLoop] = character;
            }
            for (CharLoop = LengthOfString < MaxStringLength ? LengthOfString : MaxStringLength; CharLoop < MaxStringLength; CharLoop++)
            {
                pStringToFill[CharLoop] = 0;
            }
            break;
        case ARGLIST_TEXT_LABEL16:
            if (MaxStringLength < SCRIPT_TEXT_LABEL16_LENGTH)
            {
                for (CharLoop = 0; CharLoop < MaxStringLength; CharLoop++)
                {
                    pStringToFill[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
                }
                for (; CharLoop < SCRIPT_TEXT_LABEL16_LENGTH; CharLoop++)
                {
                    PCPointer++;
                }
            }
            else
            {
                for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL16_LENGTH; CharLoop++)
                {
                    pStringToFill[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
                }
            }
            break;
        case ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            if (MaxStringLength < SCRIPT_TEXT_LABEL16_LENGTH)
            {
                strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[VarIndex], MaxStringLength);
            }
            else
            {
                strncpy(pStringToFill, (char*)&CTheScripts::ScriptSpace[VarIndex], SCRIPT_TEXT_LABEL16_LENGTH);
            }
            break;
        case ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE:
            pLocalVariable = GetPointerToLocalVariable(CTheScripts::ReadUInt16FromScript(PCPointer));
            if (MaxStringLength < SCRIPT_TEXT_LABEL16_LENGTH)
            {
                strncpy(pStringToFill, (char*)pLocalVariable, MaxStringLength);
            }
            else
            {
                strncpy(pStringToFill, (char*)pLocalVariable, SCRIPT_TEXT_LABEL16_LENGTH);
            }
            break;
    }
}

void CRunningScript::CollectParameters(int16 Number)
{
    int8 ArgType;
    uint16 VarIndex;
    int32* pScriptParams = ScriptParams;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int32* pLocalVariable;

    while (Number--)
    {
        ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
        switch (ArgType)
        {
            case ARGLIST_VALUE:
                *pScriptParams = CTheScripts::ReadInt32FromScript(PCPointer);
                break;
            case ARGLIST_GLOBAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                *pScriptParams = *(int32*)&CTheScripts::ScriptSpace[VarIndex];
                break;
            case ARGLIST_LOCAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                pLocalVariable = GetPointerToLocalVariable(VarIndex);
                *pScriptParams = *pLocalVariable;
                break;
            case ARGLIST_VALUE8:
                *pScriptParams = CTheScripts::ReadInt8FromScript(PCPointer);
                break;
            case ARGLIST_VALUE16:
                *pScriptParams = CTheScripts::ReadInt16FromScript(PCPointer);
                break;
            case ARGLIST_FLOAT:
                *pScriptParams = CTheScripts::ReadInt32FromScript(PCPointer);
                break;
            case ARGLIST_GLOBAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                *pScriptParams = *(int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + 4 * ArrayIndex];
                break;
            case ARGLIST_LOCAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 1);
                *pScriptParams = *pLocalVariable;
                break;
        }
        pScriptParams++;
    }
}

int32 CRunningScript::CollectNextParameterWithoutIncreasingPC()
{
    int8 ArgType;
    uint16 VarIndex;
    int32 ArgValue = -1;
    int16 ArgValue16;
    int8 ArgValue8;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int32* pLocalVariable;
    uint8* TempPCPointer = PCPointer;

    ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    switch (ArgType)
    {
        case ARGLIST_VALUE:
        case ARGLIST_FLOAT:
            ArgValue = CTheScripts::ReadInt32FromScript(PCPointer);
            break;
        case ARGLIST_GLOBAL:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            ArgValue = *(int32*)&CTheScripts::ScriptSpace[VarIndex];
            break;
        case ARGLIST_LOCAL:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            pLocalVariable = GetPointerToLocalVariable(VarIndex);
            ArgValue = *pLocalVariable;
            break;
        case ARGLIST_VALUE8:
            ArgValue8 = CTheScripts::ReadInt8FromScript(PCPointer);
            ArgValue = ArgValue8;
            break;
        case ARGLIST_VALUE16:
            ArgValue16 = CTheScripts::ReadInt16FromScript(PCPointer);
            ArgValue = ArgValue16;
            break;
        case ARGLIST_GLOBAL_ARRAY:
            ReadArrayInformation(false, &ArrayBaseAddress, &ArrayIndex);
            ArgValue = *(int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + 4 * ArrayIndex];
            break;
        case ARGLIST_LOCAL_ARRAY:
            ReadArrayInformation(false, &ArrayBaseAddress, &ArrayIndex);
            pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 1);
            ArgValue = *pLocalVariable;
            break;
    }

    PCPointer = TempPCPointer;

    return ArgValue;
}

void CRunningScript::StoreParameters(int16 Number)
{
    int16 C;
    int8 ArgType;
    uint16 VarIndex;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int32* pLocalVariable;

    for (C = 0; C < Number; C++)
    {
        ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
        switch (ArgType)
        {
            case ARGLIST_VALUE:
            case ARGLIST_VALUE8:
            case ARGLIST_VALUE16:
            case ARGLIST_FLOAT:
                break;
            case ARGLIST_GLOBAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                *(int32*)&CTheScripts::ScriptSpace[VarIndex] = ScriptParams[C];
                break;
            case ARGLIST_LOCAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                pLocalVariable = GetPointerToLocalVariable(VarIndex);
                *pLocalVariable = ScriptParams[C];
                break;
            case ARGLIST_GLOBAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                *(int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + 4 * ArrayIndex] = ScriptParams[C];
                break;
            case ARGLIST_LOCAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 1);
                *pLocalVariable = ScriptParams[C];
                break;
        }
    }
}

void CRunningScript::ReadParametersForNewlyStartedScript(CRunningScript* pNewScript)
{
    int32* pLocals = pNewScript->Locals;
    int8 ArgType;
    uint16 VarIndex;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int32* pLocalVariable;

    ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    while (ArgType != ARGLIST_END)
    {
        switch (ArgType)
        {
            case ARGLIST_VALUE:
                *pLocals = CTheScripts::ReadInt32FromScript(PCPointer);
                break;
            case ARGLIST_GLOBAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                *pLocals = *(int32*)&CTheScripts::ScriptSpace[VarIndex];
                break;
            case ARGLIST_LOCAL:
                VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
                pLocalVariable = GetPointerToLocalVariable(VarIndex);
                *pLocals = *pLocalVariable;
                break;
            case ARGLIST_VALUE8:
                *pLocals = CTheScripts::ReadInt8FromScript(PCPointer);
                break;
            case ARGLIST_VALUE16:
                *pLocals = CTheScripts::ReadInt16FromScript(PCPointer);
                break;
            case ARGLIST_FLOAT:
                *pLocals = CTheScripts::ReadInt32FromScript(PCPointer);
                break;
            case ARGLIST_GLOBAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                *pLocals = *(int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + 4 * ArrayIndex];
                break;
            case ARGLIST_LOCAL_ARRAY:
                ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 1);
                *pLocals = *pLocalVariable;
                break;
        }
        pLocals++;
        ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    }
}

uint16 CRunningScript::GetIndexOfGlobalVariable()
{
    int8 ArgType;
    uint16 VarIndex = 0;            // not a global: none
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;

    ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    switch (ArgType)
    {
        case ARGLIST_GLOBAL:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            break;
        case ARGLIST_GLOBAL_ARRAY:
            ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
            VarIndex = ArrayBaseAddress + 4 * ArrayIndex;
            break;
    }

    return VarIndex;
}

int32* CRunningScript::GetPointerToScriptVariable(uint8 VariableScope)
{
    int8 ArgType;
    uint16 VarIndex;
    uint16 ArrayBaseAddress;
    int32 ArrayIndex;
    int32* pLocalVariable;

    ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
    switch (ArgType)
    {
        case ARGLIST_GLOBAL:
        case ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE:
        case ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            return (int32*)&CTheScripts::ScriptSpace[VarIndex];
        case ARGLIST_LOCAL:
        case ARGLIST_LOCAL_TEXT_LABEL_VARIABLE:
        case ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE:
            VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
            pLocalVariable = GetPointerToLocalVariable(VarIndex);
            return pLocalVariable;
        case ARGLIST_GLOBAL_ARRAY:
        case ARGLIST_GLOBAL_TEXT_LABEL_ARRAY:
        case ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY:
            ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
            if (ArgType == ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY)
            {
                return (int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + SCRIPT_TEXT_LABEL16_LENGTH * ArrayIndex];
            }
            else if (ArgType == ARGLIST_GLOBAL_TEXT_LABEL_ARRAY)
            {
                return (int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + SCRIPT_TEXT_LABEL_LENGTH * ArrayIndex];
            }
            else
            {
                return (int32*)&CTheScripts::ScriptSpace[ArrayBaseAddress + 4 * ArrayIndex];
            }
        case ARGLIST_LOCAL_ARRAY:
        case ARGLIST_LOCAL_TEXT_LABEL_ARRAY:
        case ARGLIST_LOCAL_TEXT_LABEL16_ARRAY:
            ReadArrayInformation(true, &ArrayBaseAddress, &ArrayIndex);
            if (ArgType == ARGLIST_LOCAL_TEXT_LABEL16_ARRAY)
            {
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 4);
            }
            else if (ArgType == ARGLIST_LOCAL_TEXT_LABEL_ARRAY)
            {
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 2);
            }
            else
            {
                pLocalVariable = GetPointerToLocalArrayElement(ArrayBaseAddress, ArrayIndex, 1);
            }
            return pLocalVariable;
    }

    return NULL;
}

void CRunningScript::Init()
{
    uint16 loop;

    strcpy(ScriptName, "noname");

    BaseAddressOfThisScript = NULL;

    pNext = pPrevious = NULL;
    PCPointer = NULL;
    for (loop = 0; loop < MAX_STACK_DEPTH; loop++)
    {
        PCStack[loop] = NULL;
    }
    StackDepth = 0;

    ActivateTime = 0;

    bActive = false;
    CmpFlag = false;
    IsThisAMissionScript = false;
    bIsThisAMiniGameScript = false;

    for (loop = 0; loop < NUM_LOCAL_VARIABLES; loop++)
    {
        Locals[loop] = 0;
    }

    AndOrState = 0;
    NotForLatestExpression = false;
    IsCustomScript = false;
    DeatharrestCheckEnabled = true;
    DoneDeatharrest = false;
    EndOfScriptedCutscenePC = 0;

    ThisMustBeTheOnlyMissionRunning = false;
}

void CTheScripts::DrawScriptSpritesAndRectangles(bool bBeforeFade)
{
    uint16 loop;
    float CentreX, CentreY, Width, Height;
    float x1, y1, x2, y2, x3, y3, x4, y4;
    float sin_float, cos_float;

    for (loop = 0; loop < NUM_INTRO_RECTANGLES; loop++)
    {
        if (IntroRectangles[loop].ScriptRectBeforeFade == bBeforeFade)
        {
            switch (IntroRectangles[loop].eWindowType)
            {
                case WINDOW_NONE:
                    break;

                case WINDOW_HEADER_AND_TEXT:
                    FrontEndMenuManager.DrawWindowedText(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY, IntroRectangles[loop].ScriptRectMaxX,
                                                         IntroRectangles[loop].pTitle, IntroRectangles[loop].pMessage, IntroRectangles[loop].nAlignment);
                    break;

                case WINDOW_HEADER_NO_TEXT:
                    FrontEndMenuManager.DrawWindow(CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY, IntroRectangles[loop].ScriptRectMaxX,
                                                         IntroRectangles[loop].ScriptRectMaxY),
                                                   IntroRectangles[loop].pTitle, 0, CRGBA(0, 0, 0, 190), IntroRectangles[loop].nSwirl, true);
                    break;

                case WINDOW_SOLID_COLOUR:
                    CSprite2d::DrawRect(CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY, IntroRectangles[loop].ScriptRectMaxX,
                                              IntroRectangles[loop].ScriptRectMaxY),
                                        IntroRectangles[loop].ScriptRectColour);
                    break;

                case WINDOW_SPRITE_NO_ROTATION:
                    ScriptSprites[IntroRectangles[loop].ScriptSpriteIndex].Draw(CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY,
                                                                                      IntroRectangles[loop].ScriptRectMaxX, IntroRectangles[loop].ScriptRectMaxY),
                                                                                IntroRectangles[loop].ScriptRectColour);
                    break;

                case WINDOW_SPRITE_WITH_ROTATION:
                    CentreX = (IntroRectangles[loop].ScriptRectMinX + IntroRectangles[loop].ScriptRectMaxX) * 0.5f;
                    CentreY = (IntroRectangles[loop].ScriptRectMinY + IntroRectangles[loop].ScriptRectMaxY) * 0.5f;
                    Width = CentreX - IntroRectangles[loop].ScriptRectMinX;
                    Height = CentreY - IntroRectangles[loop].ScriptRectMinY;

                    cos_float = CMaths::Cos(IntroRectangles[loop].ScriptRectRotation);
                    sin_float = CMaths::Sin(IntroRectangles[loop].ScriptRectRotation);

                    x1 = (-Width * cos_float) + (Height * sin_float);
                    y1 = (-Width * sin_float) - (Height * cos_float);
                    x1 += CentreX;
                    y1 += CentreY;

                    x2 = (Width * cos_float) + Height * sin_float;
                    y2 = (Width * sin_float) - Height * cos_float;
                    x2 += CentreX;
                    y2 += CentreY;

                    x3 = (-Width * cos_float) - Height * sin_float;
                    y3 = (-Width * sin_float) + Height * cos_float;
                    x3 += CentreX;
                    y3 += CentreY;

                    x4 = Width * cos_float - Height * sin_float;
                    y4 = Width * sin_float + Height * cos_float;
                    x4 += CentreX;
                    y4 += CentreY;

                    ScriptSprites[IntroRectangles[loop].ScriptSpriteIndex].Draw(x1, y1, x2, y2, x3, y3, x4, y4, IntroRectangles[loop].ScriptRectColour);
                    break;
            }
        }
    }
}

void CTheScripts::WipeLocalVariableMemoryForMissionScript()
{
    uint32 loop;

    for (loop = 0; loop < NUM_MISSION_LOCAL_VARIABLES; loop++)
    {
        LocalVariablesForCurrentMission[loop] = 0;
    }
}

void CRunningScript::RemoveScriptFromList(CRunningScript** ppList)
{
    if (pPrevious)
        pPrevious->pNext = pNext;
    else
        *ppList = pNext;

    if (pNext)
        pNext->pPrevious = pPrevious;
}

void CRunningScript::AddScriptToList(CRunningScript** ppList)
{
    pNext = *ppList;
    pPrevious = NULL;

    if (*ppList)
        (*ppList)->pPrevious = this;

    *ppList = this;
}

CRunningScript* CTheScripts::StartNewScript(uint8* pStartPC)
{
    CRunningScript* pNewOne;

    pNewOne = pIdleScripts;
    pNewOne->RemoveScriptFromList(&pIdleScripts);
    pNewOne->Init();
    pNewOne->PCPointer = pStartPC;
    pNewOne->AddScriptToList(&pActiveScripts);
    pNewOne->bActive = TRUE;
    return pNewOne;
}

CRunningScript* CTheScripts::StartNewScript(uint8* pStartPC, uint16 ScriptIndex)
{
    CRunningScript *pNewOne, *pScriptToUse;

    pScriptToUse = &ScriptsArray[ScriptIndex];
    pNewOne = pIdleScripts;
    while (pNewOne && pNewOne != pScriptToUse)
        pNewOne = pNewOne->pNext;

    if (pNewOne)
    {
        pNewOne->RemoveScriptFromList(&pIdleScripts);
        pNewOne->Init();
        pNewOne->PCPointer = pStartPC;
        pNewOne->AddScriptToList(&pActiveScripts);
        pNewOne->bActive = TRUE;
    }
    return pNewOne;
}

uint16 CTheScripts::GetScriptIndexFromPointer(CRunningScript* pScript)
{
    uint16 ScriptIndex = pScript - ScriptsArray;

    return ScriptIndex;
}

uint8* CTheScripts::GetMainScriptAddress(int32 Offset)
{
    static uint8 TerminateCode[] = {COMMAND_TERMINATE_THIS_SCRIPT & 0xff, COMMAND_TERMINATE_THIS_SCRIPT >> 8};
    return TerminateCode;
}

bool CRunningScript::IsPedDead(CPed* pPed)
{
    if (pPed->GetPedState() == PED_DEAD || pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DIE_BY_STEALTH)
        return TRUE;

    return FALSE;
}

void CRunningScript::UpdatePC(int32 NewPCValue)
{
    if (NewPCValue < 0)
        PCPointer = BaseAddressOfThisScript - NewPCValue;
    else
        PCPointer = CTheScripts::GetMainScriptAddress(NewPCValue);
}

void CRunningScript::SetCharCoordinates(CPed* pPed, float NewX, float NewY, float NewZ, bool bWarpGang, bool bOffset)
{
    CVehicle* pVehicle;

    if (pPed->m_nPedFlags.bInVehicle)
        pVehicle = pPed->m_pMyVehicle;
    else
        pVehicle = NULL;

    if (NewZ <= SCRIPT_FIND_GROUND_Z)
        NewZ = CWorld::FindGroundZForCoord(NewX, NewY);

    if (pVehicle)
    {
        NewZ += pVehicle->GetDistanceFromCentreOfMassToBaseOfModel();
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            pVehicle->Teleport(CVector(NewX, NewY, NewZ), false);
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            pVehicle->Teleport(CVector(NewX, NewY, NewZ), false);
        else
            pVehicle->Teleport(CVector(NewX, NewY, NewZ), false);

        CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pVehicle);
    }
    else
    {
        if (bOffset)
            NewZ += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
        CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pPed);

        pPed->Teleport(CVector(NewX, NewY, NewZ), false);
    }
}

void CRunningScript::GetCorrectPedModelIndexForEmergencyServiceType(int32 PedType, int32* pPedModelIndex)
{
    // no cop peds: the model stays a model, the ped a plain one
}

void CMissionCleanup::DoFadeScrewUpCheck()
{
    CPlayerInfo* pPlayer;

    if (CTheScripts::bScriptHasFadedOut)
    {
        CTheScripts::bScriptHasFadedOut = false;

        pPlayer = &CWorld::Players[0];
        if (pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_HASDIED)
        {
            TheCamera.Fade(0.5f, CCamera::FADE_IN);
            CPad::GetPad(0)->EnableControlsScript();
        }
    }
}

void CMissionCleanup::CheckIfCollisionHasLoadedForMissionObjects()
{
    uint16 loop;
    cleanup_entity_struct* Curr;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObject;
    CVector2D EntityPosition2d;

    Curr = cleanup_entities;
    for (loop = 0; loop < NUM_MISSION_CLEANUP_ENTITIES; loop++, Curr++)
    {
        if (Curr->Type != CLEANUP_UNUSED)
            switch (Curr->Type)
            {
                case CLEANUP_CAR:
                    pVehicle = CPools::GetVehiclePool().GetAt(Curr->Id);
                    if (pVehicle)
                    {
                        if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
                        {
                            if (CColStore::HasCollisionLoaded(pVehicle->GetPosition(), pVehicle->GetAreaCode()) &&
                                CIplStore::HaveIplsLoaded(pVehicle->GetPosition(), pVehicle->GetAreaCode()))
                            {
                                pVehicle->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pVehicle->GetIsStatic())
                                {
                                    pVehicle->AddToMovingList();
                                }
                                switch (pVehicle->GetBaseVehicleType())
                                {
                                    case VEHICLE_TYPE_CAR:
                                    case VEHICLE_TYPE_TRAILER:
                                        ((CAutomobile*)pVehicle)->PlaceOnRoadProperly();
                                        break;
                                    case VEHICLE_TYPE_BIKE:
                                        ((CBike*)pVehicle)->PlaceOnRoadProperly();
                                        break;
                                }
                            }
                        }
                    }
                    break;
                case CLEANUP_CHAR:
                    pPed = CPools::GetPedPool().GetAt(Curr->Id);
                    if (pPed)
                    {
                        if (pPed->m_nFlags.bIsStaticWaitingForCollision)
                        {
                            if (CColStore::HasCollisionLoaded(pPed->GetPosition(), pPed->GetAreaCode()) && CIplStore::HaveIplsLoaded(pPed->GetPosition(), pPed->GetAreaCode()))
                            {
                                pPed->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pPed->GetIsStatic())
                                {
                                    pPed->AddToMovingList();
                                }
                            }
                        }
                    }
                    break;
                case CLEANUP_OBJECT:
                    pObject = CPools::GetObjectPool().GetAt(Curr->Id);
                    if (pObject)
                    {
                        if (pObject->m_nFlags.bIsStaticWaitingForCollision)
                        {
                            if (CColStore::HasCollisionLoaded(pObject->GetPosition(), pObject->GetAreaCode()) &&
                                CIplStore::HaveIplsLoaded(pObject->GetPosition(), pObject->GetAreaCode()))
                            {
                                pObject->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pObject->GetIsStatic())
                                {
                                    pObject->AddToMovingList();
                                }
                            }
                        }
                    }
                    break;
            }
    }
}

void CMissionCleanup::RemoveEntityFromList(int32 Id, uint8 Type)
{
    uint16 loop;
    cleanup_entity_struct* Curr;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObject;

    Curr = cleanup_entities;
    for (loop = 0; loop < NUM_MISSION_CLEANUP_ENTITIES; loop++, Curr++)
    {
        if (Curr->Type == Type && Curr->Id == Id)
        {
            if (Curr->Type != CLEANUP_UNUSED)
                switch (Curr->Type)
                {
                    case CLEANUP_CAR:
                        pVehicle = CPools::GetVehiclePool().GetAt(Curr->Id);
                        if (pVehicle)
                        {
                            if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
                            {
                                pVehicle->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pVehicle->GetIsStatic())
                                {
                                    pVehicle->AddToMovingList();
                                }
                            }
                        }
                        break;
                    case CLEANUP_CHAR:
                        pPed = CPools::GetPedPool().GetAt(Curr->Id);
                        if (pPed)
                        {
                            if (pPed->m_nFlags.bIsStaticWaitingForCollision)
                            {
                                pPed->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pPed->GetIsStatic())
                                {
                                    pPed->AddToMovingList();
                                }
                            }
                        }
                        break;
                    case CLEANUP_OBJECT:
                        pObject = CPools::GetObjectPool().GetAt(Curr->Id);
                        if (pObject)
                        {
                            if (pObject->m_nFlags.bIsStaticWaitingForCollision)
                            {
                                pObject->m_nFlags.bIsStaticWaitingForCollision = false;
                                if (!pObject->GetIsStatic())
                                {
                                    pObject->AddToMovingList();
                                }
                            }
                        }
                        break;
                }
            Curr->Id = 0;
            Curr->Type = CLEANUP_UNUSED;
            Count--;
        }
    }
}

bool CUpsideDownCarCheck::IsCarUpsideDown(int32 CarToCheckID)
{
    CVehicle* pVehicleToCheck = CPools::GetVehiclePool().GetAt(CarToCheckID);

    return IsCarUpsideDown(pVehicleToCheck);
}

void CUpsideDownCarCheck::UpdateTimers()
{
    uint16 loop;
    uint32 TimeStep;
    CVehicle* pVehicle;

    TimeStep = CTimer::GetTimeElapsedInMilliseconds();

    for (loop = 0; loop < NUM_UPSIDEDOWN_CARS; loop++)
    {
        pVehicle = CPools::GetVehiclePool().GetAt(Cars[loop].CarID);

        if (pVehicle)
        {
            if (IsCarUpsideDown(Cars[loop].CarID))
                Cars[loop].UpsideDownTimer += TimeStep;
            else
                Cars[loop].UpsideDownTimer = 0;
        }
        else
        {
            Cars[loop].CarID = -1;
            Cars[loop].UpsideDownTimer = 0;
        }
    }
}

void CStuckCarCheck::Process()
{
    uint32 TimeStep;
    uint32 loop;

    CVehicle* pVehicle;
    CVector DiffVec;
    float DistanceMoved;

    CVector NewCoords;

    CNodeAddress ResultNode;

    TimeStep = CTimer::GetTimeInMilliseconds();

    for (loop = 0; loop < NUM_STUCK_CARS; loop++)
    {
        if (Cars[loop].CarID >= 0)
        {
            pVehicle = CPools::GetVehiclePool().GetAt(Cars[loop].CarID);

            if (pVehicle)
            {
                if (pVehicle->pDriver)
                {
                    if (TimeStep > (uint32)(Cars[loop].LastChecked + Cars[loop].CheckTime))
                    {
                        const CVector& NewPos = pVehicle->GetPosition();
                        DiffVec = NewPos - Cars[loop].LastPos;
                        DistanceMoved = DiffVec.Magnitude();

                        if (DistanceMoved < Cars[loop].StuckRadius)
                            Cars[loop].bStuck = true;
                        else
                            Cars[loop].bStuck = false;

                        Cars[loop].LastPos = NewPos;
                        Cars[loop].LastChecked = TimeStep;
                    }
                    // no warping: it needs the road nodes, which are gone
                }
                else
                {
                    Cars[loop].LastPos = pVehicle->GetPosition();
                    Cars[loop].LastChecked = TimeStep;
                }
            }
            else
            {
                ResetArrayElement(loop);
            }
        }
    }
}

void CStuckCarCheck::AddCarToCheck(int32 NewCarID, float StuckRad, uint32 CheckEvery, bool bWarpCar, bool bStuckFlag, bool bUpsideDownFlag, bool bInWaterFlag,
                                   int8 NumberOfNodesToCheck)
{
    uint16 loop;

    CVehicle* pVehicle;

    pVehicle = CPools::GetVehiclePool().GetAt(NewCarID);

    if (pVehicle == NULL)
        return;

    loop = 0;
    while (loop < NUM_STUCK_CARS && Cars[loop].CarID >= 0)
        loop++;

    if (loop < NUM_STUCK_CARS)
    {
        Cars[loop].CarID = NewCarID;
        Cars[loop].LastPos = pVehicle->GetPosition();
        Cars[loop].LastChecked = CTimer::GetTimeInMilliseconds();
        Cars[loop].StuckRadius = StuckRad;
        Cars[loop].CheckTime = CheckEvery;
        Cars[loop].bStuck = false;

        Cars[loop].bWarpCar = bWarpCar;
        Cars[loop].bWarpIfStuckFlag = bStuckFlag;
        Cars[loop].bWarpIfUpsideDownFlag = bUpsideDownFlag;
        Cars[loop].bWarpIfInWaterFlag = bInWaterFlag;
        Cars[loop].NumberOfNodesToCheck = NumberOfNodesToCheck;
    }
}

// WEAPONTYPE_ANYMELEE or WEAPONTYPE_ANYWEAPON
bool CTheScripts::CheckDamagedWeaponType(int32 DamagedBy, int32 GeneralWeaponType)
{
    if (DamagedBy == -1)
        return false;
    if (GeneralWeaponType == WEAPONTYPE_ANYMELEE)
        return DamagedBy >= WEAPONTYPE_UNARMED && DamagedBy <= WEAPONTYPE_CANE;
    if (GeneralWeaponType == WEAPONTYPE_ANYWEAPON)
        return (DamagedBy >= WEAPONTYPE_UNARMED && DamagedBy <= WEAPONTYPE_INFRARED) || DamagedBy == WEAPONTYPE_EXPLOSION || DamagedBy == WEAPONTYPE_UZI_DRIVEBY;
    return false;
}

void CTheScripts::RemoveScriptTextureDictionary()
{
    uint16 loop;
    int32 txdIndex;

    for (loop = 0; loop < NUM_SCRIPT_SPRITES; loop++)
    {
        ScriptSprites[loop].Delete();
    }

    txdIndex = CTxdStore::FindTxdSlot("script");

    if (txdIndex != -1)
    {
        if (CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::RemoveTxd(txdIndex);
        }
    }
}

void CRunningScript::ShutdownThisScript()
{
    bActive = FALSE;
}

void CRunningScript::GivePedScriptedTask(int32 iPedID, CTask* pTask, int32 CurrCommand)
{
    // no groups or brains: -1 adds the task to the open sequence, a ped gets it through the event
    if (iPedID == -1)
    {
        if (CTaskSequences::ms_iActiveSequence >= 0)
            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
        else
            delete pTask;
        return;
    }
    CPed* pPed = CPools::GetPedPool().GetAt(iPedID);
    if (pPed == NULL)
    {
        delete pTask;
        return;
    }

    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
    CEvent* pEvent = pPed->GetPedIntelligence()->AddEvent(event, false);
    if (pEvent)
    {
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        if (iVacantSlot >= 0)
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, (const CEventScriptCommand*)pEvent);
    }
}

int8 CRunningScript::ProcessCommands0To99(int32 CurrCommand)
{
    int32 PlayerIndex;
    bool LatestCmpFlagResult;
    CVector TempCoors;
    float NewX, NewY, NewZ;
    int32 *pGlobalVar, *pGlobalVar2;
    int32 *pLocalVar, *pLocalVar2;

    switch (CurrCommand)
    {
        case COMMAND_NOP:
            return 0;
        case COMMAND_WAIT:
            CollectParameters(1);
            ActivateTime = CTimer::GetTimeInMilliseconds() + ScriptParams[0];
            return 1;
        case COMMAND_GOTO:
            CollectParameters(1);
            UpdatePC(ScriptParams[0]);
            return 0;
        case COMMAND_SHAKE_CAM:
            CollectParameters(1);
            CamShakeNoPos(&TheCamera, 0.001f * ScriptParams[0]);
            return 0;
        case COMMAND_SET_VAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar = ScriptParams[0];
            return 0;
        case COMMAND_SET_VAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar = *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_SET_LVAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar = ScriptParams[0];
            return 0;
        case COMMAND_SET_LVAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar = *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_ADD_VAL_TO_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar += ScriptParams[0];
            return 0;
        case COMMAND_ADD_VAL_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar += *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_ADD_VAL_TO_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar += ScriptParams[0];
            return 0;
        case COMMAND_ADD_VAL_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar += *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_SUB_VAL_FROM_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar -= ScriptParams[0];
            return 0;
        case COMMAND_SUB_VAL_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar -= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_SUB_VAL_FROM_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar -= ScriptParams[0];
            return 0;
        case COMMAND_SUB_VAL_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar -= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_MULT_INT_VAR_BY_VAL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar *= ScriptParams[0];
            return 0;
        case COMMAND_MULT_FLOAT_VAR_BY_VAL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar *= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_MULT_INT_LVAR_BY_VAL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar *= ScriptParams[0];
            return 0;
        case COMMAND_MULT_FLOAT_LVAR_BY_VAL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar *= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_DIV_INT_VAR_BY_VAL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *pGlobalVar /= ScriptParams[0];
            return 0;
        case COMMAND_DIV_FLOAT_VAR_BY_VAL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar /= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_DIV_INT_LVAR_BY_VAL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *pLocalVar /= ScriptParams[0];
            return 0;
        case COMMAND_DIV_FLOAT_LVAR_BY_VAL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar /= *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_THAN_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar > ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_THAN_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar > ScriptParams[0]);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_THAN_INT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(ScriptParams[0] > *pGlobalVar);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_THAN_INT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(ScriptParams[0] > *pLocalVar);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_THAN_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pGlobalVar > *pGlobalVar2);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_THAN_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pLocalVar > *pLocalVar2);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_THAN_INT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pGlobalVar > *pLocalVar);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_THAN_INT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pLocalVar > *pGlobalVar);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_THAN_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            if (*(float*)pGlobalVar > *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_THAN_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            if (*(float*)pLocalVar > *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_THAN_FLOAT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)&ScriptParams[0] > *(float*)pGlobalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_THAN_FLOAT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)&ScriptParams[0] > *(float*)pLocalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_THAN_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)pGlobalVar > *(float*)pGlobalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_THAN_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pLocalVar > *(float*)pLocalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_THAN_FLOAT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pGlobalVar > *(float*)pLocalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_THAN_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)pLocalVar > *(float*)pGlobalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_OR_EQUAL_TO_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar >= ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_OR_EQUAL_TO_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar >= ScriptParams[0]);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_OR_EQUAL_TO_INT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(ScriptParams[0] >= *pGlobalVar);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_OR_EQUAL_TO_INT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(ScriptParams[0] >= *pLocalVar);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_OR_EQUAL_TO_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pGlobalVar >= *pGlobalVar2);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_OR_EQUAL_TO_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pLocalVar >= *pLocalVar2);
            return 0;
        case COMMAND_IS_INT_VAR_GREATER_OR_EQUAL_TO_INT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pGlobalVar >= *pLocalVar);
            return 0;
        case COMMAND_IS_INT_LVAR_GREATER_OR_EQUAL_TO_INT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pLocalVar >= *pGlobalVar);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_OR_EQUAL_TO_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            if (*(float*)pGlobalVar >= *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_OR_EQUAL_TO_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            if (*(float*)pLocalVar >= *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_OR_EQUAL_TO_FLOAT_VAR:
            CollectParameters(1);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)&ScriptParams[0] >= *(float*)pGlobalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_NUMBER_GREATER_OR_EQUAL_TO_FLOAT_LVAR:
            CollectParameters(1);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)&ScriptParams[0] >= *(float*)pLocalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_OR_EQUAL_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)pGlobalVar >= *(float*)pGlobalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_OR_EQUAL_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pLocalVar >= *(float*)pLocalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_GREATER_OR_EQUAL_TO_FLOAT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pGlobalVar >= *(float*)pLocalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_GREATER_OR_EQUAL_TO_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)pLocalVar >= *(float*)pGlobalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_INT_VAR_EQUAL_TO_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            UpdateCompareFlag(*pGlobalVar == ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_LVAR_EQUAL_TO_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            UpdateCompareFlag(*pLocalVar == ScriptParams[0]);
            return 0;
        case COMMAND_IS_INT_VAR_EQUAL_TO_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            UpdateCompareFlag(*pGlobalVar == *pGlobalVar2);
            return 0;
        case COMMAND_IS_INT_LVAR_EQUAL_TO_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pLocalVar == *pLocalVar2);
            return 0;
        case COMMAND_IS_INT_VAR_EQUAL_TO_INT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            UpdateCompareFlag(*pGlobalVar == *pLocalVar);
            return 0;
        case COMMAND_IS_FLOAT_VAR_EQUAL_TO_NUMBER:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            if (*(float*)pGlobalVar == *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_EQUAL_TO_NUMBER:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            if (*(float*)pLocalVar == *(float*)&ScriptParams[0])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_EQUAL_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (*(float*)pGlobalVar == *(float*)pGlobalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_LVAR_EQUAL_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pLocalVar == *(float*)pLocalVar2)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_FLOAT_VAR_EQUAL_TO_FLOAT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            if (*(float*)pGlobalVar == *(float*)pLocalVar)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GOTO_IF_FALSE:
            CollectParameters(1);
            if (!CmpFlag)
                UpdatePC(ScriptParams[0]);
            return 0;
        case COMMAND_TERMINATE_THIS_SCRIPT:
            if (CCustomScript* pCustom = CCustomScripts::AsCustom(this))
            {
                CCustomScripts::Terminate(pCustom);
                return 1;
            }
            RemoveScriptFromList(&CTheScripts::pActiveScripts);
            AddScriptToList(&CTheScripts::pIdleScripts);
            ShutdownThisScript();
            CCustomScripts::ScriptEnded(this);
            return 1;
        case COMMAND_START_NEW_SCRIPT:
        {
            CollectParameters(1);
            CRunningScript* pNewOne = CTheScripts::StartNewScript(CTheScripts::GetMainScriptAddress(ScriptParams[0]));
            ReadParametersForNewlyStartedScript(pNewOne);
            return 0;
        }
        case COMMAND_GOSUB:
            CollectParameters(1);
            if (StackDepth >= MAX_STACK_DEPTH)
            {
                CLog::Print("! script %.8s: more than %d gosubs inside each other, the script ends", ScriptName, MAX_STACK_DEPTH);
                PCPointer = CTheScripts::GetMainScriptAddress(0);
                return 0;
            }
            PCStack[StackDepth++] = PCPointer;
            UpdatePC(ScriptParams[0]);
            return 0;
        case COMMAND_RETURN:
            if (StackDepth == 0)
            {
                CLog::Print("! script %.8s: a return without a gosub, the script ends", ScriptName);
                PCPointer = CTheScripts::GetMainScriptAddress(0);
                return 0;
            }
            PCPointer = PCStack[--StackDepth];
            return 0;
        case COMMAND_LINE:
            CollectParameters(6);
            return 0;
        case COMMAND_CREATE_PLAYER:
            CollectParameters(4);
            PlayerIndex = ScriptParams[0];
            if (!CStreaming::HasModelLoaded(0))
            {
                CStreaming::RequestSpecialModel(0, "player", STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            CPlayerPed::SetupPlayerPed(PlayerIndex);
            CWorld::Players[PlayerIndex].pPed->SetCharCreatedBy(MISSION_CHAR);
            CPlayerPed::DeactivatePlayerPed(PlayerIndex);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            NewZ += CWorld::Players[PlayerIndex].pPed->GetDistanceFromCentreOfMassToBaseOfModel();
            CWorld::Players[PlayerIndex].pPed->SetPosition(NewX, NewY, NewZ);
            CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), CWorld::Players[PlayerIndex].pPed);
            CPlayerPed::ReactivatePlayerPed(PlayerIndex);
            ScriptParams[0] = PlayerIndex;
            StoreParameters(1);
            CWorld::Players[PlayerIndex].pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);
            return 0;
        case COMMAND_ADD_INT_VAR_TO_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar += *pGlobalVar2;
            return 0;
        case COMMAND_ADD_FLOAT_VAR_TO_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar += *(float*)pLocalVar2;
            return 0;
        case COMMAND_ADD_INT_LVAR_TO_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar += *pLocalVar2;
            return 0;
        case COMMAND_ADD_FLOAT_LVAR_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar += *(float*)pLocalVar2;
            return 0;
        case COMMAND_ADD_INT_VAR_TO_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar += *pGlobalVar;
            return 0;
        case COMMAND_ADD_FLOAT_VAR_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar += *(float*)pGlobalVar;
            return 0;
        case COMMAND_ADD_INT_LVAR_TO_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar += *pLocalVar;
            return 0;
        case COMMAND_ADD_FLOAT_LVAR_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar += *(float*)pLocalVar;
            return 0;
        case COMMAND_SUB_INT_VAR_FROM_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar -= *pGlobalVar2;
            return 0;
        case COMMAND_SUB_FLOAT_VAR_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar -= *(float*)pGlobalVar2;
            return 0;
        case COMMAND_SUB_INT_LVAR_FROM_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar -= *pLocalVar2;
            return 0;
        case COMMAND_SUB_FLOAT_LVAR_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar -= *(float*)pLocalVar2;
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands100To199(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CVector TempCoors;
    char* pString;
    char TextLabel[10];
    CVehicle* pNewVehicle;
    float NewX, NewY, NewZ;
    float CentreZ;
    int32 *pGlobalVar, *pGlobalVar2;
    int32 *pLocalVar, *pLocalVar2;

    switch (CurrCommand)
    {
        case COMMAND_SUB_INT_VAR_FROM_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar -= *pGlobalVar;
            return 0;
        case COMMAND_SUB_FLOAT_VAR_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar -= *(float*)pGlobalVar;
            return 0;
        case COMMAND_SUB_INT_LVAR_FROM_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar -= *pLocalVar;
            return 0;
        case COMMAND_SUB_FLOAT_LVAR_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar -= *(float*)pLocalVar;
            return 0;
        case COMMAND_MULT_INT_VAR_BY_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar *= *pGlobalVar2;
            return 0;
        case COMMAND_MULT_FLOAT_VAR_BY_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar *= *(float*)pGlobalVar2;
            return 0;
        case COMMAND_MULT_INT_LVAR_BY_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar *= *pLocalVar2;
            return 0;
        case COMMAND_MULT_FLOAT_LVAR_BY_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar *= *(float*)pLocalVar2;
            return 0;
        case COMMAND_MULT_INT_VAR_BY_INT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar *= *pLocalVar;
            return 0;
        case COMMAND_MULT_FLOAT_VAR_BY_FLOAT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar *= *(float*)pLocalVar;
            return 0;
        case COMMAND_MULT_INT_LVAR_BY_INT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar *= *pGlobalVar;
            return 0;
        case COMMAND_MULT_FLOAT_LVAR_BY_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar *= *(float*)pGlobalVar;
            return 0;
        case COMMAND_DIV_INT_VAR_BY_INT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar /= *pGlobalVar2;
            return 0;
        case COMMAND_DIV_FLOAT_VAR_BY_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar /= *(float*)pGlobalVar2;
            return 0;
        case COMMAND_DIV_INT_LVAR_BY_INT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar /= *pLocalVar2;
            return 0;
        case COMMAND_DIV_FLOAT_LVAR_BY_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar /= *(float*)pLocalVar2;
            return 0;
        case COMMAND_DIV_INT_VAR_BY_INT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar /= *pLocalVar;
            return 0;
        case COMMAND_DIV_FLOAT_VAR_BY_FLOAT_LVAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar /= *(float*)pLocalVar;
            return 0;
        case COMMAND_DIV_INT_LVAR_BY_INT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar /= *pGlobalVar;
            return 0;
        case COMMAND_DIV_FLOAT_LVAR_BY_FLOAT_VAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar /= *(float*)pGlobalVar;
            return 0;
        case COMMAND_ADD_TIMED_VAL_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar += *(float*)&ScriptParams[0] * CTimer::GetTimeStep();
            return 0;
        case COMMAND_ADD_TIMED_VAL_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar += *(float*)&ScriptParams[0] * CTimer::GetTimeStep();
            return 0;
        case COMMAND_ADD_TIMED_FLOAT_VAR_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar += *(float*)pGlobalVar2 * CTimer::GetTimeStep();
            return 0;
        case COMMAND_ADD_TIMED_FLOAT_LVAR_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar += *(float*)pLocalVar2 * CTimer::GetTimeStep();
            return 0;
        case COMMAND_ADD_TIMED_FLOAT_VAR_TO_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar += *(float*)pGlobalVar * CTimer::GetTimeStep();
            return 0;
        case COMMAND_ADD_TIMED_FLOAT_LVAR_TO_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar += *(float*)pLocalVar * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_VAL_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            *(float*)pGlobalVar -= *(float*)&ScriptParams[0] * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_VAL_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            *(float*)pLocalVar -= *(float*)&ScriptParams[0] * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_FLOAT_VAR_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar -= *(float*)pGlobalVar2 * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_FLOAT_LVAR_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar -= *(float*)pLocalVar2 * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_FLOAT_VAR_FROM_FLOAT_LVAR:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar -= *(float*)pGlobalVar * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SUB_TIMED_FLOAT_LVAR_FROM_FLOAT_VAR:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar -= *(float*)pLocalVar * CTimer::GetTimeStep();
            return 0;
        case COMMAND_SET_VAR_INT_TO_VAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar = *pGlobalVar2;
            return 0;
        case COMMAND_SET_LVAR_INT_TO_LVAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar = *pLocalVar2;
            return 0;
        case COMMAND_SET_VAR_FLOAT_TO_VAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar = *pGlobalVar2;
            return 0;
        case COMMAND_SET_LVAR_FLOAT_TO_LVAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar = *pLocalVar2;
            return 0;
        case COMMAND_SET_VAR_FLOAT_TO_LVAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar = *pLocalVar;
            return 0;
        case COMMAND_SET_LVAR_FLOAT_TO_VAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar = *pGlobalVar;
            return 0;
        case COMMAND_SET_VAR_INT_TO_LVAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar = *pLocalVar;
            return 0;
        case COMMAND_SET_LVAR_INT_TO_VAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar = *pGlobalVar;
            return 0;
        case COMMAND_CSET_VAR_INT_TO_VAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar = (int32) * (float*)pGlobalVar2;
            return 0;
        case COMMAND_CSET_VAR_FLOAT_TO_VAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar = (float)*pGlobalVar2;
            return 0;
        case COMMAND_CSET_LVAR_INT_TO_VAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pLocalVar = (int32) * (float*)pGlobalVar;
            return 0;
        case COMMAND_CSET_LVAR_FLOAT_TO_VAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pLocalVar = (float)*pGlobalVar;
            return 0;
        case COMMAND_CSET_VAR_INT_TO_LVAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pGlobalVar = (int32) * (float*)pLocalVar;
            return 0;
        case COMMAND_CSET_VAR_FLOAT_TO_LVAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pGlobalVar = (float)*pLocalVar;
            return 0;
        case COMMAND_CSET_LVAR_INT_TO_LVAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar = (int32) * (float*)pLocalVar2;
            return 0;
        case COMMAND_CSET_LVAR_FLOAT_TO_LVAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            pLocalVar2 = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar = (float)*pLocalVar2;
            return 0;
        case COMMAND_ABS_VAR_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar = ABS(*pGlobalVar);
            return 0;
        case COMMAND_ABS_LVAR_INT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *pLocalVar = ABS(*pLocalVar);
            return 0;
        case COMMAND_ABS_VAR_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *(float*)pGlobalVar = ABS(*(float*)pGlobalVar);
            return 0;
        case COMMAND_ABS_LVAR_FLOAT:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            *(float*)pLocalVar = ABS(*(float*)pLocalVar);
            return 0;
        case COMMAND_GENERATE_RANDOM_FLOAT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            // three numbers are drawn and thrown away first
            CGeneral::GetRandomNumber();
            CGeneral::GetRandomNumber();
            CGeneral::GetRandomNumber();
            *(float*)pGlobalVar = ((CGeneral::GetRandomNumber() | (CGeneral::GetRandomNumber() << 15)) & 0xffff) / 65536.0f;
            return 0;
        case COMMAND_GENERATE_RANDOM_INT:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            *pGlobalVar = (CGeneral::GetRandomNumber() | (CGeneral::GetRandomNumber() << 15)) & 0xffff;
            return 0;
        case COMMAND_CREATE_CHAR:
            CollectParameters(5);
            GetCorrectPedModelIndexForEmergencyServiceType(ScriptParams[0], &ScriptParams[1]);
            // no cop or emergency peds: every type is a civilian one
            pPed = new CCivilianPed((ePedType)ScriptParams[0], ScriptParams[1]);
            pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
            NewX = *(float*)&ScriptParams[2];
            NewY = *(float*)&ScriptParams[3];
            NewZ = *(float*)&ScriptParams[4];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            NewZ += 1.0f;
            TempCoors = CVector(NewX, NewY, NewZ);
            pPed->SetPosition(TempCoors);
            pPed->SetOrientation(0.0f, 0.0f, 0.0f);
            CWorld::ClearSpaceForMissionEntity(TempCoors, pPed);
            if (IsThisAMissionScript)
                pPed->m_nFlags.bIsStaticWaitingForCollision = true;
            CWorld::Add(pPed);
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
            StoreParameters(1);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_DELETE_CHAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            CWorld::RemoveThisPed(pPed);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_GET_CHAR_COORDINATES:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                TempCoors = pPed->m_pMyVehicle->GetPosition();
            else
                TempCoors = pPed->GetPosition();
            ScriptParams[0] = *(int32*)&TempCoors.x;
            ScriptParams[1] = *(int32*)&TempCoors.y;
            ScriptParams[2] = *(int32*)&TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_SET_CHAR_COORDINATES:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            SetCharCoordinates(pPed, NewX, NewY, NewZ, true, true);
            return 0;
        case COMMAND_IS_CHAR_IN_AREA_2D:
            CollectParameters(6);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (pVehicle)
                LatestCmpFlagResult = pVehicle->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]) != FALSE;
            else
                LatestCmpFlagResult = pPed->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]) != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            // the last parameter highlights the area; this script's address plus the command's identifies it
            if (ScriptParams[5])
                CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3],
                                                    *(float*)&ScriptParams[4], SCRIPT_FIND_GROUND_Z);
            return 0;
        case COMMAND_IS_CHAR_IN_AREA_3D:
            CollectParameters(8);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (pVehicle)
                LatestCmpFlagResult = pVehicle->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4],
                                                             *(float*)&ScriptParams[5], *(float*)&ScriptParams[6]) != FALSE;
            else
                LatestCmpFlagResult = pPed->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4],
                                                         *(float*)&ScriptParams[5], *(float*)&ScriptParams[6]) != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            if (ScriptParams[7])
            {
                CentreZ = (*(float*)&ScriptParams[3] + *(float*)&ScriptParams[6]) * 0.5f;
                CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[4],
                                                    *(float*)&ScriptParams[5], CentreZ);
            }
            return 0;
        case COMMAND_CREATE_CAR:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            pNewVehicle = CVehicle::CreateCarForScript(ScriptParams[0], CVector(NewX, NewY, NewZ), IsThisAMissionScript);
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pNewVehicle);
            StoreParameters(1);
            return 0;
        case COMMAND_DELETE_CAR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
            {
                CWorld::Remove(pVehicle);
                CWorld::RemoveReferencesToDeletedObject(pVehicle);
                delete pVehicle;
            }
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CAR);
            return 0;
        case COMMAND_CAR_GOTO_COORDINATES:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CAR_WANDER_RANDOMLY:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CAR_SET_IDLE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CAR_COORDINATES:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempCoors = pVehicle->GetPosition();
            ScriptParams[0] = *(int32*)&TempCoors.x;
            ScriptParams[1] = *(int32*)&TempCoors.y;
            ScriptParams[2] = *(int32*)&TempCoors.z;
            StoreParameters(3);
            return 0;
        case COMMAND_SET_CAR_COORDINATES:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            pVehicle->SetCoordsOfScriptCar(NewX, NewY, NewZ, false, true);
            return 0;
        case COMMAND_SET_CAR_CRUISE_SPEED:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            // only a train drives by itself
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                CTrain::SetTrainCruiseSpeed((CTrain*)pVehicle, MIN(*(float*)&ScriptParams[1], pVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f));
            return 0;
        case COMMAND_SET_CAR_DRIVING_STYLE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_MISSION:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CAR_IN_AREA_2D:
            CollectParameters(6);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]))
                LatestCmpFlagResult = true;
            else
                LatestCmpFlagResult = false;
            UpdateCompareFlag(LatestCmpFlagResult);
            if (ScriptParams[5])
                CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3],
                                                    *(float*)&ScriptParams[4], SCRIPT_FIND_GROUND_Z);
            return 0;
        case COMMAND_IS_CAR_IN_AREA_3D:
            CollectParameters(8);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4], *(float*)&ScriptParams[5],
                                       *(float*)&ScriptParams[6]))
                LatestCmpFlagResult = true;
            else
                LatestCmpFlagResult = false;
            UpdateCompareFlag(LatestCmpFlagResult);
            if (ScriptParams[7])
            {
                CentreZ = (*(float*)&ScriptParams[3] + *(float*)&ScriptParams[6]) * 0.5f;
                CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[4],
                                                    *(float*)&ScriptParams[5], CentreZ);
            }
            return 0;
        case COMMAND_PRINT_BIG:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(2);
            CMessages::AddBigMessage(pString, ScriptParams[0], ScriptParams[1] - 1);
            return 0;
        case COMMAND_PRINT:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(2);
            if (!pString || pString[0] != '~' || pString[1] != 'z' || pString[2] != '~' || FrontEndMenuManager.m_PrefsShowSubtitles)
                CMessages::AddMessage(pString, ScriptParams[0], ScriptParams[1]);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_NOW:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(2);
            if (!pString || pString[0] != '~' || pString[1] != 'z' || pString[2] != '~' || FrontEndMenuManager.m_PrefsShowSubtitles)
                CMessages::AddMessageJumpQ(pString, ScriptParams[0], ScriptParams[1]);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_CLEAR_PRINTS:
            CMessages::ClearMessages(false);
            return 0;
        case COMMAND_GET_TIME_OF_DAY:
            ScriptParams[0] = CClock::GetGameClockHours();
            ScriptParams[1] = CClock::GetGameClockMinutes();
            StoreParameters(2);
            return 0;
        case COMMAND_SET_TIME_OF_DAY:
            CollectParameters(2);
            CClock::SetGameClock(ScriptParams[0], ScriptParams[1], 0);
            return 0;
        case COMMAND_GET_MINUTES_TO_TIME_OF_DAY:
            CollectParameters(2);
            ScriptParams[0] = CClock::GetGameClockMinutesUntil(ScriptParams[0], ScriptParams[1]);
            StoreParameters(1);
            return 0;
        case COMMAND_IS_POINT_ON_SCREEN:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            LatestCmpFlagResult = FALSE;
            if (TheCamera.IsSphereVisible(CVector(NewX, NewY, NewZ), *(float*)&ScriptParams[3]))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DEBUG_ON:
            return 0;
        case COMMAND_DEBUG_OFF:
            return 0;
    }
    return -1;
}

void CTheScripts::Init()
{
    int32 Counter, Counter2;
    CScriptConsole::Init();
    CCustomScripts::Shutdown();

    for (Counter = 0; Counter < SIZE_SCRIPT_SPACE; Counter++)
    {
        ScriptSpace[Counter] = 0;
    }

    WipeLocalVariableMemoryForMissionScript();

    pActiveScripts = pIdleScripts = NULL;

    for (Counter = 0; Counter < NUM_SCRIPTS; Counter++)
    {
        ScriptsArray[Counter].Init();
        ScriptsArray[Counter].AddScriptToList(&pIdleScripts);
    }

    MissionCleanUp.Init();
    UpsideDownCars.Init();
    StuckCars.Init();

    ScriptResourceManager.Initialise();

    // no main.scm: the script space stays zeroed for the globals, the scripts come from elsewhere
    StoreVehicleIndex = -1;
    StoreVehicleWasRandom = true;
    OnAMissionFlag = 0;

    for (Counter = 0; Counter < NUM_USED_OBJECTS; Counter++)
    {
        for (Counter2 = 0; Counter2 < USED_OBJECT_NAME_LENGTH; Counter2++)
        {
            UsedObjectArray[Counter].Name[Counter2] = 0;
        }
        UsedObjectArray[Counter].Index = 0;
    }

    FailCurrentMission = 0;

    bMiniGameInProgress = false;
    bDisplayNonMiniGameHelpMessages = true;

    RadarZoomValue = 0;
    RadarShowBlipOnAllLevels = false;
    CHud::bScriptForceDisplayWithCounters = false;
    OnscreenTimer.FreezeTimers = false;
    HideAllFrontEndMapBlips = false;
    bDisplayHud = true;
    fCameraHeadingWhenPlayerIsAttached = 0.0f;
    fCameraHeadingStepWhenPlayerIsAttached = 0.0f;

    bEnableCraneRaise = true;
    bEnableCraneLower = true;
    bEnableCraneRelease = true;

    bDrawCrossHair = SCRIPT_CROSSHAIR_OFF;

    gAllowScriptedFixedCameraCollision = false;

    ForceRandomCarModel = -1;

    bAddNextMessageToPreviousBriefs = true;
    bScriptHasFadedOut = false;

    bDrawOddJobTitleBeforeFade = true;
    bDrawSubtitlesBeforeFade = true;

    for (Counter = 0; Counter < NUM_SCRIPT_SPHERES; Counter++)
    {
        ScriptSphereArray[Counter].bUsed = false;
        ScriptSphereArray[Counter].ReferenceIndex = 1;
        ScriptSphereArray[Counter].UniqueId = 0;
        ScriptSphereArray[Counter].Centre = CVector(0.0f, 0.0f, 0.0f);
        ScriptSphereArray[Counter].Radius = 0.0f;
    }

    for (Counter = 0; Counter < NUM_INTRO_TEXT_LINES; Counter++)
    {
        IntroTextLines[Counter].ScriptTextXScale = INTRO_TEXT_X_SCALE;
        IntroTextLines[Counter].ScriptTextYScale = INTRO_TEXT_Y_SCALE;
        IntroTextLines[Counter].ScriptTextColor = CRGBA(225, 225, 225, 255);
        IntroTextLines[Counter].ScriptTextJustify = false;
        IntroTextLines[Counter].ScriptTextRightJustify = false;
        IntroTextLines[Counter].ScriptTextCentre = false;
        IntroTextLines[Counter].ScriptTextBackgrnd = false;
        IntroTextLines[Counter].ScriptTextBackgrndOnlyText = false;
        IntroTextLines[Counter].ScriptTextWrapX = RsGlobal.screenWidth;
        IntroTextLines[Counter].ScriptTextCentreSize = (float)RsGlobal.screenWidth;
        IntroTextLines[Counter].ScriptTextBackgrndColor = CRGBA(128, 128, 128, 128);
        IntroTextLines[Counter].ScriptTextProportional = true;
        IntroTextLines[Counter].ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
        IntroTextLines[Counter].ScriptTextDropShadow = 2;
        IntroTextLines[Counter].ScriptTextEdge = 0;
        IntroTextLines[Counter].ScriptTextBeforeFade = false;
        IntroTextLines[Counter].ScriptTextFontStyle = FO_FONT_STYLE_STANDARD;
        IntroTextLines[Counter].ScriptTextAtX = 0.0f;
        IntroTextLines[Counter].ScriptTextAtY = 0.0f;
        for (Counter2 = 0; Counter2 < SCRIPT_TEXT_LABEL_LENGTH; Counter2++)
        {
            IntroTextLines[Counter].ScriptTextLabel[Counter2] = 0;
        }
        IntroTextLines[Counter].NumberToInsert1 = -1;
        IntroTextLines[Counter].NumberToInsert2 = -1;
    }

    NumberOfIntroTextLinesThisFrame = 0;

    UseTextCommands = 0;

    bUseMessageFormatting = false;
    MessageCentre = 0;
    MessageWidth = 0;

    for (Counter = 0; Counter < NUM_INTRO_RECTANGLES; Counter++)
    {
        IntroRectangles[Counter].eWindowType = WINDOW_NONE;
        IntroRectangles[Counter].ScriptRectBeforeFade = false;
        IntroRectangles[Counter].ScriptSpriteIndex = -1;
        IntroRectangles[Counter].ScriptRectMinX = 0.0f;
        IntroRectangles[Counter].ScriptRectMinY = 0.0f;
        IntroRectangles[Counter].ScriptRectMaxX = 0.0f;
        IntroRectangles[Counter].ScriptRectMaxY = 0.0f;
        IntroRectangles[Counter].ScriptRectRotation = 0.0f;
        IntroRectangles[Counter].ScriptRectColour = CRGBA(255, 255, 255, 255);
        IntroRectangles[Counter].pTitle[0] = 0;
        IntroRectangles[Counter].nSwirl = SWIRLS_BOTH;
    }

    NumberOfIntroRectanglesThisFrame = 0;

    RemoveScriptTextureDictionary();

    for (Counter = 0; Counter < NUM_BUILDING_SWAPS; Counter++)
    {
        BuildingSwapArray[Counter].pBuilding = NULL;
        BuildingSwapArray[Counter].NewModelIndex = -1;
        BuildingSwapArray[Counter].OldModelIndex = -1;
    }

    for (Counter = 0; Counter < NUM_INVISIBILITY_SETTINGS; Counter++)
    {
        InvisibilitySettingArray[Counter].pEntity = NULL;
    }

    InitialiseAllConnectLodObjects();
    InitialiseSpecialAnimGroupsAttachedToCharModels();

    for (Counter = 0; Counter < NUM_SCRIPT_EFFECT_SYSTEMS; Counter++)
    {
        ScriptEffectSystemArray[Counter].bUsed = false;
        ScriptEffectSystemArray[Counter].ReferenceIndex = 1;
        ScriptEffectSystemArray[Counter].pFXSystem = NULL;
    }

    for (Counter = 0; Counter < NUM_SCRIPT_SEARCHLIGHTS; Counter++)
    {
        ScriptSearchLightArray[Counter].bUsed = false;
        ScriptSearchLightArray[Counter].bClipIfColliding = false;
        ScriptSearchLightArray[Counter].bRenderGroundLight = true;
        ScriptSearchLightArray[Counter].SearchLightState = SEARCHLIGHT_STATIONARY;
        ScriptSearchLightArray[Counter].ReferenceIndex = 1;
        ScriptSearchLightArray[Counter].SearchLightSource.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].SearchLightPointAt.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].Radius = 0.0f;
        ScriptSearchLightArray[Counter].SourceRadius = 0.0f;
        ScriptSearchLightArray[Counter].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].MoveSpeed = 0.0f;
        ScriptSearchLightArray[Counter].pSearchLightSourceEntity = NULL;
        ScriptSearchLightArray[Counter].pSearchLightTargetEntity = NULL;
        ScriptSearchLightArray[Counter].pSearchLightBase = NULL;
        ScriptSearchLightArray[Counter].pSearchLightHousing = NULL;
        ScriptSearchLightArray[Counter].pSearchLightBulb = NULL;
    }

    NumberOfScriptSearchLights = 0;

    for (Counter = 0; Counter < NUM_SCRIPT_CHECKPOINTS; Counter++)
    {
        ScriptCheckpointArray[Counter].bUsed = false;
        ScriptCheckpointArray[Counter].ReferenceIndex = 1;
        ScriptCheckpointArray[Counter].pCheckpoint = NULL;
    }

    NumberOfScriptCheckpoints = 0;

    for (Counter = 0; Counter < NUM_SCRIPT_SEQUENCE_TASKS; Counter++)
    {
        ScriptSequenceTaskArray[Counter].bUsed = false;
        ScriptSequenceTaskArray[Counter].ReferenceIndex = 1;
    }
    CTaskSequences::Init();

    CCustomScripts::Init();
}

int8 CRunningScript::ProcessCommands200To299(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CVehicle* pVehicle2;
    CPlayerInfo* pPlayer;
    CVector TempCoors;
    CPed* pPed;
    CObject* pObj;
    int16 ButtonState;
    float NewX, NewY, NewZ;
    int32 ArrayIndex;
    int32 NewStoreVehicleIndex;
    CVehicle* pOldStoreVehicle;

    switch (CurrCommand)
    {
        case COMMAND_AND_OR:
            CollectParameters(1);
            AndOrState = ScriptParams[0];
            if (AndOrState == 0)
            {
                CmpFlag = FALSE;
            }
            else if (AndOrState >= ANDOR_ALL_MIN && AndOrState <= ANDOR_ALL_MAX)
            {
                CmpFlag = TRUE;
                AndOrState += 1;
            }
            else if (AndOrState >= ANDOR_ANY_MIN && AndOrState <= ANDOR_ANY_MAX)
            {
                CmpFlag = FALSE;
                AndOrState += 1;
            }
            return 0;
        case COMMAND_LAUNCH_MISSION:
        {
            CRunningScript* pNewOne;

            CollectParameters(1);
            pNewOne = CTheScripts::StartNewScript(CTheScripts::GetMainScriptAddress(ScriptParams[0]));
            return 0;
        }
        case COMMAND_MISSION_HAS_FINISHED:
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.Process();
            }
            return 0;
        case COMMAND_STORE_CAR_CHAR_IS_IN:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            NewStoreVehicleIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
            if (NewStoreVehicleIndex != CTheScripts::StoreVehicleIndex)
            {
                if (IsThisAMissionScript)
                {
                    pOldStoreVehicle = CPools::GetVehiclePool().GetAt(CTheScripts::StoreVehicleIndex);
                    if (pOldStoreVehicle)
                    {
                        if (pOldStoreVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE && CTheScripts::StoreVehicleWasRandom)
                        {
                            pOldStoreVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE);
                            pOldStoreVehicle->m_nVehicleFlags.bIsLocked = false;
                            CTheScripts::MissionCleanUp.RemoveEntityFromList(CTheScripts::StoreVehicleIndex, CLEANUP_CAR);
                        }
                    }
                    CTheScripts::StoreVehicleIndex = NewStoreVehicleIndex;
                    switch (pVehicle->GetVehicleCreatedBy())
                    {
                        case RANDOM_VEHICLE:
                            pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE);
                            CTheScripts::StoreVehicleWasRandom = TRUE;
                            CTheScripts::MissionCleanUp.AddEntityToList(CTheScripts::StoreVehicleIndex, CLEANUP_CAR);
                            break;
                        case PARKED_VEHICLE:
                            pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE);
                            CTheScripts::StoreVehicleWasRandom = TRUE;
                            CTheScripts::MissionCleanUp.AddEntityToList(CTheScripts::StoreVehicleIndex, CLEANUP_CAR);
                            break;
                        case MISSION_VEHICLE:
                        case PERMANENT_VEHICLE:
                            CTheScripts::StoreVehicleWasRandom = FALSE;
                            break;
                    }
                }
            }
            ScriptParams[0] = CTheScripts::StoreVehicleIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_IS_CHAR_IN_CAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle2 = pPed->m_pMyVehicle;
            else
                pVehicle2 = NULL;
            if (pVehicle2 && pVehicle2 == pVehicle)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_IN_MODEL:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            if (pVehicle && pVehicle->m_nModelIndex == ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_IN_ANY_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_BUTTON_PRESSED:
            CollectParameters(2);
            if (GetPadState(ScriptParams[0], ScriptParams[1]) && !CPad::GetPad(0)->JustOutOfFrontEnd)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_PAD_STATE:
            CollectParameters(2);
            ButtonState = GetPadState(ScriptParams[0], ScriptParams[1]);
            ScriptParams[0] = ButtonState;
            StoreParameters(1);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_2D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_2D:
        case COMMAND_LOCATE_CHAR_IN_CAR_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_2D:
            LocateCharCommand(CurrCommand);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_2D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_2D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CHAR_2D:
            LocateCharCharCommand(CurrCommand);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D:
            LocateCharCommand(CurrCommand);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CHAR_3D:
            LocateCharCharCommand(CurrCommand);
            return 0;
        case COMMAND_CREATE_OBJECT:
        {
            int32 ModelIndex;

            CollectParameters(4);

            ModelIndex = ScriptParams[0];

            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;

                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            CBaseModelInfo* pModel = CModelInfo::GetModelInfo(ModelIndex);
            pModel->SetAlpha(255);
            CObject* pObject = CObject::Create(ModelIndex, false);
            pObject->ObjectCreatedBy = MISSION_OBJECT;
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            NewZ += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
            pObject->SetPosition(NewX, NewY, NewZ);
            pObject->SetOrientation(0.0f, 0.0f, 0.0f);
            pObject->UpdateRwMatrix();
            pObject->UpdateRwFrame();
            if (pModel->AsLodAtomicModelInfoPtr())
                pObject->SetupBigBuilding();
            CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObject);
            CWorld::Add(pObject);
            ScriptParams[0] = CPools::GetObjectPool().GetIndex(pObject);
            StoreParameters(1);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_OBJECT);
            return 0;
        }
        case COMMAND_DELETE_OBJECT:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (pObj)
            {
                CWorld::Remove(pObj);
                CWorld::RemoveReferencesToDeletedObject(pObj);
                delete pObj;
            }
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
            return 0;
        case COMMAND_ADD_SCORE:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            pPlayer->Score += ScriptParams[1];
            return 0;
        case COMMAND_IS_SCORE_GREATER:
        {
            int32 PlayerScore;

            CollectParameters(2);
            PlayerScore = CWorld::Players[ScriptParams[0]].Score;
            if (PlayerScore > ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_STORE_SCORE:
            CollectParameters(1);
            ScriptParams[0] = CWorld::Players[ScriptParams[0]].Score;
            StoreParameters(1);
            return 0;
        case COMMAND_GIVE_REMOTE_CONTROLLED_CAR_TO_PLAYER:
            return 0;
        case COMMAND_ALTER_WANTED_LEVEL:
            CollectParameters(2);
            FindPlayerWanted(ScriptParams[0])->SetWantedLevel(ScriptParams[1]);
            return 0;
        case COMMAND_ALTER_WANTED_LEVEL_NO_DROP:
            CollectParameters(2);
            if (FindPlayerWanted(ScriptParams[0])->GetWantedLevel() < ScriptParams[1])
                FindPlayerWanted(ScriptParams[0])->SetWantedLevel(ScriptParams[1]);
            return 0;
        case COMMAND_IS_WANTED_LEVEL_GREATER:
            CollectParameters(2);
            if (FindPlayerWanted(ScriptParams[0])->GetWantedLevel() > ScriptParams[1])
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CLEAR_WANTED_LEVEL:
            CollectParameters(1);
            FindPlayerWanted(ScriptParams[0])->SetWantedLevel(0);
            return 0;
        case COMMAND_SET_DEATHARREST_STATE:
            CollectParameters(1);
            DeatharrestCheckEnabled = (ScriptParams[0] == 1);
            return 0;
        case COMMAND_HAS_DEATHARREST_BEEN_EXECUTED:
            if (DoneDeatharrest)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_AMMO_TO_CHAR:
            CollectParameters(3);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->GrantAmmo((eWeaponType)ScriptParams[1], ScriptParams[2]);
            return 0;
        case COMMAND_IS_PLAYER_DEAD:
            CollectParameters(1);
            if (CWorld::Players[ScriptParams[0]].PlayerState == CPlayerInfo::PLAYERSTATE_HASDIED)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_DEAD:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed)
            {
                if (IsPedDead(pPed))
                    LatestCmpFlagResult = TRUE;
                else
                    LatestCmpFlagResult = FALSE;
            }
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CAR_DEAD:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
            {
                if (pVehicle->GetStatus() != STATUS_WRECKED)
                    LatestCmpFlagResult = pVehicle->m_nVehicleFlags.bIsDrowning;
                else
                    LatestCmpFlagResult = TRUE;
            }
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_PLAYER_PRESSING_HORN:
            CollectParameters(1);
            if (CWorld::Players[ScriptParams[0]].pPed->GetPedState() == PED_DRIVING)
            {
                if (CPad::GetPad(ScriptParams[0])->GetHorn())
                    LatestCmpFlagResult = TRUE;
                else
                    LatestCmpFlagResult = FALSE;
            }
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CREATE_CHAR_INSIDE_CAR:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            GetCorrectPedModelIndexForEmergencyServiceType(ScriptParams[1], &ScriptParams[2]);
            // no cop or emergency peds: every type is a civilian one
            pPed = new CCivilianPed((ePedType)ScriptParams[1], ScriptParams[2]);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
            {
                CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
                task.SetIsWarpingPedIntoCar();
                task.ProcessPed(pPed);
            }
            CWorld::Add(pPed);
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
            StoreParameters(1);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
    }
    return -1;
}

int16 CRunningScript::LastCommand;

int8 CRunningScript::ProcessOneCommand()
{
    typedef int8 (CRunningScript::*ScriptFunction)(int32);
    static ScriptFunction processCommandFuncs[] = {
        &CRunningScript::ProcessCommands0To99,      &CRunningScript::ProcessCommands100To199,   &CRunningScript::ProcessCommands200To299,
        &CRunningScript::ProcessCommands300To399,   &CRunningScript::ProcessCommands400To499,   &CRunningScript::ProcessCommands500To599,
        &CRunningScript::ProcessCommands600To699,   &CRunningScript::ProcessCommands700To799,   &CRunningScript::ProcessCommands800To899,
        &CRunningScript::ProcessCommands900To999,   &CRunningScript::ProcessCommands1000To1099, &CRunningScript::ProcessCommands1100To1199,
        &CRunningScript::ProcessCommands1200To1299, &CRunningScript::ProcessCommands1300To1399, &CRunningScript::ProcessCommands1400To1499,
        &CRunningScript::ProcessCommands1500To1599, &CRunningScript::ProcessCommands1600To1699, &CRunningScript::ProcessCommands1700To1799,
        &CRunningScript::ProcessCommands1800To1899, &CRunningScript::ProcessCommands1900To1999, &CRunningScript::ProcessCommands2000To2099,
        &CRunningScript::ProcessCommands2100To2199, &CRunningScript::ProcessCommands2200To2299, &CRunningScript::ProcessCommands2300To2399,
        &CRunningScript::ProcessCommands2400To2499, &CRunningScript::ProcessCommands2500To2599, &CRunningScript::ProcessCommands2600To2699,
    };
    int16 CurrentCommand;
    int8 ReturnValue = -1;
    ScriptFunction fn;

    CurrentCommand = CTheScripts::ReadInt16FromScript(PCPointer);
    NotForLatestExpression = (CurrentCommand & COMMAND_NOT_FLAG) ? TRUE : FALSE;
    CurrentCommand &= COMMAND_ID_MASK;
    LastCommand = CurrentCommand;

    if (CurrentCommand / NUM_COMMANDS_PER_PROCESS_FUNCTION >= (int16)(sizeof(processCommandFuncs) / sizeof(processCommandFuncs[0])))
    {
        // past sa's own: the plugins'
        ReturnValue = CCustomScripts::ProcessCommand(this, CurrentCommand);
        if (ReturnValue >= 0)
            return ReturnValue;
        // nobody's: the arguments can't be skipped, so the script ends
        CommandNotSupported(CurrentCommand);
        PCPointer = CTheScripts::GetMainScriptAddress(0);
        return 0;
    }
    fn = processCommandFuncs[CurrentCommand / NUM_COMMANDS_PER_PROCESS_FUNCTION];
    return (this->*fn)(CurrentCommand);
}

bool CRunningScript::Process()
{
    if (EndOfScriptedCutscenePC)
    {
        if (CPad::GetPad(0)->ButtonCrossJustDown() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetReturnJustDown())
        {
            CHud::m_BigMessage[BIG_MESSAGE_TITLE][0] = 0;
            UpdatePC(EndOfScriptedCutscenePC);
            EndOfScriptedCutscenePC = 0;
            ActivateTime = 0;
        }
    }

    if (IsThisAMissionScript)
        DoDeatharrestCheck();

    if (ThisMustBeTheOnlyMissionRunning && CTheScripts::FailCurrentMission == 1)
    {
        while (StackDepth > 1)
            StackDepth--;

        if (StackDepth == 1)
        {
            PCPointer = PCStack[--StackDepth];
        }
    }

    CTheScripts::ReinitialiseSwitchStatementData();

    if (CTimer::GetTimeInMilliseconds() >= ActivateTime)
    {
        if (!RunGuarded(ProcessCommands, this))
        {
            // a bad handle most likely
            CLog::Print("! script %.8s: opcode %04X crashed, the script ends", ScriptName, LastCommand);
            PCPointer = CTheScripts::GetMainScriptAddress(0);
            ProcessOneCommand();
        }
    }
    return FALSE;
}

void CRunningScript::ProcessCommands(void* pScript)
{
    while (!((CRunningScript*)pScript)->ProcessOneCommand())
        ;
}

void CTheScripts::ClearIntroTextsAndRectangles()
{
    uint16 loop, loop2;

    for (loop = 0; loop < NUM_INTRO_TEXT_LINES; loop++)
    {
        IntroTextLines[loop].ScriptTextXScale = INTRO_TEXT_X_SCALE;
        IntroTextLines[loop].ScriptTextYScale = INTRO_TEXT_Y_SCALE;
        IntroTextLines[loop].ScriptTextColor = CRGBA(225, 225, 225, 255);
        IntroTextLines[loop].ScriptTextJustify = FALSE;
        IntroTextLines[loop].ScriptTextRightJustify = FALSE;
        IntroTextLines[loop].ScriptTextCentre = FALSE;
        IntroTextLines[loop].ScriptTextBackgrnd = FALSE;
        IntroTextLines[loop].ScriptTextBackgrndOnlyText = FALSE;
        IntroTextLines[loop].ScriptTextWrapX = INTRO_TEXT_WRAP_X;
        IntroTextLines[loop].ScriptTextCentreSize = INTRO_TEXT_CENTRE_SIZE;
        IntroTextLines[loop].ScriptTextBackgrndColor = CRGBA(128, 128, 128, 128);
        IntroTextLines[loop].ScriptTextProportional = TRUE;
        IntroTextLines[loop].ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
        IntroTextLines[loop].ScriptTextDropShadow = 2;
        IntroTextLines[loop].ScriptTextEdge = 0;
        IntroTextLines[loop].ScriptTextBeforeFade = FALSE;
        IntroTextLines[loop].ScriptTextFontStyle = FO_FONT_STYLE_STANDARD;
        IntroTextLines[loop].ScriptTextAtX = 0.0f;
        IntroTextLines[loop].ScriptTextAtY = 0.0f;
        for (loop2 = 0; loop2 < SCRIPT_TEXT_LABEL_LENGTH; loop2++)
            IntroTextLines[loop].ScriptTextLabel[loop2] = 0;
        IntroTextLines[loop].NumberToInsert1 = -1;
        IntroTextLines[loop].NumberToInsert2 = -1;
    }
    NumberOfIntroTextLinesThisFrame = 0;

    for (loop = 0; loop < NUM_INTRO_RECTANGLES; loop++)
    {
        IntroRectangles[loop].eWindowType = WINDOW_NONE;
        IntroRectangles[loop].ScriptRectBeforeFade = FALSE;
    }
    NumberOfIntroRectanglesThisFrame = 0;
}

void CTheScripts::Process()
{
    CRunningScript *pCurrent, *pNextOne;
    uint32 TimeStep;

    {
        CPed* pPlayerPed = FindPlayerPed();
        ((int32*)ScriptSpace)[SCRIPT_VAR_PLAYER_CHAR] = 0;
        ((int32*)ScriptSpace)[SCRIPT_VAR_PLAYER_ACTOR] = pPlayerPed ? CPools::GetPedPool().GetIndex(pPlayerPed) : -1;
    }
    CScriptConsole::Process();
    {
        static double TimeStepFraction;
        double Milliseconds = CTimer::GetTimeStepInSecondsNonClipped() * 1000.0 + TimeStepFraction;
        TimeStep = (uint32)Milliseconds;
        TimeStepFraction = Milliseconds - TimeStep;
    }

    UpsideDownCars.UpdateTimers();

    StuckCars.Process();

    MissionCleanUp.CheckIfCollisionHasLoadedForMissionObjects();

    DrawScriptSpheres();

    ProcessAllSearchLights();

    if (FailCurrentMission > 0)
        FailCurrentMission--;

    if (UseTextCommands)
    {
        ClearIntroTextsAndRectangles();

        if (UseTextCommands == 1)
            UseTextCommands = 0;
    }
    CPluginManager::SubmitDraws();

    bool bBreakOutDueToSingleStep = FALSE;

    LocalVariablesForCurrentMission[SCRIPT_TIMERA] += TimeStep;
    LocalVariablesForCurrentMission[SCRIPT_TIMERB] += TimeStep;

    pCurrent = pActiveScripts;

    while (pCurrent && !bBreakOutDueToSingleStep)
    {
        pNextOne = pCurrent->pNext;
        pCurrent->Locals[SCRIPT_TIMERA] += TimeStep;
        pCurrent->Locals[SCRIPT_TIMERB] += TimeStep;

        pCurrent->Process();

        pCurrent = pNextOne;
        if (pCurrent && !pCurrent->bActive)
            break;
    }

    CCustomScripts::Process();
}

void CTheScripts::Shutdown()
{
    CCustomScripts::Shutdown();
    RemoveScriptTextureDictionary();
}

void CRunningScript::CommandNotSupported(int32 CurrCommand)
{
    // once per opcode, the high bit (a negated condition) left out
    static uint8 aReported[0x8000 / 8];
    uint32 Command = CurrCommand & 0x7fff;
    if (aReported[Command / 8] & (1 << (Command % 8)))
        return;
    aReported[Command / 8] |= 1 << (Command % 8);
    CLog::Print("! script %.8s: opcode %04X is not supported", ScriptName, Command);
}
