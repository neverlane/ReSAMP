#include "../Animation/AnimManager.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioZones.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/HudColour.h"
#include "../FrontEnd/MenuSystem.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskPlayer.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Renderer/Font.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/Effects/FxUtils.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "../Renderer/World/PostEffects.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/DamageMgr.h"
#include "../Vehicles/Door.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../World/2dEffect.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Garages.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Native/CarMod.h"
#include "Script.h"

#include <string.h>
#include <utility>

bool IsVecIn2dAngledArea(CVector& vecPos, float TargetX1, float TargetY1, float TargetX2, float TargetY2, float DistanceFrom1To4);
bool IsVecIn3dAngledArea(CVector& vecPos, float TargetX1, float TargetY1, float TargetZ1, float TargetX2, float TargetY2, float TargetZ2, float DistanceFrom1To4);

void CTheScripts::InitialiseSpecialAnimGroup(uint16 ArrayIndex)
{
    ScriptAttachedAnimGroups[ArrayIndex].CharModelIndex = -1;
    ScriptAttachedAnimGroups[ArrayIndex].AnimGroupName[0] = 0;
}

void CTheScripts::InitialiseSpecialAnimGroupsAttachedToCharModels()
{
    uint16 loop;

    for (loop = 0; loop < NUM_ATTACHED_ANIM_GROUPS; loop++)
        InitialiseSpecialAnimGroup(loop);
}

void CTheScripts::AddToListOfSpecialAnimGroupsAttachedToCharModels(int32 modelId, char* pAnimGroupName)
{
    int32 free_index;
    int32 loop;

    for (loop = 0, free_index = -1; loop < NUM_ATTACHED_ANIM_GROUPS; loop++)
    {
        if (ScriptAttachedAnimGroups[loop].CharModelIndex == modelId)
        {
            if (strcmp(ScriptAttachedAnimGroups[loop].AnimGroupName, pAnimGroupName) == 0)
                return;
        }
        else if (ScriptAttachedAnimGroups[loop].CharModelIndex == -1)
            free_index = loop;
    }

    if (free_index != -1)
    {
        ScriptAttachedAnimGroups[free_index].CharModelIndex = modelId;
        strcpy(ScriptAttachedAnimGroups[free_index].AnimGroupName, pAnimGroupName);
    }
}

bool CTheScripts::ScriptAttachAnimGroupToCharModel(int32 PedModelIndex, char* pAnimGroupName)
{
    CBaseModelInfo* pModelInfo;
    pModelInfo = CModelInfo::GetModelInfo(PedModelIndex);
    int32 index1 = pModelInfo->GetAnimFileIndex();
    int32 index2 = CAnimManager::GetAnimationBlockIndex(pAnimGroupName);

    if (index1 == index2)
        return FALSE;

    pModelInfo->SetAnimFile(pAnimGroupName);
    pModelInfo->ConvertAnimFileIndex();
    return TRUE;
}

int8 CRunningScript::ProcessCommands2200To2299(int32 CurrCommand)
{
    CPed* pPed;
    bool LatestCmpFlagResult;
    float NewX, NewY, NewZ;
    float fRadius;
    CVector CentreVec, TempVec, VecDiff;
    CVehicle* pVehicle;
    CPlayerInfo* pPlayer;

    char TextLabel[10];
    char TextLabel1[10];
    char LongTextLabel[16];

    int32* pGlobalVar;
    int32* pLocalVar;

    int32 RowIndex, ColumnIndex, MenuIndex;
    char TextLabel2[10];

    switch (CurrCommand)
    {
        case COMMAND_ENABLE_CRANE_CONTROLS:
            CollectParameters(3);
            if (ScriptParams[0])
                CTheScripts::bEnableCraneRaise = TRUE;
            else
                CTheScripts::bEnableCraneRaise = FALSE;
            if (ScriptParams[1])
                CTheScripts::bEnableCraneLower = TRUE;
            else
                CTheScripts::bEnableCraneLower = FALSE;
            if (ScriptParams[2])
                CTheScripts::bEnableCraneRelease = TRUE;
            else
                CTheScripts::bEnableCraneRelease = FALSE;
            return 0;
        case COMMAND_ALLOCATE_SCRIPT_TO_ATTRACTOR:
            return 0;
        case COMMAND_GET_CLOSEST_ATTRACTOR_WITH_THIS_SCRIPT:
            return 0;
        case COMMAND_IS_PLAYER_IN_POSITION_FOR_CONVERSATION:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_ENABLE_CONVERSATION:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CONVERSATION_STATUS:
            return 0;
        case COMMAND_GET_RANDOM_CHAR_IN_SPHERE_ONLY_DRUGS_BUYERS:
        {
            CollectParameters(4);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_PED_TYPE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pPed->GetPedType();
            StoreParameters(1);
            return 0;
        case COMMAND_TASK_USE_CLOSEST_MAP_ATTRACTOR:
        {
            CollectParameters(6);
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GET_CHAR_MAP_ATTRACTOR_STATUS:
            return 0;
        case COMMAND_PLANE_ATTACK_PLAYER_USING_DOG_FIGHT:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CAN_TRIGGER_GANG_WAR_WHEN_ON_A_MISSION:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CONTROL_MOVABLE_VEHICLE_PART:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ((CAutomobile*)pVehicle)->UpdateMovingCollision(*(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_WINCH_CAN_PICK_VEHICLE_UP:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bWinchCanPickMeUp = TRUE;
            else
                pVehicle->m_nVehicleFlags.bWinchCanPickMeUp = FALSE;
            return 0;
        case COMMAND_OPEN_CAR_DOOR_A_BIT:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            {
                const eDoors DoorId = (eDoors)ScriptParams[1];
                int32 PanelId = CDamageManager::GetCarNodeIndexFromDoor(DoorId);
                if (!((CAutomobile*)pVehicle)->IsDoorMissing(DoorId))
                {
                    if (((CAutomobile*)pVehicle)->m_aCarNodes[PanelId])
                    {
                        float fRatio = *(float*)&ScriptParams[2];
                        ((CAutomobile*)pVehicle)->OpenDoor(NULL, PanelId, DoorId, fRatio, true);
                    }
                }
            }
            return 0;
        case COMMAND_IS_CAR_DOOR_FULLY_OPEN:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            {
                const eDoors DoorId = (eDoors)ScriptParams[1];
                int32 PanelId = CDamageManager::GetCarNodeIndexFromDoor(DoorId);
                LatestCmpFlagResult = pVehicle->IsDoorFullyOpen((uint32)PanelId);
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_SET_ALWAYS_DRAW_3D_MARKERS:
            CollectParameters(1);
            if (ScriptParams[0])
                C3dMarkers::ForceRender(true);
            else
                C3dMarkers::ForceRender(false);
            return 0;
        case COMMAND_STREAM_SCRIPT:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STREAM_SCRIPT_INTERNAL:
            return 0;
        case COMMAND_HAS_STREAMED_SCRIPT_LOADED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_GANG_WARS_TRAINING_MISSION:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_HAS_USED_ENTRY_EXIT:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            fRadius = *(float*)&ScriptParams[3];
            {
                int32 EntryExitID = CEntryExitManager::FindNearestEntryExit(CVector2D(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2]), fRadius, -1);
                CEntryExit* pEntryExit = CEntryExitManager::GetEntryExit(EntryExitID);
                CEntryExit* pSpawnEE = pEntryExit;

                if (pEntryExit->pLink)
                {
                    pSpawnEE = pEntryExit->pLink;
                    pEntryExit->pLink->pLink = pEntryExit;
                }

                pPed->SetAreaCode(pSpawnEE->areacode);
                if (pSpawnEE->areacode == AREA_MAIN_MAP)
                    pPed->m_pLastEntryExit = NULL;
                else
                    pPed->m_pLastEntryExit = pEntryExit;

                if (pPed->IsPlayer())
                {
                    CEntryExitManager::ClearEntryExitStack();
                    CEntryExitManager::AddEntryExitToStack(pEntryExit);
                    // extracol holds the extra colour plus one, 0 for none
                    if (pSpawnEE->extracol <= 0)
                        CTimeCycle::StopExtraColour(false);
                    else
                        CTimeCycle::StartExtraColour(pSpawnEE->extracol - 1, false);
                }
            }
            return 0;
        case COMMAND_DRAW_WINDOW_TEXT:
            return 0;
        case COMMAND_SET_CHAR_MAX_HEALTH:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nMaxHealth = ScriptParams[1];
            return 0;
        case COMMAND_SET_CAR_PITCH:
            return 0;
        case COMMAND_SET_NIGHT_VISION:
            CollectParameters(1);
            {
                bool bSet = ScriptParams[0];
                if (bSet)
                    CPostEffects::ScriptNightVisionSwitch(true);
                else
                    CPostEffects::ScriptNightVisionSwitch(false);
            }
            return 0;
        case COMMAND_SET_INFRARED_VISION:
            CollectParameters(1);
            {
                bool bSet = ScriptParams[0];
                if (bSet)
                    CPostEffects::ScriptInfraredVisionSwitch(true);
                else
                    CPostEffects::ScriptInfraredVisionSwitch(false);
            }
            return 0;
        case COMMAND_SET_ZONE_FOR_GANG_WARS_TRAINING:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_GLOBAL_VAR_BIT_SET_CONST:
        case COMMAND_IS_GLOBAL_VAR_BIT_SET_VAR:
        case COMMAND_IS_GLOBAL_VAR_BIT_SET_LVAR:
        case COMMAND_IS_LOCAL_VAR_BIT_SET_CONST:
        case COMMAND_IS_LOCAL_VAR_BIT_SET_VAR:
        case COMMAND_IS_LOCAL_VAR_BIT_SET_LVAR:
            CollectParameters(2);
            {
                int32 nInt = ScriptParams[0];
                int32 nBit = ScriptParams[1];
                bool bResult = nInt & (1 << nBit);
                UpdateCompareFlag(bResult != 0);
            }
            return 0;
        case COMMAND_SET_GLOBAL_VAR_BIT_CONST:
        case COMMAND_SET_GLOBAL_VAR_BIT_VAR:
        case COMMAND_SET_GLOBAL_VAR_BIT_LVAR:
        {
            int32* pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            int32 nBit = ScriptParams[0];
            *pGlobalVar |= (1 << nBit);
        }
            return 0;
        case COMMAND_SET_LOCAL_VAR_BIT_CONST:
        case COMMAND_SET_LOCAL_VAR_BIT_VAR:
        case COMMAND_SET_LOCAL_VAR_BIT_LVAR:
        {
            int32* pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            int32 nBit = ScriptParams[0];
            *pLocalVar |= (1 << nBit);
        }
            return 0;
        case COMMAND_CLEAR_GLOBAL_VAR_BIT_CONST:
        case COMMAND_CLEAR_GLOBAL_VAR_BIT_VAR:
        case COMMAND_CLEAR_GLOBAL_VAR_BIT_LVAR:
        {
            int32* pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            CollectParameters(1);
            int32 nBit = ScriptParams[0];
            *pGlobalVar &= ~(1 << nBit);
        }
            return 0;
        case COMMAND_CLEAR_LOCAL_VAR_BIT_CONST:
        case COMMAND_CLEAR_LOCAL_VAR_BIT_VAR:
        case COMMAND_CLEAR_LOCAL_VAR_BIT_LVAR:
        {
            int32* pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            CollectParameters(1);
            int32 nBit = ScriptParams[0];
            *pLocalVar &= ~(1 << nBit);
        }
            return 0;
        case COMMAND_SET_CHAR_CAN_BE_KNOCKED_OFF_BIKE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.CantBeKnockedOffBike = ScriptParams[1];
            return 0;
        case COMMAND_SET_CHAR_COORDINATES_DONT_WARP_GANG:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            SetCharCoordinates(pPed, NewX, NewY, NewZ, false, true);
            return 0;
        case COMMAND_ADD_PRICE_MODIFIER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REMOVE_PRICE_MODIFIER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_INIT_ZONE_POPULATION_SETTINGS:
            CTheZones::InitZonesPopulationSettings();
            return 0;
        case COMMAND_EXPLODE_CAR_IN_CUTSCENE_SHAKE_AND_BIT:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetCanBeDamaged(true);
            {
                bool bDontShakeCam = ScriptParams[1] == 0;
                bool bDontSpawnStuff = ScriptParams[2] == 0;
                bool bMakeNoise = ScriptParams[3] != 0;
                pVehicle->BlowUpCarCutSceneNoExtras(bDontShakeCam, bDontSpawnStuff, false, bMakeNoise);
            }
            return 0;
        case COMMAND_PICK_UP_OBJECT_WITH_WINCH:
            return 0;
        case COMMAND_PICK_UP_VEHICLE_WITH_WINCH:
            return 0;
        case COMMAND_PICK_UP_CHAR_WITH_WINCH:
            return 0;
        case COMMAND_STORE_CAR_IN_NEAREST_IMPOUNDING_GARAGE:
            return 0;
        case COMMAND_IS_SKIP_CUTSCENE_BUTTON_PRESSED:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GET_CUTSCENE_OFFSET:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_OBJECT_SCALE:
            CollectParameters(2);
            {
                CObject* pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
                pObject->SetObjectScale(*(float*)&ScriptParams[1]);
            }
            return 0;
        case COMMAND_GET_CURRENT_POPULATION_ZONE_TYPE:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_MENU:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            {
                char pTitle[10];
                pTitle[0] = 0;
                if (StrICmp(TextLabel, "DUMMY") != 0)
                    strcpy(pTitle, TextLabel);

                CollectParameters(7);
                NewX = *(float*)&ScriptParams[0];
                NewY = *(float*)&ScriptParams[1];
                float column_size = *(float*)&ScriptParams[2];
                int32 num_columns = ScriptParams[3];

                bool bInput = ScriptParams[4];
                bool bBorder = ScriptParams[5];

                int32 orientation = ScriptParams[6];

                NewX = NewX * HUD_MULT_X;
                column_size = column_size * HUD_MULT_X;
                NewY = NewY * HUD_MULT_Y;

                ScriptParams[0] = CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, pTitle, NewX, NewY, column_size, num_columns, bInput, bBorder, orientation);
            }
            StoreParameters(1);
            return 0;
        case COMMAND_CONSTANT_INT:
            return 0;
        case COMMAND_SET_MENU_COLUMN_ORIENTATION:
            CollectParameters(3);
            {
                int32 nMenuID = ScriptParams[0];
                int32 nColumn = ScriptParams[1];
                int32 nOrientation = ScriptParams[2];
                CMenuSystem::SetColumnOrientation(nMenuID, nColumn, nOrientation);
            }
            return 0;
        case COMMAND_GET_MENU_ITEM_SELECTED:
            CollectParameters(1);
            {
                int32 nMenuID = ScriptParams[0];
                ScriptParams[0] = CMenuSystem::CheckForSelected(nMenuID);
            }
            StoreParameters(1);
            return 0;
        case COMMAND_GET_MENU_ITEM_ACCEPTED:
            CollectParameters(1);
            {
                int32 nMenuID = ScriptParams[0];
                ScriptParams[0] = CMenuSystem::CheckForAccept(nMenuID);
            }
            StoreParameters(1);
            return 0;
        case COMMAND_ACTIVATE_MENU_ITEM:
            CollectParameters(3);
            {
                int32 nMenuID = ScriptParams[0];
                int32 nItemNum = ScriptParams[1];
                bool bActivate = ScriptParams[2];
                CMenuSystem::ActivateOneItem(nMenuID, nItemNum, bActivate);
            }
            return 0;
        case COMMAND_DELETE_MENU:
            CollectParameters(1);
            {
                int32 nMenuID = ScriptParams[0];
                CMenuSystem::SwitchOffMenu(nMenuID);
            }
            return 0;
        case COMMAND_SET_MENU_COLUMN:
            CollectParameters(2);
            {
                int32 nMenuID = ScriptParams[0];
                int32 nColumn = ScriptParams[1];

                char pText[10];
                pText[0] = 0;
                ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
                if (StrICmp(TextLabel, "DUMMY") != 0)
                    strcpy(pText, TextLabel);

                char pText2[10];
                pText2[0] = 0;
                ReadTextLabelFromScript(TextLabel1, SCRIPT_TEXT_LABEL_LENGTH);
                if (StrICmp(TextLabel1, "DUMMY") != 0)
                    strcpy(pText2, TextLabel1);

                const int num_optional_labels = 11;
                char aTextLabels[num_optional_labels][10];
                for (uint32 i = 0; i < num_optional_labels; i++)
                    aTextLabels[i][0] = 0;
                for (uint32 i = 0; i < num_optional_labels; i++)
                {
                    ReadTextLabelFromScript(TextLabel2, SCRIPT_TEXT_LABEL_LENGTH);
                    if (StrICmp(TextLabel2, "DUMMY") != 0)
                        strcpy(aTextLabels[i], TextLabel2);
                }

                CMenuSystem::InsertItems(nMenuID, nColumn, pText, pText2, aTextLabels[0], aTextLabels[1], aTextLabels[2], aTextLabels[3], aTextLabels[4], aTextLabels[5],
                                         aTextLabels[6], aTextLabels[7], aTextLabels[8], aTextLabels[9], aTextLabels[10]);
            }
            return 0;
        case COMMAND_SET_BLIP_ENTRY_EXIT:
            CollectParameters(4);
            fRadius = *(float*)&ScriptParams[3];
            {
                int32 blipId = ScriptParams[0];
                int32 EntryExitID = CEntryExitManager::FindNearestEntryExit(CVector2D(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2]), fRadius, 0);
                CEntryExit* pEntryExit = CEntryExitManager::GetEntryExit(EntryExitID);
                CRadar::SetBlipEntryExit(blipId, pEntryExit);
            }
            return 0;
        case COMMAND_SWITCH_DEATH_PENALTIES:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_ARREST_PENALTIES:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_EXTRA_HOSPITAL_RESTART_POINT:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_EXTRA_POLICE_STATION_RESTART_POINT:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FIND_NUMBER_TAGS_TAGGED:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_TERRITORY_UNDER_CONTROL_PERCENTAGE:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_OBJECT_IN_ANGLED_AREA_2D:
        case COMMAND_IS_OBJECT_IN_ANGLED_AREA_3D:
            ObjectInAngledAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_GET_RANDOM_CHAR_IN_SPHERE_NO_BRAIN:
        {
            CollectParameters(4);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLANE_UNDERCARRIAGE_UP:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                ((CPlane*)pVehicle)->SetGearUp();
            else
                ((CPlane*)pVehicle)->SetGearDown();
            return 0;
        case COMMAND_DISABLE_ALL_ENTRY_EXITS:
            CollectParameters(1);
            CEntryExitManager::DisableAllEntryExits(ScriptParams[0]);
            return 0;
        case COMMAND_ATTACH_ANIMS_TO_MODEL:
            CollectParameters(1);
            {
                int32 modelId = ScriptParams[0];
                ReadTextLabelFromScript(TextLabel1, SCRIPT_TEXT_LABEL_LENGTH);
                if (modelId < 0)
                    modelId = CTheScripts::UsedObjectArray[-modelId].Index;
                CTheScripts::ScriptAttachAnimGroupToCharModel(modelId, TextLabel1);
                CTheScripts::AddToListOfSpecialAnimGroupsAttachedToCharModels(modelId, TextLabel1);
            }
            return 0;
        case COMMAND_SET_OBJECT_AS_STEALABLE:
            CollectParameters(2);
            {
                CObject* pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
                if (ScriptParams[1])
                    pObject->m_nObjectFlags.bIsStealable = TRUE;
                else
                    pObject->m_nObjectFlags.bIsStealable = FALSE;
            }
            return 0;
        case COMMAND_SET_CREATE_RANDOM_GANG_MEMBERS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ADD_SPARKS:
            CollectParameters(7);
            CentreVec.x = *(float*)&ScriptParams[0];
            CentreVec.y = *(float*)&ScriptParams[1];
            CentreVec.z = *(float*)&ScriptParams[2];
            TempVec.x = *(float*)&ScriptParams[3];
            TempVec.y = *(float*)&ScriptParams[4];
            TempVec.z = *(float*)&ScriptParams[5];
            {
                int32 nSparks = ScriptParams[6];
                CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
                CVector sparkDir = TempVec;
                float sparkSpeed = sparkDir.NormaliseAndMag();
                g_fx.AddSparks(CentreVec, sparkDir, sparkSpeed, nSparks, vecMoveSpeed, true, 0.4f, 1.0f);
            }
            return 0;
        case COMMAND_GET_VEHICLE_CLASS:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_CONVERSATION_FOR_CHAR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_MENU_ITEM_WITH_NUMBER:
        case COMMAND_SET_MENU_ITEM_WITH_2_NUMBERS:
            CollectParameters(3);
            MenuIndex = ScriptParams[0];
            ColumnIndex = ScriptParams[1];
            RowIndex = ScriptParams[2];
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            char pLabel[10];
            strcpy(pLabel, TextLabel);

            if (CurrCommand == COMMAND_SET_MENU_ITEM_WITH_NUMBER)
            {
                CollectParameters(1);
                CMenuSystem::InsertOneMenuItemWithNumber(MenuIndex, ColumnIndex, RowIndex, pLabel, ScriptParams[0], -1);
            }
            else if (CurrCommand == COMMAND_SET_MENU_ITEM_WITH_2_NUMBERS)
            {
                CollectParameters(2);
                CMenuSystem::InsertOneMenuItemWithNumber(MenuIndex, ColumnIndex, RowIndex, pLabel, ScriptParams[0], ScriptParams[1]);
            }
            return 0;
        case COMMAND_APPEND_TO_NEXT_CUTSCENE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NAME_OF_INFO_ZONE:
            CollectParameters(3);
            TempVec.x = *(float*)&ScriptParams[0];
            TempVec.y = *(float*)&ScriptParams[1];
            TempVec.z = *(float*)&ScriptParams[2];
            {
                CZone* pZone = CTheZones::FindSmallestZoneForPosition(&TempVec, true);
                pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
                strncpy((char*)pGlobalVar, (char*)&pZone->InfoLabel, SCRIPT_TEXT_LABEL_LENGTH);
            }
            return 0;
        case COMMAND_VEHICLE_CAN_BE_TARGETTED_BY_HS_MISSILE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bVehicleCanBeTargettedByHS = TRUE;
            else
                pVehicle->m_nVehicleFlags.bVehicleCanBeTargettedByHS = FALSE;
            return 0;
        case COMMAND_SET_FREEBIES_IN_VEHICLE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bFreebies = TRUE;
            else
                pVehicle->m_nVehicleFlags.bFreebies = FALSE;
            return 0;
        case COMMAND_SET_SCRIPT_LIMIT_TO_GANG_SIZE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_MAKE_PLAYER_GANG_DISAPPEAR:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_MAKE_PLAYER_GANG_REAPPEAR:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CLOTHES_ITEM:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            {
                int32 clothesId = ScriptParams[1];
                int32 modelId = CClothes::GetTextureDependency(clothesId);
                ScriptParams[0] = pPlayer->PlayerPedData.m_pClothes->GetTexture(clothesId);
                ScriptParams[1] = pPlayer->PlayerPedData.m_pClothes->GetModel(modelId);
            }
            StoreParameters(2);
            return 0;
        case COMMAND_SHOW_UPDATE_STATS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_VAR_TEXT_LABEL16_EQUAL_TO_TEXT_LABEL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            ReadTextLabelFromScript(LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH);
            LatestCmpFlagResult = FALSE;
            if (strncmp((char*)pGlobalVar, LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH) == 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_LVAR_TEXT_LABEL16_EQUAL_TO_TEXT_LABEL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            ReadTextLabelFromScript(LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH);
            LatestCmpFlagResult = FALSE;
            if (strncmp((char*)pLocalVar, LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH) == 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_COORD_BLIP_APPEARANCE:
            CollectParameters(2);
            CRadar::SetCoordBlipAppearance(ScriptParams[0], ScriptParams[1]);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands2300To2399(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    float NewX, NewY, NewZ;
    float fRadius;

    int32 ModelIndex;

    CVector TempVec, CentreVec;

    CObject* pObject;
    CPed* pPed;
    CVehicle* pVehicle;

    CPlayerInfo* pPlayer;

    char TextLabel[10];

    char* pGlobalVar;

    switch (CurrCommand)
    {
        case COMMAND_GET_MENU_POSITION:
            return 0;
        case COMMAND_SET_HEATHAZE_EFFECT:
            CollectParameters(1);
            CPostEffects::ScriptHeatHazeFXSwitch(ScriptParams[0]);
            return 0;
        case COMMAND_IS_HELP_MESSAGE_BEING_DISPLAYED:
            UpdateCompareFlag(CHud::HelpMessageShown());
            return 0;
        case COMMAND_HAS_OBJECT_BEEN_DAMAGED_BY_WEAPON:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pObject)
            {
                if (ScriptParams[1] == WEAPONTYPE_ANYMELEE || ScriptParams[1] == WEAPONTYPE_ANYWEAPON)
                {
                    if (CTheScripts::CheckDamagedWeaponType(pObject->LastDamagedWeaponType, ScriptParams[1]))
                        LatestCmpFlagResult = TRUE;
                }
                else if (pObject->LastDamagedWeaponType == ScriptParams[1])
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CLEAR_OBJECT_LAST_WEAPON_DAMAGE:
            CollectParameters(1);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (pObject)
                pObject->LastDamagedWeaponType = -1;
            return 0;
        case COMMAND_SET_PLAYER_JUMP_BUTTON:
            CollectParameters(2);
            if (ScriptParams[1])
                CPad::GetPad(ScriptParams[0])->bDisablePlayerJump = FALSE;
            else
                CPad::GetPad(ScriptParams[0])->bDisablePlayerJump = TRUE;
            return 0;
        case COMMAND_SET_OBJECT_BEEN_PHOTOGRAPHED_FLAG:
            return 0;
        case COMMAND_SET_CHAR_BEEN_PHOTOGRAPHED_FLAG:
            return 0;
        case COMMAND_GET_HUD_COLOUR:
            CollectParameters(1);
            {
                CRGBA rgba = HudColour.GetRGBA(ScriptParams[0]);
                ScriptParams[0] = rgba.red;
                ScriptParams[1] = rgba.green;
                ScriptParams[2] = rgba.blue;
                ScriptParams[3] = rgba.alpha;
            }
            StoreParameters(4);
            return 0;
        case COMMAND_LOCK_DOOR:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObject->LockDoor();
            else
            {
                pObject->m_nPhysicalFlags.bInfiniteMass = false;
                pObject->m_nPhysicalFlags.bInfiniteMassFixed = false;
                pObject->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                pObject->SetIsStatic(true);
            }
            return 0;
        case COMMAND_SET_OBJECT_MASS:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pObject->SetMass(*(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_GET_OBJECT_MASS:
            CollectParameters(1);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            *(float*)&ScriptParams[0] = pObject->GetMass();
            StoreParameters(1);
            return 0;
        case COMMAND_SET_OBJECT_TURN_MASS:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pObject->SetTurnMass(*(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_GET_OBJECT_TURN_MASS:
            CollectParameters(1);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            *(float*)&ScriptParams[0] = pObject->GetTurnMass();
            StoreParameters(1);
            return 0;
        case COMMAND_IS_PLAYBACK_FOR_CAR_PAUSED:
            return 0;
        case COMMAND_TRIGGER_PED_BOUNCE:
            return 0;
        case COMMAND_SET_SPECIFIC_ZONE_TO_TRIGGER_GANG_WAR:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_SPECIFIC_ZONES_TO_TRIGGER_GANG_WAR:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_ACTIVE_MENU_ITEM:
            CollectParameters(2);
            {
                int8 MenuIndex = ScriptParams[0];
                int8 ItemIndex = ScriptParams[1];
                CMenuSystem::SetActiveMenuItem(MenuIndex, ItemIndex);
            }
            return 0;
        case COMMAND_MARK_STREAMED_SCRIPT_AS_NO_LONGER_NEEDED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REMOVE_STREAMED_SCRIPT:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REGISTER_STREAMED_SCRIPT:
            return 0;
        case COMMAND_SET_MESSAGE_FORMATTING:
            CollectParameters(3);
            if (ScriptParams[0])
                CTheScripts::bUseMessageFormatting = TRUE;
            else
                CTheScripts::bUseMessageFormatting = FALSE;
            CTheScripts::MessageCentre = ScriptParams[1];
            CTheScripts::MessageWidth = ScriptParams[2];
            return 0;
        case COMMAND_START_NEW_STREAMED_SCRIPT:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REGISTER_STREAMED_SCRIPT_INTERNAL:
            CollectParameters(1);
            return 0;
        case COMMAND_SET_WEATHER_TO_APPROPRIATE_TYPE_NOW:
            CWeather::SetWeatherToAppropriateTypeNow();
            return 0;
        case COMMAND_WINCH_CAN_PICK_OBJECT_UP:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObject->m_nObjectFlags.bWinchCanPickMeUp = TRUE;
            else
                pObject->m_nObjectFlags.bWinchCanPickMeUp = FALSE;
            return 0;
        case COMMAND_SWITCH_AUDIO_ZONE:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            CAudioZones::SwitchAudioZone(TextLabel, ScriptParams[0]);
            return 0;
        case COMMAND_SET_CAR_ENGINE_ON:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetEngineOn(ScriptParams[1]);
            return 0;
        case COMMAND_SET_CAR_LIGHTS_ON:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_nVehicleFlags.bLightsOn = ScriptParams[1] != 0;
            return 0;
        case COMMAND_GET_LATEST_CONSOLE_COMMAND:
        {
            int32* pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        }
            return 0;
        case COMMAND_RESET_LATEST_CONSOLE_COMMAND:
            return 0;
        case COMMAND_GET_USER_OF_CLOSEST_MAP_ATTRACTOR:
        {
            CollectParameters(5);
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_ROADS_BACK_TO_ORIGINAL:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_PED_ROADS_BACK_TO_ORIGINAL:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_PLANE_UNDERCARRIAGE_POSITION:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            *(float*)&ScriptParams[0] = ((CPlane*)pVehicle)->m_fLGearAngle;
            StoreParameters(1);
            return 0;
        case COMMAND_CAMERA_SET_VECTOR_TRACK:
            CollectParameters(8);
            {
                float FromX, FromY, FromZ;
                float ToX, ToY, ToZ;
                FromX = *(float*)&ScriptParams[0];
                FromY = *(float*)&ScriptParams[1];
                FromZ = *(float*)&ScriptParams[2];
                ToX = *(float*)&ScriptParams[3];
                ToY = *(float*)&ScriptParams[4];
                ToZ = *(float*)&ScriptParams[5];

                CVector ToVector(ToX, ToY, ToZ);
                CVector FromVector(FromX, FromY, FromZ);

                TheCamera.VectorTrackLinear(&ToVector, &FromVector, ScriptParams[6], ScriptParams[7]);
            }
            return 0;
        case COMMAND_CAMERA_SET_SHAKE_SIMULATION:
            return 0;
        case COMMAND_CAMERA_SET_LERP_FOV:
            CollectParameters(4);
            {
                float fFrom, fTo;
                fFrom = *(float*)&ScriptParams[0];
                fTo = *(float*)&ScriptParams[1];

                TheCamera.LerpFOV(fFrom, fTo, ScriptParams[2], ScriptParams[3]);
            }
            return 0;
        case COMMAND_SWITCH_AMBIENT_PLANES:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_DARKNESS_EFFECT:
            CollectParameters(2);
            // cut, does nothing
            return 0;
        case COMMAND_CAMERA_RESET_NEW_SCRIPTABLES:
            TheCamera.InitialiseScriptableComponents();
            return 0;
        case COMMAND_GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ALLOCATE_STREAMED_SCRIPT_TO_PED_GENERATOR:
            return 0;
        case COMMAND_ALLOCATE_STREAMED_SCRIPT_TO_RANDOM_PED:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ALLOCATE_STREAMED_SCRIPT_TO_OBJECT:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLAYER_CAN_BE_DAMAGED:
            return 0;
        case COMMAND_GET_GROUP_MEMBER:
        {
            CollectParameters(2);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_PLAYERS_GANG_IN_CAR_ACTIVE:
            return 0;
        case COMMAND_SET_PLAYERS_GANG_IN_CAR_ACTIVE:
            return 0;
        case COMMAND_GET_WATER_HEIGHT_AT_COORDS:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            if (ScriptParams[2])
            {
                if (CWaterLevel::GetWaterLevel(NewX, NewY, 0.0f, &NewZ, true, NULL) == false)
                    NewZ = -1000.0f;
            }
            else
            {
                if (CWaterLevel::GetWaterLevelNoWaves(NewX, NewY, 0.0f, &NewZ, NULL, NULL) == false)
                    NewZ = -1000.0f;
            }
            *(float*)&ScriptParams[0] = NewZ;
            StoreParameters(1);
            return 0;
        case COMMAND_CAMERA_PERSIST_TRACK:
            CollectParameters(1);
            TheCamera.PersistLookAt(ScriptParams[0]);
            return 0;
        case COMMAND_CAMERA_PERSIST_POS:
            CollectParameters(1);
            TheCamera.PersistPosition(ScriptParams[0]);
            return 0;
        case COMMAND_CAMERA_PERSIST_FOV:
            CollectParameters(1);
            TheCamera.PersistFOV(ScriptParams[0]);
            return 0;
        case COMMAND_CAMERA_IS_FOV_RUNNING:
            return 0;
        case COMMAND_CAMERA_IS_VECTOR_MOVE_RUNNING:
            UpdateCompareFlag(TheCamera.IsCamMoveScriptRunning());
            return 0;
        case COMMAND_CAMERA_IS_VECTOR_TRACK_RUNNING:
            UpdateCompareFlag(TheCamera.IsCamTrackScriptRunning());
            return 0;
        case COMMAND_CAMERA_IS_SHAKE_RUNNING:
            return 0;
        case COMMAND_CAMERA_SET_VECTOR_MOVE:
            CollectParameters(8);
            {
                float FromX, FromY, FromZ;
                float ToX, ToY, ToZ;
                FromX = *(float*)&ScriptParams[0];
                FromY = *(float*)&ScriptParams[1];
                FromZ = *(float*)&ScriptParams[2];
                ToX = *(float*)&ScriptParams[3];
                ToY = *(float*)&ScriptParams[4];
                ToZ = *(float*)&ScriptParams[5];

                CVector ToVector(ToX, ToY, ToZ);
                CVector FromVector(FromX, FromY, FromZ);

                float fTime = ScriptParams[6];

                TheCamera.VectorMoveLinear(&ToVector, &FromVector, fTime, ScriptParams[7]);
            }
            return 0;
        case COMMAND_DRAW_WINDOW:
            CollectParameters(4);
            {
                float fPosXTop = *(float*)&ScriptParams[0];
                float fPosYTop = *(float*)&ScriptParams[1];

                float fPosXBottom = *(float*)&ScriptParams[2];
                float fPosYBottom = *(float*)&ScriptParams[3];

                ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);

                char pTitle[10];
                pTitle[0] = 0;
                if (StrICmp(TextLabel, "DUMMY") != 0)
                    strcpy(pTitle, TextLabel);

                CollectParameters(1);

                int32 nSwirl = ScriptParams[0];

                fPosXTop = fPosXTop * HUD_MULT_X;
                fPosXBottom = fPosXBottom * HUD_MULT_X;
                fPosYTop = fPosYTop * HUD_MULT_Y;
                fPosYBottom = fPosYBottom * HUD_MULT_Y;

                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType = WINDOW_HEADER_NO_TEXT;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex = -1;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX = fPosXTop;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY = fPosYTop;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX = fPosXBottom;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY = fPosYBottom;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation = 0.0f;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour = CRGBA(0, 0, 0, 190);
                strcpy(CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle, pTitle);
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pMessage[0] = 0;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].nAlignment = FO_LEFT;
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].nSwirl = nSwirl;

                CTheScripts::NumberOfIntroRectanglesThisFrame++;
            }
            return 0;
        case COMMAND_CLEAR_ALL_QUEUED_DIALOGUE:
            return 0;
        case COMMAND_ATTACH_CAR_TO_OBJECT:
            CollectParameters(8);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            CentreVec.x = *(float*)&ScriptParams[2];
            CentreVec.y = *(float*)&ScriptParams[3];
            CentreVec.z = *(float*)&ScriptParams[4];
            TempVec.x = DEGTORAD(*(float*)&ScriptParams[5]);
            TempVec.y = DEGTORAD(*(float*)&ScriptParams[6]);
            TempVec.z = DEGTORAD(*(float*)&ScriptParams[7]);
            pVehicle->AttachEntityToEntity(pObject, CentreVec, TempVec);
            return 0;
        case COMMAND_SET_GARAGE_RESPRAY_FREE:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            {
                int32 GarageIndex = CGarages::FindGarageIndex(TextLabel);
                if (GarageIndex >= 0)
                    CGarages::aGarages[GarageIndex].Flags.bFreeResprays = ScriptParams[0] != 0;
            }
            return 0;
        case COMMAND_SET_CHAR_BULLETPROOF_VEST:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bHasBulletProofVest = (bool)ScriptParams[1];
            return 0;
        case COMMAND_SET_ONSCREEN_COUNTER_COLOUR:
            return 0;
        case COMMAND_SET_CINEMA_CAMERA:
            CollectParameters(1);
            TheCamera.ForceCinemaCam(ScriptParams[0]);
            return 0;
        case COMMAND_SET_CHAR_FIRE_DAMAGE_MULTIPLIER:
            CollectParameters(2);
            return 0;
        case COMMAND_IS_FIRE_BUTTON_PRESSED:
            return 0;
        case COMMAND_SET_GROUP_FOLLOW_STATUS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_SEARCHLIGHT_CLIP_IF_COLLIDING:
            CollectParameters(2);
            {
                int32 ActualSearchlightIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEARCHLIGHT);
                if (ActualSearchlightIndex >= 0)
                {
                    if (ScriptParams[1])
                        CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex].bClipIfColliding = TRUE;
                    else
                        CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex].bClipIfColliding = FALSE;
                }
            }
            return 0;
        case COMMAND_HAS_PLAYER_BOUGHT_ITEM:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_CAMERA_BEHIND_CHAR:
            return 0;
        case COMMAND_SET_CAMERA_IN_FRONT_OF_CHAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            TheCamera.SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(pPed);
            return 0;
        case COMMAND_GET_PLAYER_MAX_ARMOUR:
            CollectParameters(1);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            ScriptParams[0] = pPlayer->MaxArmour;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_USES_UPPERBODY_DAMAGE_ANIMS_ONLY:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly = (bool)ScriptParams[1];
            return 0;
        case COMMAND_SET_CHAR_SAY_CONTEXT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pPed->Say(ScriptParams[1], 0, 1.0f, false, false, false);
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_EXPLOSION_VARIABLE_SHAKE:
            CollectParameters(5);
            CentreVec.x = *(float*)&ScriptParams[0];
            CentreVec.y = *(float*)&ScriptParams[1];
            CentreVec.z = *(float*)&ScriptParams[2];
            fRadius = *(float*)&ScriptParams[4];
            CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ScriptParams[3], CentreVec, 0, true, fRadius, false);
            return 0;
        case COMMAND_ATTACH_MISSION_AUDIO_TO_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            AudioEngine.AttachMissionAudioToPed(ScriptParams[0] - 1, pPed);
            return 0;
        case COMMAND_UPDATE_PICKUP_MONEY_PER_DAY:
            CollectParameters(2);
            CPickups::UpdateMoneyPerDay(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_GET_NAME_OF_ENTRY_EXIT_CHAR_USED:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pGlobalVar = (char*)GetPointerToScriptVariable(SCOPE_GLOBAL);
            if (pPed->m_pLastEntryExit)
                strcpy(pGlobalVar, pPed->m_pLastEntryExit->cTitle);
            else
                pGlobalVar[0] = 0;
            return 0;
        case COMMAND_GET_POSITION_OF_ENTRY_EXIT_CHAR_USED:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                CVector vTemp(0.0f, 0.0f, 0.0f);
                float fHeading = 0.0f;
                if (pPed->m_pLastEntryExit)
                {
                    if (pPed->m_pLastEntryExit->pLink)
                    {
                        vTemp.x = pPed->m_pLastEntryExit->spawnx;
                        vTemp.y = pPed->m_pLastEntryExit->spawny;
                        vTemp.z = pPed->m_pLastEntryExit->spawnz;
                        fHeading = DEGTORAD(pPed->m_pLastEntryExit->spawnrot);
                    }
                    else
                    {
                        pPed->m_pLastEntryExit->GetCentre(vTemp);
                    }
                    ScriptParams[0] = *(int32*)&vTemp.x;
                    ScriptParams[1] = *(int32*)&vTemp.y;
                    ScriptParams[2] = *(int32*)&vTemp.z;
                    ScriptParams[3] = *(int32*)&fHeading;
                }
            }
            StoreParameters(4);
            return 0;
        case COMMAND_IS_CHAR_TALKING:
            CollectParameters(1);
            // ped speech is cut, nobody talks
            UpdateCompareFlag(false);
            return 0;
        case COMMAND_DISABLE_CHAR_SPEECH:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ENABLE_CHAR_SPEECH:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_UP_SKIP:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_SKIP:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PRELOAD_BEAT_TRACK:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_BEAT_TRACK_STATUS:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLAY_BEAT_TRACK:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STOP_BEAT_TRACK:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FIND_MAX_NUMBER_OF_GROUP_MEMBERS:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_VEHICLE_DOES_PROVIDE_COVER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_nVehicleFlags.bDoesProvideCover = ScriptParams[1] != 0;
            return 0;
        case COMMAND_CREATE_SNAPSHOT_PICKUP:
        case COMMAND_CREATE_HORSESHOE_PICKUP:
        case COMMAND_CREATE_OYSTER_PICKUP:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            {
                int32 PickUpType;
                switch (CurrCommand)
                {
                    case COMMAND_CREATE_SNAPSHOT_PICKUP:
                        ModelIndex = MODEL_CAMERAPICKUP;
                        PickUpType = PICKUP_SNAPSHOT;
                        CStats::IncrementStat(TOTAL_SNAPSHOTS, 1.0f);
                        break;
                    case COMMAND_CREATE_HORSESHOE_PICKUP:
                        ModelIndex = MODEL_CJ_HORSE_SHOE;
                        PickUpType = PICKUP_ONCE;
                        CStats::IncrementStat(TOTAL_HORSESHOES, 1.0f);
                        break;
                    default:
                        ModelIndex = MODEL_CJ_OYSTER;
                        PickUpType = PICKUP_ONCE;
                        CStats::IncrementStat(TOTAL_OYSTERS, 1.0f);
                        break;
                }

                if (NewZ <= SCRIPT_FIND_GROUND_Z)
                    NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;

                int32 PickupIndex = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), ModelIndex, PickUpType, 0, 0, false, NULL);
                ScriptParams[0] = PickupIndex;
            }
            StoreParameters(1);
            return 0;
        case COMMAND_HAS_OBJECT_BEEN_UPROOTED:
            CollectParameters(1);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (pObject->GetIsStatic())
                LatestCmpFlagResult = FALSE;
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_SMOKE_PARTICLE:
            CollectParameters(12);
            CentreVec.x = *(float*)&ScriptParams[0];
            CentreVec.y = *(float*)&ScriptParams[1];
            CentreVec.z = *(float*)&ScriptParams[2];

            TempVec.x = *(float*)&ScriptParams[3];
            TempVec.y = *(float*)&ScriptParams[4];
            TempVec.z = *(float*)&ScriptParams[5];
            {
                float r = *(float*)&ScriptParams[6];
                float g = *(float*)&ScriptParams[7];
                float b = *(float*)&ScriptParams[8];
                float a = *(float*)&ScriptParams[9];
                float size = *(float*)&ScriptParams[10];
                float life = *(float*)&ScriptParams[11];

                FxPrtMult_c fxMults(r, g, b, a, size, 1.0f, life);
                g_fx.m_fxSysSmokeHuge->AddParticle((rw::V3d*)&CentreVec, (rw::V3d*)&TempVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
            }
            return 0;
        case COMMAND_IS_CHAR_STUCK_UNDER_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            UpdateCompareFlag(pPed->m_nPedFlags.bStuckUnderCar);
            return 0;
        case COMMAND_CONTROL_CAR_DOOR:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            {
                const eDoors iDoor = (eDoors)ScriptParams[1];
                const uint32 nStatus = ScriptParams[2];
                const float fAngleRatio = ScriptParams[3];

                if (iDoor < MAX_DOORS)
                {
                    if (fAngleRatio >= 0.0f)
                        ((CAutomobile*)pVehicle)->Door[iDoor].Open(fAngleRatio);
                    ((CAutomobile*)pVehicle)->Damage.SetDoorStatus(iDoor, nStatus);
                    ((CAutomobile*)pVehicle)->SetDoorDamage(iDoor, false);
                }
                else
                {
                    if (fAngleRatio >= 0.0f)
                        ((CAutomobile*)pVehicle)->ChassisDoor.Open(fAngleRatio);
                    ((CAutomobile*)pVehicle)->ChassisDoor.m_nDoorState = nStatus;
                }
            }
            return 0;
        case COMMAND_GET_DOOR_ANGLE_RATIO:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            {
                const eDoors iDoor = (eDoors)ScriptParams[1];
                if (iDoor < MAX_DOORS)
                    *(float*)&ScriptParams[0] = ((CAutomobile*)pVehicle)->Door[iDoor].RetDoorAngle();
                else
                    *(float*)&ScriptParams[0] = ((CAutomobile*)pVehicle)->ChassisDoor.RetDoorAngle();
            }
            StoreParameters(1);
            return 0;
    }
    return -1;
}

bool IsVecIn2dAngledArea(CVector& vecPos, float TargetX1, float TargetY1, float TargetX2, float TargetY2, float DistanceFrom1To4)
{
    float RadiansBetweenFirstTwoPoints = CGeneral::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    float RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    float TargetX3 = (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4)) + TargetX2;
    float TargetY3 = (DistanceFrom1To4 * -CMaths::Cos(RadiansBetweenPoints1and4)) + TargetY2;

    float TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    float TargetY4 = TargetY1 + (DistanceFrom1To4 * -CMaths::Cos(RadiansBetweenPoints1and4));

    CVector2D vec1To2(TargetX2 - TargetX1, TargetY2 - TargetY1);
    CVector2D vec1To4(TargetX4 - TargetX1, TargetY4 - TargetY1);

    float DistanceFrom1To2 = vec1To2.Magnitude();
    float DistanceFrom1To4Test = vec1To4.Magnitude();

    CVector2D vec1ToPos(vecPos.x - TargetX1, vecPos.y - TargetY1);

    vec1To2.Normalise();
    float TestDistance = DotProduct(vec1ToPos, vec1To2);

    bool IsWithinRange = false;

    if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
    {
        vec1To4.Normalise();
        TestDistance = DotProduct(vec1ToPos, vec1To4);

        if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
            IsWithinRange = true;
    }

    return IsWithinRange;
}

bool IsVecIn3dAngledArea(CVector& vecPos, float TargetX1, float TargetY1, float TargetZ1, float TargetX2, float TargetY2, float TargetZ2, float DistanceFrom1To4)
{
    if (TargetZ1 > TargetZ2)
    {
        float temp = TargetZ1;
        TargetZ1 = TargetZ2;
        TargetZ2 = temp;
    }

    if (vecPos.z >= TargetZ1 && vecPos.z <= TargetZ2)
        return IsVecIn2dAngledArea(vecPos, TargetX1, TargetY1, TargetX2, TargetY2, DistanceFrom1To4);
    return false;
}

int8 CRunningScript::ProcessCommands2400To2499(int32 CurrCommand)
{
    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObject;

    float NewX, NewY, NewZ;
    float fRadius;
    char TextLabel[10];
    bool LatestCmpFlagResult;
    int32 ModelIndex;
    int32 FXSystemIndex, ActualIndex;
    CTask* pTask;

    int32 *pGlobalVar, *pGlobalVar2, *pResultString;
    int32 string_length, string_length2;

    CVector CentreVec, TempVec;

    int32 EntryExitID;
    float temp_float;
    float temp_float2;

    switch (CurrCommand)
    {
        case COMMAND_SET_PLAYER_DISPLAY_VITAL_STATS_BUTTON:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_KEEP_TASK:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bKeepTasksAfterCleanUp = (bool)ScriptParams[1];
            return 0;
        case COMMAND_DOES_CAR_HAVE_ROOF:
            return 0;
        case COMMAND_SET_BLIP_FADE:
            return 0;
        case COMMAND_CREATE_MENU_GRID:
        {
            char pTitle[10];
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pTitle[0] = 0;
            if (StrICmp(TextLabel, "DUMMY"))
            {
                strcpy(pTitle, TextLabel);
            }
            CollectParameters(7);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            float column_size = *(float*)&ScriptParams[2];
            int32 num_columns = ScriptParams[3];
            bool bInput = ScriptParams[4];
            bool bBorder = ScriptParams[5];
            int32 orientation = ScriptParams[6];
            NewX = NewX * HUD_MULT_X;
            column_size = column_size * HUD_MULT_X;
            NewY = NewY * HUD_MULT_Y;
            ScriptParams[0] = CMenuSystem::CreateNewMenu(MENU_TYPE_GRID, pTitle, NewX, NewY, column_size, num_columns, bInput, bBorder, orientation);
            StoreParameters(1);
        }
            return 0;
        case COMMAND_IS_CHAR_SWIMMING:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->GetPedIntelligence()->GetTaskSwim())
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CHAR_SWIM_STATE:
        {
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            CTaskSimpleSwim* pTaskSwim = pPed->GetPedIntelligence()->GetTaskSwim();
            ScriptParams[0] = pTaskSwim->m_nSwimState;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_START_CHAR_FACIAL_TALK:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ((CTaskComplexFacial*)pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->SetRequest(CTaskSimpleFacial::FACIAL_TALKING, ScriptParams[1], -1, 0);
            return 0;
        case COMMAND_STOP_CHAR_FACIAL_TALK:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ((CTaskComplexFacial*)pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();
            return 0;
        case COMMAND_IS_BIG_VEHICLE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            UpdateCompareFlag(pVehicle->m_nVehicleFlags.bIsBig);
            return 0;
        case COMMAND_SWITCH_POLICE_HELIS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STORE_CAR_MOD_STATE:
            CShopping::StoreVehicleMods();
            return 0;
        case COMMAND_RESTORE_CAR_MOD_STATE:
            CShopping::RestoreVehicleMods();
            return 0;
        case COMMAND_GET_CURRENT_CAR_MOD:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ModelIndex = -1;
            switch (ScriptParams[1])
            {
                case VEHICLE_UPGRADE_BONNET:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET);
                    break;
                case VEHICLE_UPGRADE_BONNET_LEFT_RIGHT:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET_LEFT);
                    if (ModelIndex == -1)
                        ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET_RIGHT);
                    break;
                case VEHICLE_UPGRADE_SPOILER:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_SPOILER);
                    break;
                case VEHICLE_UPGRADE_WING:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_WING_LEFT);
                    if (ModelIndex == -1)
                        ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_WING_RIGHT);
                    break;
                case VEHICLE_UPGRADE_FRONT_BULLBAR:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_FRONTBULLBAR);
                    break;
                case VEHICLE_UPGRADE_REAR_BULLBAR:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BACKBULLBAR);
                    break;
                case VEHICLE_UPGRADE_FRONT_LIGHTS:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_FRONTLIGHTS);
                    break;
                case VEHICLE_UPGRADE_ROOF:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_ROOF);
                    break;
                case VEHICLE_UPGRADE_NITRO:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_NITRO);
                    break;
                case VEHICLE_UPGRADE_HYDRAULICS:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_HYDRAULICS);
                    break;
                case VEHICLE_UPGRADE_STEREO:
                    ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_STEREO);
                    break;
                case VEHICLE_REPLACEMENT_CHASSIS:
                    break;
                case VEHICLE_REPLACEMENT_WHEEL:
                    ModelIndex = pVehicle->GetReplacementUpgrade(CAR_WHEEL_RF);
                    break;
                case VEHICLE_REPLACEMENT_EXHAUST:
                    ModelIndex = pVehicle->GetReplacementUpgrade(CAR_EXHAUST);
                    break;
                case VEHICLE_REPLACEMENT_FRONT_BUMPER:
                    ModelIndex = pVehicle->GetReplacementUpgrade(CAR_BUMPFRONT);
                    break;
                case VEHICLE_REPLACEMENT_REAR_BUMPER:
                    ModelIndex = pVehicle->GetReplacementUpgrade(CAR_BUMPREAR);
                    break;
                case VEHICLE_REPLACEMENT_MISC:
                    ModelIndex = pVehicle->GetReplacementUpgrade(CAR_MISC_A);
                    break;
            }
            ScriptParams[0] = ModelIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_IS_CAR_LOW_RIDER:
        {
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            int32 nHandlingIndex = pModelInfo->GetHandlingId();
            tHandlingData* pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);
            bool bTemp = (pHandling->hFlags & HF_LOW_RIDER) != 0;
            UpdateCompareFlag(bTemp);
        }
            return 0;
        case COMMAND_IS_CAR_STREET_RACER:
        {
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            int32 nHandlingIndex = pModelInfo->GetHandlingId();
            tHandlingData* pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);
            bool bTemp = (pHandling->hFlags & HF_STREET_RACER) != 0;
            UpdateCompareFlag(bTemp);
        }
            return 0;
        case COMMAND_FORCE_DEATH_RESTART:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SYNC_WATER:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_COORDINATES_NO_OFFSET:
            CollectParameters(4);
            SetCharCoordinates(CPools::GetPedPool().GetAt(ScriptParams[0]), *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], TRUE, FALSE);
            return 0;
        case COMMAND_DOES_SCRIPT_FIRE_EXIST:
        {
            CollectParameters(1);
            int32 ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);
            LatestCmpFlagResult = FALSE;
            // gFireManager's 60 fires
            if (ActualIndex >= 0 && ActualIndex < MAX_NUM_FIRES)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
        }
            return 0;
        case COMMAND_RESET_STUFF_UPON_RESURRECTION:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_EMERGENCY_SERVICES_VEHICLE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pVehicle->IsLawEnforcementVehicle())
            {
                LatestCmpFlagResult = TRUE;
            }
            else
            {
                ModelIndex = pVehicle->GetModelIndex();
                if (ModelIndex == MODEL_AMBULAN || ModelIndex == MODEL_FIRETRUK || ModelIndex == MODEL_FIRELA)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_KILL_FX_SYSTEM_NOW:
            CollectParameters(1);
            FXSystemIndex = ScriptParams[0];
            ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);
            if (ActualIndex >= 0)
            {
                if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
                {
                    g_fxMan.DestroyFxSystem(CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem);
                    CTheScripts::RemoveScriptEffectSystem(FXSystemIndex);
                    if (IsThisAMissionScript)
                    {
                        CTheScripts::MissionCleanUp.RemoveEntityFromList(FXSystemIndex, CLEANUP_EFFECT_SYSTEM);
                    }
                }
            }
            return 0;
        case COMMAND_IS_OBJECT_WITHIN_BRAIN_ACTIVATION_RANGE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_COPY_SHARED_CHAR_DECISION_MAKER:
        {
            CollectParameters(1);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_LOAD_SHARED_CHAR_DECISION_MAKER:
            return 0;
        case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_POSITION:
        {
            CollectParameters(4);
            CVector vPosition;
            vPosition.x = *(float*)&ScriptParams[0];
            vPosition.y = *(float*)&ScriptParams[1];
            vPosition.z = *(float*)&ScriptParams[2];
            AudioEngine.ReportMissionAudioEvent(ScriptParams[3], vPosition);
        }
            return 0;
        case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_OBJECT:
        {
            CollectParameters(2);
            CObject* pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            AudioEngine.ReportMissionAudioEvent(ScriptParams[1], pObject);
        }
            return 0;
        case COMMAND_ATTACH_MISSION_AUDIO_TO_OBJECT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NUM_CAR_COLOURS:
        {
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            ScriptParams[0] = pModelInfo->GetNumPossibleColours();
            StoreParameters(1);
        }
            return 0;
        case COMMAND_IS_POLICE_VEHICLE_IN_PURSUIT:
            return 0;
        case COMMAND_GET_CAR_COLOUR_FROM_MENU_INDEX:
            return 0;
        case COMMAND_EXTINGUISH_FIRE_AT_POINT:
        {
            CollectParameters(4);
            CVector vecPos;
            vecPos = CVector(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1], *(float*)&ScriptParams[2]);
            float fRadius = *(float*)&ScriptParams[3];
            gFireManager.ExtinguishPoint(vecPos, fRadius);
        }
            return 0;
        case COMMAND_HAS_TRAIN_DERAILED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = ((CTrain*)pVehicle)->m_nTrainFlags.bDerailed;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_CHAR_FORCE_DIE_IN_CAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bForceDieInCar = ScriptParams[1];
            return 0;
        case COMMAND_SET_ONLY_CREATE_GANG_MEMBERS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_OBJECT_MODEL:
        {
            CollectParameters(1);
            CObject* pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pObject->m_nModelIndex;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_SET_CHAR_USES_COLLISION_CLOSEST_OBJECT_OF_TYPE:
        {
            int16 NumOfEntities;
            CEntity* pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
            CEntity* pClosestObj;
            float ClosestDist;
            CVector ObjPos, DiffVector;
            float Radius;
            uint16 loop;
            float ObjDistance;
            int32 ArrayIndex;

            CollectParameters(7);

            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];

            if (NewZ <= SCRIPT_FIND_GROUND_Z)
            {
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            }

            Radius = *(float*)&ScriptParams[3];
            ClosestDist = Radius * 2.0f;
            pClosestObj = NULL;
            ModelIndex = ScriptParams[4];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }

            CWorld::FindObjectsOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, TRUE, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, TRUE, FALSE, FALSE, TRUE,
                                             TRUE);

            for (loop = 0; loop < NumOfEntities; loop++)
            {
                ObjPos = pEntityArray[loop]->GetPosition();
                DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                ObjDistance = DiffVector.Magnitude();

                if (ObjDistance < ClosestDist)
                {
                    pClosestObj = pEntityArray[loop];
                    ClosestDist = ObjDistance;
                }
            }

            pPed = CPools::GetPedPool().GetAt(ScriptParams[6]);

            if (pClosestObj)
            {
                if (ScriptParams[5])
                    pPed->m_pNOCollisionVehicle = NULL;
                else
                    pPed->m_pNOCollisionVehicle = pClosestObj;
            }
        }
            return 0;
        case COMMAND_CLEAR_ALL_SCRIPT_FIRE_FLAGS:
            gFireManager.ClearAllScriptFireFlags();
            return 0;
        case COMMAND_GET_CAR_BLOCKING_CAR:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CURRENT_VEHICLE_PAINTJOB:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->GetRemapIndex();
            StoreParameters(1);
            return 0;
        case COMMAND_SET_HELP_MESSAGE_BOX_SIZE:
            CollectParameters(1);
            CHud::m_HelpBoxWidth = ScriptParams[0];
            return 0;
        case COMMAND_SET_GUNSHOT_SENSE_RANGE_FOR_RIOT2:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STRING_CAT16:
        case COMMAND_STRING_CAT8:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            pGlobalVar2 = GetPointerToScriptVariable(SCOPE_GLOBAL);

            string_length = (int32)strlen((char*)pGlobalVar);
            string_length2 = (int32)strlen((char*)pGlobalVar2);

            if (CurrCommand == COMMAND_STRING_CAT16)
            {
                if (string_length + string_length2 >= SCRIPT_TEXT_LABEL16_LENGTH)
                {
                    return 0;
                }
            }
            else
            {
                if (string_length + string_length2 >= SCRIPT_TEXT_LABEL_LENGTH)
                {
                    return 0;
                }
            }

            pResultString = GetPointerToScriptVariable(SCOPE_GLOBAL);

            strcpy((char*)pResultString, (char*)pGlobalVar);
            strcat((char*)pResultString, (char*)pGlobalVar2);
            return 0;
        case COMMAND_GET_CAR_MOVING_COMPONENT_OFFSET:
        {
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            float fOffset = ((CAutomobile*)pVehicle)->GetMovingCollisionOffset();
            ScriptParams[0] = *(int32*)&fOffset;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_SET_NAMED_ENTRY_EXIT_FLAG:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(2);
            CEntryExitManager::SetEntryExitFlag(TextLabel, ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_RADIANS_TO_DEGREES:
            return 0;
        case COMMAND_DEGREES_TO_RADIANS:
            return 0;
        case COMMAND_PAUSE_CURRENT_BEAT_TRACK:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLAYER_CYCLE_WEAPON_BUTTON:
            CollectParameters(2);
            if (ScriptParams[1])
                CPad::GetPad(ScriptParams[0])->bDisablePlayerCycleWeapon = FALSE;
            else
                CPad::GetPad(ScriptParams[0])->bDisablePlayerCycleWeapon = TRUE;
            return 0;
        case COMMAND_SET_CHAR_AIR_RESISTANCE_MULTIPLIER:
            return 0;
        case COMMAND_MARK_ROAD_NODE_AS_DONT_WANDER:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_UNMARK_ALL_ROAD_NODES_AS_DONT_WANDER:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHECKPOINT_HEADING:
            CollectParameters(2);
            NewX = *(float*)&ScriptParams[1];
            ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_CHECKPOINT);
            if (ActualIndex >= 0)
            {
                if (CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint)
                {
                    CCheckpoints::SetHeading(CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint->m_nIdentifier, NewX);
                }
            }
            return 0;
        case COMMAND_SET_MISSION_RESPECT_TOTAL:
            CollectParameters(1);
            CStats::SetStatValue(RESPECT_MISSION_TOTAL, ScriptParams[0]);
            return 0;
        case COMMAND_AWARD_PLAYER_MISSION_RESPECT:
            CollectParameters(1);
            CStats::IncrementStat(RESPECT_MISSION, ScriptParams[0]);
            return 0;
        case COMMAND_SET_PLAYER_FIRE_WITH_SHOULDER_BUTTON:
            return 0;
        case COMMAND_SET_CAR_COLLISION:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->SetUsesCollision(true);
                pVehicle->m_nPhysicalFlags.bDoGravity = TRUE;
            }
            else
            {
                pVehicle->SetUsesCollision(false);
                pVehicle->m_nPhysicalFlags.bDoGravity = FALSE;
            }
            return 0;
        case COMMAND_CHANGE_PLAYBACK_TO_USE_AI:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CAMERA_SET_SHAKE_SIMULATION_SIMPLE:
            CollectParameters(3);
            temp_float = *(float*)&ScriptParams[1];
            temp_float2 = *(float*)&ScriptParams[2];

            TheCamera.AddShakeSimple(temp_float, ScriptParams[0], temp_float2);
            return 0;
        case COMMAND_IS_NIGHT_VISION_ACTIVE:
            UpdateCompareFlag(CPostEffects::m_bNightVision);
            return 0;
        case COMMAND_SET_CREATE_RANDOM_COPS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SET_IGNORE_WEAPON_RANGE_FLAG:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                pPed->m_nPedFlags.bIgnoreWeaponRange = (bool)ScriptParams[1];
            }
            else
            {
                pTask = new CTaskSimpleSetCharIgnoreWeaponRangeFlag(ScriptParams[1]);
                GivePedScriptedTask(iPedID, pTask, CurrCommand);
            }
        }
            return 0;
        case COMMAND_TASK_PICK_UP_SECOND_OBJECT:
            ScriptTaskPickUpObject(CurrCommand);
            return 0;
        case COMMAND_DROP_SECOND_OBJECT:
        {
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            bool bAtSpeed = false;
            if (ScriptParams[1])
                bAtSpeed = true;
            if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            {
                if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
                {
                    CTaskSimpleHoldEntity* pTaskHold = (CTaskSimpleHoldEntity*)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
                    pTaskHold->DropEntity(pPed, bAtSpeed);
                    pTaskHold->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL);
                }
            }
        }
            return 0;
        case COMMAND_REMOVE_OBJECT_ELEGANTLY:
            CollectParameters(1);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            CObject::CleanUpThisObject(pObject);
            if (pObject)
            {
                if (pObject->GetRwObject())
                {
                    FORLIST(lnk, ((rw::Clump*)pObject->m_pRwObject)->atomics)
                    CClumpModelInfo::SetAtomicRendererCB(rw::Atomic::fromClump(lnk), (void*)CVisibilityPlugins::RenderFadingClumpCB);
                }
                pObject->m_nObjectFlags.bFadeOut = TRUE;
            }
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
            }
            return 0;
        case COMMAND_DRAW_CROSSHAIR:
            CollectParameters(1);
            CTheScripts::bDrawCrossHair = (EScriptCrossHair)(ScriptParams[0] != 0);
            return 0;
        case COMMAND_SET_UP_CONVERSATION_NODE_WITH_SPEECH:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CCTV_EFFECT:
            return 0;
        case COMMAND_SHOW_BLIPS_ON_ALL_LEVELS:
            CollectParameters(1);
            CTheScripts::RadarShowBlipOnAllLevels = (ScriptParams[0] != 0);
            return 0;
        case COMMAND_SET_CHAR_DRUGGED_UP:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bDruggedUp = (bool)ScriptParams[1];
            return 0;
        case COMMAND_IS_CHAR_HEAD_MISSING:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed)
            {
                if (pPed->m_nPedFlags.bRemoveHead)
                {
                    if (pPed->m_nLimbRemoveIndex == PED_HEAD)
                        LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_HASH_KEY:
        {
            char ClothesTextureName[15];
            uint32 HashKey;
            ReadTextLabelFromScript(ClothesTextureName, sizeof(ClothesTextureName));
            HashKey = CKeyGen::GetUppercaseKey(ClothesTextureName);
            ScriptParams[0] = HashKey;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_SET_UP_CONVERSATION_END_NODE_WITH_SPEECH:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_RANDOM_PASSENGER_SAY:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_HIDE_ALL_FRONTEND_BLIPS:
            CollectParameters(1);
            CTheScripts::HideAllFrontEndMapBlips = (ScriptParams[0] != 0);
            return 0;
        case COMMAND_SET_PLAYER_IN_CAR_CAMERA_MODE:
            CollectParameters(1);
            if (ScriptParams[0] != ZOOM_FOUR)
            {
                TheCamera.m_nCarZoom = ScriptParams[0];
            }
            return 0;
        case COMMAND_IS_CHAR_IN_ANY_TRAIN:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_UP_SKIP_AFTER_MISSION:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_VEHICLE_IS_CONSIDERED_BY_PLAYER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_nVehicleFlags.bConsideredByPlayer = (ScriptParams[1] != 0);
            return 0;
        case COMMAND_GET_CPU_LEVEL:
            return 0;
        case COMMAND_GET_RANDOM_CAR_MODEL_IN_MEMORY:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CAR_DOOR_LOCK_STATUS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->m_eDoorLockState;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CLOSEST_ENTRY_EXIT_FLAG:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            fRadius = *(float*)&ScriptParams[2];
            EntryExitID = CEntryExitManager::FindNearestEntryExit(CVector2D(NewX, NewY), fRadius, -1);
            CEntryExitManager::SetEntryExitFlagWithIndex(EntryExitID, ScriptParams[3], ScriptParams[4]);
            return 0;
        case COMMAND_SET_CHAR_SIGNAL_AFTER_KILL:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bSignalAfterKill = (bool)ScriptParams[1];
            return 0;
        case COMMAND_SET_CHAR_WANTED_BY_POLICE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nPedFlags.bWantedByPolice = (bool)ScriptParams[1];
            return 0;
        case COMMAND_SET_ZONE_NO_COPS:
        {
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            int16 ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(TextLabel, ZONE_INFORMATION);
            if (ZoneIndex < 0)
                return 0;
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].bNoCops = ScriptParams[0];
        }
            return 0;
        case COMMAND_ADD_BLOOD:
        {
            CollectParameters(8);
            CentreVec.x = *(float*)&ScriptParams[0];
            CentreVec.y = *(float*)&ScriptParams[1];
            CentreVec.z = *(float*)&ScriptParams[2];
            TempVec.x = *(float*)&ScriptParams[3];
            TempVec.y = *(float*)&ScriptParams[4];
            TempVec.z = *(float*)&ScriptParams[5];
            int32 num = ScriptParams[6];
            g_fx.AddBlood(CentreVec, TempVec, num, CPools::GetPedPool().GetAt(ScriptParams[7])->m_lightingFromCollision);
        }
            return 0;
        case COMMAND_DISPLAY_CAR_NAMES:
            CollectParameters(1);
            // the names are cut, as in sa-mp
            return 0;
        case COMMAND_DISPLAY_ZONE_NAMES:
            CollectParameters(1);
            CHud::bScriptDontDisplayAreaName = (ScriptParams[0] == 0);
            return 0;
        case COMMAND_IS_CAR_DOOR_DAMAGED:
        {
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            const eDoors iDoor = (eDoors)ScriptParams[1];
            if (((CAutomobile*)pVehicle)->Damage.GetDoorStatus(iDoor) != DT_DOOR_INTACT)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
        }
            return 0;
        case COMMAND_SET_CHAR_COORDINATES_DONT_WARP_GANG_NO_OFFSET:
            CollectParameters(4);
            SetCharCoordinates(CPools::GetPedPool().GetAt(ScriptParams[0]), *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], FALSE, FALSE);
            return 0;
        case COMMAND_SET_MINIGAME_IN_PROGRESS:
            CollectParameters(1);
            if (ScriptParams[0])
            {
                bIsThisAMiniGameScript = TRUE;
                CTheScripts::bMiniGameInProgress = TRUE;
                CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
            }
            else
            {
                bIsThisAMiniGameScript = FALSE;
                CTheScripts::bMiniGameInProgress = FALSE;
                CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
            }
            return 0;
        case COMMAND_IS_MINIGAME_IN_PROGRESS:
            UpdateCompareFlag(CTheScripts::bMiniGameInProgress);
            return 0;
        case COMMAND_FORCE_RANDOM_CAR_MODEL:
            CollectParameters(1);
            CTheScripts::ForceRandomCarModel = ScriptParams[0];
            return 0;
        case COMMAND_GET_RANDOM_CAR_OF_TYPE_IN_ANGLED_AREA_NO_SAVE:
        {
            CollectParameters(6);
            float fX1 = *(float*)&ScriptParams[0];
            float fY1 = *(float*)&ScriptParams[1];
            float fX2 = *(float*)&ScriptParams[2];
            float fY2 = *(float*)&ScriptParams[3];
            float fDist = *(float*)&ScriptParams[4];

            int32 CarPoolIndex = CPools::GetVehiclePool().GetSize();

            int32 RandomCarIndex = -1;

            while (CarPoolIndex-- && RandomCarIndex == -1)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
                if (pVehicle)
                {
                    if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                    {
                        if ((pVehicle->GetModelIndex() == ScriptParams[5] || ScriptParams[5] < 0) && pVehicle->CanBeDeleted())
                        {
                            if (IsVecIn2dAngledArea(pVehicle->GetPosition(), fX1, fY1, fX2, fY2, fDist))
                            {
                                RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                            }
                        }
                    }
                }
            }
            ScriptParams[0] = RandomCarIndex;
            StoreParameters(1);
        }
            return 0;
        case COMMAND_ADD_NEXT_MESSAGE_TO_PREVIOUS_BRIEFS:
            CollectParameters(1);
            CTheScripts::bAddNextMessageToPreviousBriefs = ScriptParams[0];
            return 0;
        case COMMAND_FAIL_KILL_FRENZY:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_COP_VEHICLE_IN_AREA_3D_NO_SAVE:
        {
            CollectParameters(6);
            float fX1 = *(float*)&ScriptParams[0];
            float fY1 = *(float*)&ScriptParams[1];
            float fZ1 = *(float*)&ScriptParams[2];
            float fX2 = *(float*)&ScriptParams[3];
            float fY2 = *(float*)&ScriptParams[4];
            float fZ2 = *(float*)&ScriptParams[5];

            if (fX1 > fX2)
                std::swap(fX1, fX2);
            if (fY1 > fY2)
                std::swap(fY1, fY2);
            if (fZ1 > fZ2)
                std::swap(fZ1, fZ2);

            int32 CarPoolIndex = CPools::GetVehiclePool().GetSize();
            bool bFound = false;
            CVector VehiclePos;

            for (int32 i = 0; i < CarPoolIndex; i++)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(i);
                if (pVehicle)
                {
                    // any law enforcement vehicle but the PREDATOR boat
                    if (pVehicle->IsLawEnforcementVehicle() && pVehicle->GetModelIndex() != MODEL_PREDATOR)
                    {
                        VehiclePos = pVehicle->GetPosition();
                        if (VehiclePos.x >= fX1 && VehiclePos.x <= fX2 && VehiclePos.y >= fY1 && VehiclePos.y <= fY2 && VehiclePos.z >= fZ1 && VehiclePos.z <= fZ2)
                        {
                            bFound = true;
                        }
                    }
                }
            }
            UpdateCompareFlag(bFound);
        }
            return 0;
    }
    return -1;
}
