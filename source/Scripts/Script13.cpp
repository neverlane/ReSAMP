#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Entities/AEPedSpeechAudioEntity.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/MenuSystem.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Peds/Tasks/TaskPlayer.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Peds/Wanted.h"
#include "../Renderer/Font.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/PostEffects.h"
#include "../Renderer/World/Renderer.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Garages.h"
#include "../World/Objects/Object.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "Commands.h"
#include "Script.h"

// the style of the text the script is setting up
static CFontTextStyle GetScriptTextStyle()
{
    const intro_text_line& line = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame];
    return {line.ScriptTextFontStyle, line.ScriptTextXScale, line.ScriptTextEdge, line.ScriptTextProportional};
}

int8 CRunningScript::ProcessCommands2600To2699(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CVector vec;

    switch (CurrCommand)
    {
        case COMMAND_SET_SWIM_SPEED:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                float fSpeed = *(float*)&ScriptParams[1];

                if (pPed && pPed->GetPedIntelligence()->GetTaskSwim())
                {
                    pPed->GetPedIntelligence()->GetTaskSwim()->SetSwimSpeed(fSpeed);
                }
            }
            return 0;
        case COMMAND_IS_PLAYER_CLIMBING:
            CollectParameters(1);
            pPed = CWorld::Players[ScriptParams[0]].pPed;

            LatestCmpFlagResult = pPed->GetPedIntelligence()->GetTaskClimb() != NULL;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_THIS_HELP_MESSAGE_BEING_DISPLAYED:
        {
            char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
            char TestMessage[400];
            ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            LatestCmpFlagResult = false;
            char* pString = TheText.Get(Label);
            if (CHud::HelpMessageShown() && pString)
            {
                CMessages::GxtStringCopy(TestMessage, pString, sizeof(TestMessage));
                CMessages::InsertPlayerControlKeysInString(TestMessage);
                LatestCmpFlagResult = CMessages::GxtStringCompare(TestMessage, CHud::m_HelpMessageToPrint, CMessages::GetGxtStringLength(TestMessage));
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_IS_WIDESCREEN_ON_IN_OPTIONS:
            UpdateCompareFlag(FrontEndMenuManager.m_PrefsUseWideScreen);
            return 0;
        case COMMAND_DRAW_SUBTITLES_BEFORE_FADE:
            CollectParameters(1);
            CTheScripts::bDrawSubtitlesBeforeFade = ScriptParams[0];
            return 0;
        case COMMAND_DRAW_ODDJOB_TITLE_BEFORE_FADE:
            CollectParameters(1);
            CTheScripts::bDrawOddJobTitleBeforeFade = ScriptParams[0];
            return 0;
        case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD_WITH_RADIUS:
        {
            CollectParameters(7);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PHOTO_CAMERA_EFFECT:
            CollectParameters(1);
            CTheScripts::bDrawCrossHair = ScriptParams[0] ? SCRIPT_CROSSHAIR_CAMERA : SCRIPT_CROSSHAIR_OFF;
            return 0;
        case COMMAND_FIX_CAR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            pVehicle->Fix();
            pVehicle->m_nHealth = VEHICLE_HEALTH_FULL;
            return 0;
        case COMMAND_SET_PLAYER_GROUP_TO_FOLLOW_NEVER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_ATTACHED_TO_ANY_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            LatestCmpFlagResult = FALSE;
            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_STORE_CAR_CHAR_IS_ATTACHED_TO_NO_SAVE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                int32 nIndex = -1;
                if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE)
                {
                    nIndex = CPools::GetVehiclePool().GetIndex((CVehicle*)pPed->m_pAttachToEntity);
                }

                ScriptParams[0] = nIndex;
            }
            StoreParameters(1);
            return 0;
        case COMMAND_SET_UP_SKIP_TO_BE_FINISHED_BY_SCRIPT:
            return 0;
        case COMMAND_SET_UP_SKIP_FOR_VEHICLE_FINISHED_BY_SCRIPT:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_SKIP_WAITING_FOR_SCRIPT_TO_FADE_IN:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_FORCE_ALL_VEHICLE_LIGHTS_OFF:
            CollectParameters(1);
            CVehicle::ms_forceVehicleLightsOff = ScriptParams[0];
            return 0;
        case COMMAND_SET_RENDER_PLAYER_WEAPON:
            return 0;
        case COMMAND_GET_PLAYER_IN_CAR_CAMERA_MODE:
            ScriptParams[0] = TheCamera.m_nCarZoom;
            StoreParameters(1);
            return 0;
        case COMMAND_IS_LAST_BUILDING_MODEL_SHOT_BY_PLAYER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_CLEAR_LAST_BUILDING_MODEL_SHOT_BY_PLAYER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_UP_CONVERSATION_END_NODE_WITH_SCRIPTED_SPEECH:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ACTIVATE_PIMP_CHEAT:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_RANDOM_CHAR_IN_AREA_OFFSET_NO_SAVE:
        {
            CollectParameters(6);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_SCRIPT_COOP_GAME:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_USER_3D_MARKER:
            CollectParameters(4);
            {
                vec.x = *(float*)&ScriptParams[0];
                vec.y = *(float*)&ScriptParams[1];
                vec.z = *(float*)&ScriptParams[2];

                int32 nColID = ScriptParams[3];
                int32 nMarkerIndex = C3dMarkers::User3dMarkerSet(vec.x, vec.y, vec.z, nColID);

                ScriptParams[0] = nMarkerIndex;
            }
            StoreParameters(1);
            return 0;
        case COMMAND_REMOVE_USER_3D_MARKER:
            CollectParameters(1);
            C3dMarkers::User3dMarkerDelete(ScriptParams[0]);
            return 0;
        case COMMAND_REMOVE_ALL_USER_3D_MARKERS:
            return 0;
        case COMMAND_GET_RID_OF_PLAYER_PROSTITUTE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DISPLAY_NON_MINIGAME_HELP_MESSAGES:
            CollectParameters(1);
            CTheScripts::bDisplayNonMiniGameHelpMessages = (ScriptParams[0] != 0);
            return 0;
        case COMMAND_SET_RAILTRACK_RESISTANCE_MULT:
            CollectParameters(1);
            {
                float fMult = *(float*)&ScriptParams[0];

                if (fMult > 0.0)
                {
                    CVehicle::ms_fRailTrackResistance = fMult * CVehicle::ms_fRailTrackResistanceDefault;
                }
                else
                {
                    CVehicle::ms_fRailTrackResistance = CVehicle::ms_fRailTrackResistanceDefault;
                }
            }
            return 0;
        case COMMAND_SWITCH_OBJECT_BRAINS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FINISH_SETTING_UP_CONVERSATION_NO_SUBTITLES:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ALLOW_PAUSE_IN_WIDESCREEN:
            CollectParameters(1);
            FrontEndMenuManager.bPauseWhenInWidescreen = (ScriptParams[0] != 0);
            return 0;
        case COMMAND_IS_XBOX_VERSION:
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_GET_PC_MOUSE_MOVEMENT:
            *(float*)&ScriptParams[0] = CPad::GetPad(0)->GetAmountMouseMoved().x;

            *(float*)&ScriptParams[1] = CPad::GetPad(0)->GetAmountMouseMoved().y;
            StoreParameters(2);
            return 0;
        case COMMAND_IS_PC_USING_JOYPAD:
            LatestCmpFlagResult = TRUE;
            if (!FrontEndMenuManager.m_ControlMethod)
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_MOUSE_USING_VERTICAL_INVERSION:
            LatestCmpFlagResult = FALSE;
            if (MousePointerStateHelper.m_bUpAndDownInverted)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_JAPANESE_VERSION:
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_DO_DEBUG_STUFF:
            static int32 nDebugInt32;
            nDebugInt32++;
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands2500To2599(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle = NULL;
    CPed* pPed;
    CObject* pObject;
    CVector vec;

    uint8 new_car_colour;

    switch (CurrCommand)
    {
        case COMMAND_SET_PETROL_TANK_WEAKPOINT:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            pVehicle->m_nVehicleFlags.bPetrolTankIsWeakPoint = ScriptParams[1];
            return 0;
        case COMMAND_IS_CHAR_USING_MAP_ATTRACTOR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_ALL_CARS_IN_AREA_VISIBLE:
            return 0;
        case COMMAND_SET_PLAYER_MODEL:
            CollectParameters(2);
            pPed = CWorld::Players[ScriptParams[0]].pPed;
            {
                int32 modelID = ScriptParams[1];

                int32 animGrp = pPed->m_motionAnimGroup;

                pPed->DeleteRwObject();
                pPed->m_nModelIndex = -1;
                pPed->SetModelIndex(modelID);
                pPed->m_motionAnimGroup = (AssocGroupId)animGrp;
            }
            return 0;
        case COMMAND_ARE_SUBTITLES_SWITCHED_ON:
            UpdateCompareFlag(FrontEndMenuManager.m_PrefsShowSubtitles);
            return 0;
        case COMMAND_REMOVE_CHAR_FROM_CAR_MAINTAIN_POSITION:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            {
                const CVector vStartPos = pPed->GetPosition();
                const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pVehicle, *pPed);

                CTaskSimpleCarSetPedOut task(pVehicle, iTargetDoor, false);
                task.ProcessPed(pPed);

                pPed->SetPosition(vStartPos);
            }
            return 0;
        case COMMAND_SET_OBJECT_PROOFS:
            CollectParameters(6);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

            pObject->m_nPhysicalFlags.bNotDamagedByBullets = ScriptParams[1];
            pObject->m_nPhysicalFlags.bNotDamagedByFlames = ScriptParams[2];
            pObject->m_nPhysicalFlags.bIgnoresExplosions = ScriptParams[3];

            pObject->m_nPhysicalFlags.bNotDamagedByCollisions = ScriptParams[4];
            pObject->m_nPhysicalFlags.bNotDamagedByMelee = ScriptParams[5];
            return 0;
        case COMMAND_IS_CAR_TOUCHING_CAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            {
                CVehicle* pVehicle2 = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
                LatestCmpFlagResult = pVehicle->GetHasCollidedWith(pVehicle2);
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_DOES_OBJECT_HAVE_THIS_MODEL:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            {
                int32 ModelIndex = ScriptParams[1];
                if (ModelIndex < 0)
                {
                    int32 ArrayIndex = -ModelIndex;

                    ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
                }

                UpdateCompareFlag(pObject->GetModelIndex() == ModelIndex);
            }
            return 0;
        case COMMAND_SET_TRAIN_FORCED_TO_SLOW_DOWN:
            // it was for the crossings to the cities not open yet
            CollectParameters(2);
            return 0;
        case COMMAND_IS_VEHICLE_ON_ALL_WHEELS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            LatestCmpFlagResult = FALSE;
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && ((CBike*)pVehicle)->nNoOfContactWheels == NUM_BIKE_WHEEL_LINES)
                LatestCmpFlagResult = TRUE;
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pVehicle)->nNoOfContactWheels == MAX_WHEELS)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DOES_PICKUP_EXIST:
            CollectParameters(1);
            if (CPickups::GetActualPickupIndex(ScriptParams[0]) == -1)
                LatestCmpFlagResult = FALSE;
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ENABLE_AMBIENT_CRIME:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_AMBIENT_CRIME_ENABLED:
            return 0;
        case COMMAND_CLEAR_WANTED_LEVEL_IN_GARAGE:
            FindPlayerWanted()->SetWantedLevel(0);
            return 0;
        case COMMAND_SET_CHAR_SAY_CONTEXT_IMPORTANT:
            CollectParameters(5);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            ScriptParams[0] = pPed->Say(ScriptParams[1], 0, 1.0f, ScriptParams[2], ScriptParams[3], ScriptParams[4]);
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_SAY_SCRIPT:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FORCE_INTERIOR_LIGHTING_FOR_PLAYER:
            CollectParameters(2);
            pPed = CWorld::Players[ScriptParams[0]].pPed;

            pPed->GetPlayerData()->m_bForceInteriorLighting = (ScriptParams[1] != 0);
            return 0;
        case COMMAND_DISABLE_2ND_PAD_FOR_DEBUG:
            CollectParameters(1);
            return 0;
        case COMMAND_USE_DETONATOR:
            CWorld::UseDetonator(FindPlayerPed());
            return 0;
        case COMMAND_IS_MONEY_PICKUP_AT_COORDS:
            CollectParameters(3);
            {
                CVector vecDiff;
                vec.x = *(float*)&ScriptParams[0];
                vec.y = *(float*)&ScriptParams[1];
                vec.z = *(float*)&ScriptParams[2];

                bool bPickupFound = FALSE;
                uint32 PickupIndex = 0;

                while (PickupIndex < NUMPICKUPS && !bPickupFound)
                {
                    if (CPickups::aPickUps[PickupIndex].Type == PICKUP_MONEY)
                    {
                        vecDiff = CPickups::aPickUps[PickupIndex].GetCoors() - vec;

                        if (vecDiff.Magnitude() < 0.5f)
                        {
                            bPickupFound = TRUE;
                        }
                    }

                    PickupIndex++;
                }
                UpdateCompareFlag(bPickupFound);
            }
            return 0;
        case COMMAND_SET_MENU_COLUMN_WIDTH:
            CollectParameters(3);
            {
                uint16 width = ScriptParams[2];

                width = width * HUD_MULT_X;

                CMenuSystem::SetColumnWidth(ScriptParams[0], ScriptParams[1], width);
            }
            return 0;
        case COMMAND_SET_CHAR_CAN_CLIMB_OUT_WATER:
            return 0;
        case COMMAND_MAKE_ROOM_IN_PLAYER_GANG_FOR_MISSION_PEDS:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_GETTING_IN_TO_A_CAR:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            LatestCmpFlagResult = FALSE;
            if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
                pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
            {
                if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL) == NULL)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_UP_SKIP_FOR_SPECIFIC_VEHICLE:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CAR_MODEL_VALUE:
            CollectParameters(1);
            {
                CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(ScriptParams[0]);
                int32 nHandlingIndex = pModelInfo->GetHandlingId();
                tHandlingData* pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

                ScriptParams[0] = pHandling->nMonetaryValue;
            }
            StoreParameters(1);
            return 0;
        case COMMAND_CREATE_CAR_GENERATOR_WITH_PLATE:
        {
            CollectParameters(12);
            {
                char Label[9 + 1];
                ReadTextLabelFromScript(Label, 9);
            }
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FIND_TRAIN_DIRECTION:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            UpdateCompareFlag(((CTrain*)pVehicle)->m_nTrainFlags.bDirection);
            return 0;
        case COMMAND_SET_AIRCRAFT_CARRIER_SAM_SITE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DRAW_LIGHT_WITH_RANGE:
            CollectParameters(7);
            vec.x = *(float*)&ScriptParams[0];
            vec.y = *(float*)&ScriptParams[1];
            vec.z = *(float*)&ScriptParams[2];
            {
                float RedFloat = ScriptParams[3];
                RedFloat /= 255.0f;
                float GreenFloat = ScriptParams[4];
                GreenFloat /= 255.0f;
                float BlueFloat = ScriptParams[5];
                BlueFloat /= 255.0f;

                float fRange = *(float*)&ScriptParams[6];

                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vec, CVector(0.0f, 0.0f, 0.0f), fRange, RedFloat, GreenFloat, BlueFloat, CPointLights::FOGEFF_OFF, true,
                                       NULL);
            }
            return 0;
        case COMMAND_ENABLE_BURGLARY_HOUSES:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_PLAYER_CONTROL_ON:
            CollectParameters(1);
            {
                CPlayerInfo* pPlayer = &CWorld::Players[ScriptParams[0]];

                CPad* pPad = CPad::GetPad(ScriptParams[0]);

                if (pPad->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
                    LatestCmpFlagResult = FALSE;
                else
                    LatestCmpFlagResult = TRUE;
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_GET_CHAR_AREA_VISIBLE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            ScriptParams[0] = pPed->GetAreaCode();
            StoreParameters(1);
            return 0;
        case COMMAND_GIVE_NON_PLAYER_CAR_NITRO:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            ((CAutomobile*)pVehicle)->NitrousControl(1);
            return 0;
        case COMMAND_PLAYER_PUT_ON_GOGGLES:
            return 0;
        case COMMAND_PLAYER_TAKE_OFF_GOGGLES:
            CollectParameters(2);
            pPed = CWorld::Players[ScriptParams[0]].pPed;

            if (ScriptParams[1])
            {
                if (pPed->IsWearingGoggles())
                {
                    if (pPed->GetPedIntelligence()->GetTaskPrimary() == NULL)
                    {
                        pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexUseGoggles(), false);
                        if (pPed->GetPlayerData())
                        {
                            pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
                        }
                    }
                }
            }
            else
            {
                pPed->TakeOffGoggles();
            }
            return 0;
        case COMMAND_ALLOW_FIXED_CAMERA_COLLISION:
            CollectParameters(1);
            gAllowScriptedFixedCameraCollision = ScriptParams[0];
            return 0;
        case COMMAND_HAS_CHAR_SPOTTED_CHAR_IN_FRONT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                CPed* pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

                LatestCmpFlagResult = pPed->OurPedCanSeeThisEntity(pSecondPed, false);
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_FORCE_BIG_MESSAGE_AND_COUNTER:
            CollectParameters(1);
            CHud::bScriptForceDisplayWithCounters = ScriptParams[0] != 0;
            return 0;
        case COMMAND_SET_VEHICLE_CAMERA_TWEAK:
            CollectParameters(4);
            {
                int32 nModelId = ScriptParams[0];

                float fLen = *(float*)&ScriptParams[1];

                float fHeight = *(float*)&ScriptParams[2];

                float fPitch = *(float*)&ScriptParams[3];

                TheCamera.m_VehicleTweaks[SCRIPT_VEHICLE_CAM_TWEAK].Set(nModelId, fLen, fHeight, fPitch);
            }
            return 0;
        case COMMAND_RESET_VEHICLE_CAMERA_TWEAK:
            TheCamera.m_VehicleTweaks[SCRIPT_VEHICLE_CAM_TWEAK].Reset();
            return 0;
        case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_CHAR:
            CollectParameters(2);
            {
                CPed* pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

                AudioEngine.ReportMissionAudioEvent(ScriptParams[1], pPed);
            }
            return 0;
        case COMMAND_DOES_DECISION_MAKER_EXIST:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GET_RANDOM_TRAIN_IN_SPHERE_NO_SAVE:
            return 0;
        case COMMAND_IGNORE_HEIGHT_DIFFERENCE_FOLLOWING_NODES:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            pPed->m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes = (bool)ScriptParams[1];
            return 0;
        case COMMAND_SHUT_ALL_CHARS_UP:
            // ped speech is cut
            CollectParameters(1);
            return 0;
        case COMMAND_SET_CHAR_GET_OUT_UPSIDE_DOWN_CAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            pPed->m_nPedFlags.bGetOutUpsideDownCar = (bool)ScriptParams[1];
            return 0;
        case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_CAR:
            CollectParameters(2);
            {
                CVehicle* pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

                AudioEngine.ReportMissionAudioEvent(ScriptParams[1], (CPhysical*)pVehicle, 0.0f, 1.0f);
            }
            return 0;
        case COMMAND_DO_WEAPON_STUFF_AT_START_OF_2P_GAME:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_MENU_HEADER_ORIENTATION:
            return 0;
        case COMMAND_HAS_GAME_JUST_RETURNED_FROM_FRONTEND:
            if (CPad::GetPad(0)->JustOutOfFrontEnd == true)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CURRENT_LANGUAGE:
            ScriptParams[0] = FrontEndMenuManager.m_PrefsLanguage;
            StoreParameters(1);
            return 0;
        case COMMAND_IS_OBJECT_INTERSECTING_WORLD:
            CollectParameters(1);
            {
                CObject* pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

                LatestCmpFlagResult = pObject->TestCollision(false);
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_GET_STRING_WIDTH:
        {
            char TextLabel[10];
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);

            char* pString = TheText.Get(TextLabel);

            const CFontTextStyle style = GetScriptTextStyle();
            ScriptParams[0] = CFont::GetStringWidth(pString, true, &style);
        }
            StoreParameters(1);
            return 0;
        case COMMAND_RESET_VEHICLE_HYDRAULICS:
            CollectParameters(1);
            {
                CVehicle* pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

                if ((pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile*)pVehicle)->m_nSuspensionHydraulics = 0;
                }
            }
            return 0;
        case COMMAND_SET_RESPAWN_POINT_FOR_DURATION_OF_MISSION:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_THIS_MODEL_A_BIKE:
            return 0;
        case COMMAND_IS_THIS_MODEL_A_CAR:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CModelInfo::IsVehicleOfType(ScriptParams[0], VEHICLE_TYPE_CAR))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SWITCH_ON_GROUND_SEARCHLIGHT:
            CollectParameters(2);
            {
                int32 ActualSearchlightIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], 2);

                if (ActualSearchlightIndex >= 0)
                {
                    CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex].bRenderGroundLight = ScriptParams[1];
                }
            }
            return 0;
        case COMMAND_IS_GANG_WAR_FIGHTING_GOING_ON:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_VEHICLE_FIRING_RATE_MULTIPLIER:
            return 0;
        case COMMAND_GET_VEHICLE_FIRING_RATE_MULTIPLIER:
            return 0;
        case COMMAND_IS_NEXT_STATION_ALLOWED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SKIP_TO_NEXT_ALLOWED_STATION:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_STRING_WIDTH_WITH_NUMBER:
        {
            char TextLabel[10];
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);

            char* pString = TheText.Get(TextLabel);

            CollectParameters(1);
            int32 nNum = ScriptParams[0];

            char GxtString[256];
            CMessages::InsertNumberInString(pString, nNum, -1, -1, -1, -1, -1, GxtString);

            const CFontTextStyle style = GetScriptTextStyle();
            ScriptParams[0] = CFont::GetStringWidth(GxtString, true, &style);
        }
            StoreParameters(1);
            return 0;
        case COMMAND_SHUT_CHAR_UP_FOR_SCRIPTED_SPEECH:
            // ped speech is cut
            CollectParameters(2);
            return 0;
        case COMMAND_ENABLE_DISABLED_ATTACTORS_ON_OBJECT:
            CollectParameters(2);
            pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

            pObject->m_nObjectFlags.bEnableDisabledAttractors = ScriptParams[1];
            return 0;
        case COMMAND_LOAD_SCENE_IN_DIRECTION:
            CollectParameters(4);
            {
                CVector vecDiff;
                vec.x = *(float*)&ScriptParams[0];
                vec.y = *(float*)&ScriptParams[1];
                vec.z = *(float*)&ScriptParams[2];

                float fHeading = *(float*)&ScriptParams[3];

                CTimer::Stop();
                CRenderer::RequestObjectsInDirection(vec, DEGTORAD(fHeading), STRFLAG_LOADSCENE);
                CStreaming::LoadScene(vec);
                CTimer::Update();
            }
            return 0;
        case COMMAND_IS_PLAYER_USING_JETPACK:
            CollectParameters(1);
            pPed = CWorld::Players[ScriptParams[0]].pPed;

            LatestCmpFlagResult = pPed->GetPedIntelligence()->GetTaskJetPack() != NULL;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_BLOCK_VEHICLE_MODEL:
            return 0;
        case COMMAND_CLEAR_THIS_PRINT_BIG_NOW:
            CollectParameters(1);
            {
                uint32 nBigMessageRow = ScriptParams[0];

                CMessages::ClearThisBigPrintNow(nBigMessageRow - 1);
            }
            return 0;
        case COMMAND_HAS_LANGUAGE_CHANGED:
            LatestCmpFlagResult = FrontEndMenuManager.HasLanguageChanged();
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_INCREMENT_INT_STAT_NO_MESSAGE:
            CollectParameters(2);
            CStats::IncrementStat(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_SET_EXTRA_CAR_COLOURS:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            pVehicle->m_colour3 = ScriptParams[1];
            pVehicle->m_colour4 = ScriptParams[2];
            return 0;
        case COMMAND_GET_EXTRA_CAR_COLOURS:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            ScriptParams[0] = pVehicle->m_colour3;
            ScriptParams[1] = pVehicle->m_colour4;
            StoreParameters(2);
            return 0;
        case COMMAND_MANAGE_ALL_POPULATION:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_NO_RESPRAYS:
            CollectParameters(1);
            CGarages::NoResprays = ScriptParams[0];
            CGarages::AllRespraysCloseOrOpen(!CGarages::NoResprays);
            return 0;
        case COMMAND_HAS_CAR_BEEN_RESPRAYED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            LatestCmpFlagResult = FALSE;
            if (pVehicle->m_nVehicleFlags.bHasBeenResprayed)
            {
                LatestCmpFlagResult = TRUE;
                pVehicle->m_nVehicleFlags.bHasBeenResprayed = false;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ATTACH_MISSION_AUDIO_TO_CAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

            AudioEngine.AttachMissionAudioToPhysical(ScriptParams[0] - 1, pVehicle);
            return 0;
        case COMMAND_SET_HAS_BEEN_OWNED_FOR_CAR_GENERATOR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_UP_CONVERSATION_NODE_WITH_SCRIPTED_SPEECH:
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
        case COMMAND_SET_AREA_NAME:
        {
            char ZoneLabel[8];
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);

            char* pZoneName = TheText.Get(ZoneLabel);

            CHud::SetZoneName(pZoneName);
        }
            return 0;
        case COMMAND_TASK_PLAY_ANIM_SECONDARY:
            PlayAnimScriptCommand(CurrCommand);
            return 0;
        case COMMAND_IS_CHAR_TOUCHING_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                CPed* pPed2 = CPools::GetPedPool().GetAt(ScriptParams[1]);
                CVehicle* pVehicle2 = NULL;
                LatestCmpFlagResult = FALSE;

                if (pPed->m_nPedFlags.bInVehicle)
                    pVehicle = pPed->m_pMyVehicle;

                if (pPed2->m_nPedFlags.bInVehicle)
                    pVehicle2 = pPed2->m_pMyVehicle;

                if (pVehicle && pVehicle2)
                {
                    if (pVehicle->GetHasCollidedWith(pVehicle2) || pVehicle2->GetHasCollidedWith(pVehicle))
                        LatestCmpFlagResult = TRUE;
                }
                else if (pVehicle)
                {
                    if (pPed2->GetHasCollidedWith(pVehicle))
                        LatestCmpFlagResult = TRUE;
                }
                else if (pVehicle2)
                {
                    if (pPed->GetHasCollidedWith(pVehicle2))
                        LatestCmpFlagResult = TRUE;
                }
                else if (pPed->GetHasCollidedWith(pPed2))
                    LatestCmpFlagResult = TRUE;
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_DISABLE_HELI_AUDIO:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            if (ScriptParams[1])
            {
                pVehicle->m_VehicleAudioEntity.EnableHelicoptor();
            }
            else
            {
                pVehicle->m_VehicleAudioEntity.DisableHelicoptor();
            }
            return 0;
        case COMMAND_TASK_HAND_GESTURE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TAKE_PHOTO:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_INCREMENT_FLOAT_STAT_NO_MESSAGE:
            CollectParameters(2);
            {
                const float fInc = *(float*)&ScriptParams[1];

                CStats::IncrementStat(ScriptParams[0], fInc);
            }
            return 0;
        case COMMAND_SET_PLAYER_GROUP_TO_FOLLOW_ALWAYS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IMPROVE_CAR_BY_CHEATING:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            pVehicle->m_nVehicleFlags.bUseCarCheats = ScriptParams[1];
            return 0;
        case COMMAND_CHANGE_CAR_COLOUR_FROM_MENU:
            CollectParameters(4);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

            new_car_colour = CMenuSystem::GetCarColourFromGrid(ScriptParams[0], ScriptParams[3]);
            if (ScriptParams[2] == 1)
            {
                pVehicle->m_colour1 = new_car_colour;
            }
            else
            {
                pVehicle->m_colour2 = new_car_colour;
            }
            return 0;
        case COMMAND_HIGHLIGHT_MENU_ITEM:
            CollectParameters(3);
            {
                int32 nMenuID = ScriptParams[0];
                int32 nItemNum = ScriptParams[1];
                bool bHighlight = ScriptParams[2];

                CMenuSystem::HighlightOneItem(nMenuID, nItemNum, bHighlight);
            }
            return 0;
        case COMMAND_SET_DISABLE_MILITARY_ZONES:
            CollectParameters(1);
            CCullZones::bMilitaryZonesDisabled = ScriptParams[0];
            return 0;
        case COMMAND_SET_CAMERA_POSITION_UNFIXED:
            CollectParameters(2);
            {
                float fAlpha = *(float*)&ScriptParams[0];
                float fBeta = *(float*)&ScriptParams[1];

                TheCamera.Cams[TheCamera.ActiveCam].Alpha = fAlpha;
                TheCamera.Cams[TheCamera.ActiveCam].Beta = fBeta;

                if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
                {
                    TheCamera.Cams[TheCamera.ActiveCam].Process_FollowPed_SA(FindPlayerPed()->GetPosition(), 0.0f, 0.0f, 0.0f, true);
                }
                else if (FindPlayerVehicle() &&
                         (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_BEHINDBOAT ||
                          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_BEHINDCAR))
                {
                    TheCamera.Cams[TheCamera.ActiveCam].Process_FollowCar_SA(FindPlayerVehicle()->GetPosition(), 0.0f, 0.0f, 0.0f, true);
                }
            }
            return 0;
        case COMMAND_SET_RADIO_TO_PLAYERS_FAVOURITE_STATION:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_DEATH_WEAPONS_PERSIST:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            pPed->m_nPedFlags.bDeathPickupsPersist = (bool)ScriptParams[1];
            return 0;
    }
    return -1;
}
