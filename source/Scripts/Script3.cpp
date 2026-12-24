#include "../Animation/AnimManager.h"
#include "../Collision/ColPoint.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Renderer/World/Coronas.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Garages.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/Clock.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Script.h"

int8 CRunningScript::ProcessCommands500To599(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObj;
    char* pString;
    char TextLabel[10];
    char ModelFilename[15];
    CVector vCarUp;
    CVector FirstPedCoors, SecondPedCoors;
    CVector Diff;
    int32 ActualIndex, PickupIndex;
    float NumberToSquareRoot, FloatResult;
    float NewX, NewY, NewZ;
    float RandomFloat;
    int32 RandomInt;
    uint8 CharLoop;
    uint16 loop;
    int32 ModelIndex, ArrayIndex;
    bool bFound;
    uint32 UniqueID;
    int32 PlayerSlot;
    float MaxX;
    float MaxY;
    float MaxZ;
    float MinX;
    float MinY;
    float MinZ;
    float temp_float;

    switch (CurrCommand)
    {
        case COMMAND_IS_CAR_UPSIDEDOWN:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            vCarUp = pVehicle->GetMatrix().GetUp();
            if (vCarUp.z <= UPSIDEDOWN_CAR_MAX_UP_Z)
                LatestCmpFlagResult = true;
            else
                LatestCmpFlagResult = false;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_PLAYER_CHAR:
            CollectParameters(1);
            ScriptParams[0] = CPools::GetPedPool().GetIndex(CWorld::Players[ScriptParams[0]].pPed);
            StoreParameters(1);
            return 0;
        case COMMAND_CANCEL_OVERRIDE_RESTART:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_POLICE_IGNORE_PLAYER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_START_KILL_FRENZY:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(8);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_READ_KILL_FRENZY_STATUS:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SQRT:
            CollectParameters(1);
            NumberToSquareRoot = *(float*)&ScriptParams[0];
            FloatResult = CMaths::Sqrt(NumberToSquareRoot);
            *(float*)&ScriptParams[0] = FloatResult;
            StoreParameters(1);
            return 0;
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_2D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_2D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CAR_2D:
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D:
            LocateCharCarCommand(CurrCommand);
            return 0;
        case COMMAND_GENERATE_RANDOM_FLOAT_IN_RANGE:
            CollectParameters(2);
            RandomFloat = CGeneral::GetRandomNumberInRange(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1]);
            *(float*)&ScriptParams[0] = RandomFloat;
            StoreParameters(1);
            return 0;
        case COMMAND_GENERATE_RANDOM_INT_IN_RANGE:
            CollectParameters(2);
            RandomInt = CGeneral::GetRandomNumberInRange(ScriptParams[0], ScriptParams[1]);
            ScriptParams[0] = RandomInt;
            StoreParameters(1);
            return 0;
        case COMMAND_LOCK_CAR_DOORS:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle)
                pVehicle->SetCarDoorLocks((eCarLockState)ScriptParams[1]);
            return 0;
        case COMMAND_EXPLODE_CAR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->BlowUpCar(NULL, false);
            return 0;
        case COMMAND_ADD_EXPLOSION:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ScriptParams[3], CVector(NewX, NewY, NewZ), 0, true, -1.0f, false);
            return 0;
        case COMMAND_IS_CAR_UPRIGHT:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            vCarUp = pVehicle->GetMatrix().GetUp();
            if (vCarUp.z >= 0.0f)
                LatestCmpFlagResult = true;
            else
                LatestCmpFlagResult = false;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CREATE_PICKUP:
            CollectParameters(5);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            NewX = *(float*)&ScriptParams[2];
            NewY = *(float*)&ScriptParams[3];
            NewZ = *(float*)&ScriptParams[4];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
            PickupIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
            ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), ModelIndex, ScriptParams[1], 0, 0, false, NULL);
            StoreParameters(1);
            return 0;
        case COMMAND_HAS_PICKUP_BEEN_COLLECTED:
            CollectParameters(1);
            if (CPickups::IsPickUpPickedUp(ScriptParams[0]))
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_PICKUP:
            CollectParameters(1);
            CPickups::RemovePickUp(ScriptParams[0]);
            return 0;
        case COMMAND_SET_TAXI_LIGHTS:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                ((CAutomobile*)pVehicle)->SetTaxiLight(true);
            else
                ((CAutomobile*)pVehicle)->SetTaxiLight(false);
            return 0;
        case COMMAND_PRINT_BIG_Q:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(2);
            CMessages::AddBigMessageQ(pString, ScriptParams[0], ScriptParams[1] - 1);
            return 0;
        case COMMAND_SET_TARGET_CAR_FOR_MISSION_GARAGE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CAR_IN_MISSION_GARAGE:
            return 0;
        case COMMAND_APPLY_BRAKES_TO_PLAYERS_CAR:
            CollectParameters(2);
            if (ScriptParams[1])
                CPad::GetPad(ScriptParams[0])->bApplyBrakes = true;
            else
                CPad::GetPad(ScriptParams[0])->bApplyBrakes = false;
            return 0;
        case COMMAND_SET_CHAR_HEALTH:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] == 0)
            {
                CTask* pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false);
                CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
            else if (pPed->IsPlayer())
            {
                PlayerSlot = CWorld::FindPlayerSlotWithPedPointer(pPed);
                pPed->m_nHealth = MIN(CWorld::Players[PlayerSlot].MaxHealth, ScriptParams[1]);
            }
            else
            {
                pPed->m_nHealth = ScriptParams[1];
                if (pPed->m_nMaxHealth == 100.0f)
                    pPed->m_nMaxHealth = ScriptParams[1];
            }
            return 0;
        case COMMAND_SET_CAR_HEALTH:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_nHealth = ScriptParams[1];
            return 0;
        case COMMAND_GET_CHAR_HEALTH:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pPed->m_nHealth;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_CAR_HEALTH:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = pVehicle->m_nHealth;
            StoreParameters(1);
            return 0;
        case COMMAND_CHANGE_CAR_COLOUR:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->m_colour1 = ScriptParams[1];
            pVehicle->m_colour2 = ScriptParams[2];
            return 0;
        case COMMAND_SWITCH_PED_ROADS_ON:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_PED_ROADS_OFF:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_SCRIPT_POLICE_HELI_TO_CHASE_CHAR:
            return 0;
        case COMMAND_SET_GANG_PED_MODELS:
            CollectParameters(3);
            return 0;
        case COMMAND_SET_GANG_CAR_MODEL:
            CollectParameters(2);
            return 0;
        case COMMAND_SET_GANG_WEAPONS:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_TOUCHING_OBJECT_ON_FOOT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                LatestCmpFlagResult = FALSE;
            else if (pPed->GetHasCollidedWith(pObj))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_SPECIAL_CHARACTER:
            CollectParameters(1);
            ScriptParams[0]--;
            ReadTextLabelFromScript(ModelFilename, SCRIPT_TEXT_LABEL_LENGTH);
            for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
            {
                if (ModelFilename[CharLoop] >= 'A' && ModelFilename[CharLoop] <= 'Z')
                    ModelFilename[CharLoop] += 'a' - 'A';
            }
            CStreaming::RequestSpecialChar(ScriptParams[0], ModelFilename, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            CTheScripts::ScriptResourceManager.AddToResourceManager(ScriptParams[0] + MODEL_SPECIAL01, SCRIPT_RESOURCE_MODEL, this);
            return 0;
        case COMMAND_HAS_SPECIAL_CHARACTER_LOADED:
            CollectParameters(1);
            ScriptParams[0]--;
            LatestCmpFlagResult = FALSE;
            if (CStreaming::HasSpecialCharLoaded(ScriptParams[0]))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_PLAYER_IN_REMOTE_MODE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_CUTSCENE_OFFSET:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_ANIM_GROUP_FOR_CHAR:
        {
            char AnimGroupName[16];

            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
            loop = 0;
            bFound = false;
            while (loop < CAnimManager::GetNumAnimAssocDefinitions() && !bFound)
            {
                if (!StrICmp(AnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)loop)))
                    bFound = true;
                else
                    loop++;
            }
            pPed->m_motionAnimGroup = (AssocGroupId)loop;
            return 0;
        }
        case COMMAND_REQUEST_MODEL:
            CollectParameters(1);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            CStreaming::RequestModel(ModelIndex, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            CTheScripts::ScriptResourceManager.AddToResourceManager(ModelIndex, SCRIPT_RESOURCE_MODEL, this);
            return 0;
        case COMMAND_HAS_MODEL_LOADED:
            CollectParameters(1);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            LatestCmpFlagResult = FALSE;
            if (CStreaming::HasModelLoaded(ModelIndex))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_MARK_MODEL_AS_NO_LONGER_NEEDED:
            CollectParameters(1);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(ModelIndex, SCRIPT_RESOURCE_MODEL, this))
                CStreaming::SetMissionDoesntRequireModel(ModelIndex);
            return 0;
        case COMMAND_DRAW_CORONA:
            CollectParameters(9);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
#if defined(GTA_PORT)
            UniqueID = (uint32)(int64)((NewY - -WORLD_HALF_SIZE) * SCRIPT_CORONA_ID_ROW_SIZE);
            UniqueID = (uint32)(int64)(UniqueID + (NewX - -WORLD_HALF_SIZE));
#else
            UniqueID = (uint32)((NewY - -WORLD_HALF_SIZE) * SCRIPT_CORONA_ID_ROW_SIZE);
            UniqueID += NewX - -WORLD_HALF_SIZE;
#endif
            UniqueID += (uintptr_t)this + (uintptr_t)PCPointer;
            CCoronas::RegisterCorona(UniqueID, NULL, ScriptParams[6], ScriptParams[7], ScriptParams[8], 255, CVector(NewX, NewY, NewZ), *(float*)&ScriptParams[3], 450.0f,
                                     ScriptParams[4], ScriptParams[5], CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            return 0;
        case COMMAND_DRAW_LIGHT:
            return 0;
        case COMMAND_STORE_CLOCK:
            CClock::StoreClock();
            return 0;
        case COMMAND_RESTORE_CLOCK:
            CClock::RestoreClock();
            return 0;
        case COMMAND_IS_PLAYER_PLAYING:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CWorld::Players[ScriptParams[0]].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands600To699(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed* pPed;
    int32 GarageIndex;
    float NewX, NewY, NewZ;
    int32 BlipIndex, ActualIndex;
    char GarageName[10];
    int32 ArrayIndex;

    switch (CurrCommand)
    {
        case COMMAND_GET_CONTROLLER_MODE:
            ScriptParams[0] = 0;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAN_RESPRAY_CAR:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bShouldNotChangeColour = false;
            else
                ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bShouldNotChangeColour = true;
            return 0;
        case COMMAND_UNLOAD_SPECIAL_CHARACTER:
            CollectParameters(1);
            ScriptParams[0]--;
            if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(ScriptParams[0] + MODEL_SPECIAL01, SCRIPT_RESOURCE_MODEL, this))
                CStreaming::SetMissionDoesntRequireSpecialChar(ScriptParams[0]);
            return 0;
        case COMMAND_RESET_NUM_OF_MODELS_KILLED_BY_PLAYER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NUM_OF_MODELS_KILLED_BY_PLAYER:
        {
            CollectParameters(2);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ACTIVATE_GARAGE:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            if (GarageIndex >= 0)
                CGarages::ActivateGarage(GarageIndex);
            return 0;
        case COMMAND_CREATE_OBJECT_NO_OFFSET:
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
        case COMMAND_IS_CHAR_STOPPED:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (CTheScripts::IsPedStopped(pPed))
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SWITCH_WIDESCREEN:
            CollectParameters(1);
            if (ScriptParams[0])
                TheCamera.SetWideScreenOn();
            else
                TheCamera.SetWideScreenOff();
            return 0;
        case COMMAND_ADD_SPRITE_BLIP_FOR_CAR:
        case COMMAND_ADD_SPRITE_BLIP_FOR_CHAR:
            return 0;
        case COMMAND_ADD_SPRITE_BLIP_FOR_CONTACT_POINT:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_CONTACT, CVector(NewX, NewY, NewZ), BLIP_COLOUR_BLUE, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_ADD_SPRITE_BLIP_FOR_COORD:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            BlipIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
            BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), BLIP_COLOUR_RED_ALT, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_ONLY_DAMAGED_BY_PLAYER:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
            else
                pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
            return 0;
        case COMMAND_SET_CAR_ONLY_DAMAGED_BY_PLAYER:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
            else
                pVehicle->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
            return 0;
        case COMMAND_SET_CHAR_PROOFS:
            CollectParameters(6);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
            else
                pPed->m_nPhysicalFlags.bNotDamagedByBullets = false;
            if (ScriptParams[2])
                pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
            else
                pPed->m_nPhysicalFlags.bNotDamagedByFlames = false;
            if (ScriptParams[3])
                pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
            else
                pPed->m_nPhysicalFlags.bIgnoresExplosions = false;
            if (ScriptParams[4])
                pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
            else
                pPed->m_nPhysicalFlags.bNotDamagedByCollisions = false;
            if (ScriptParams[5])
                pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;
            else
                pPed->m_nPhysicalFlags.bNotDamagedByMelee = false;
            return 0;
        case COMMAND_SET_CAR_PROOFS:
            CollectParameters(6);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = true;
            else
                pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = false;
            if (ScriptParams[2])
                pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = true;
            else
                pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = false;
            if (ScriptParams[3])
                pVehicle->m_nPhysicalFlags.bIgnoresExplosions = true;
            else
                pVehicle->m_nPhysicalFlags.bIgnoresExplosions = false;
            if (ScriptParams[4])
                pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = true;
            else
                pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = false;
            if (ScriptParams[5])
                pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = true;
            else
                pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = false;
            return 0;
        case COMMAND_DEACTIVATE_GARAGE:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            if (GarageIndex >= 0)
                CGarages::DeActivateGarage(GarageIndex);
            return 0;
    }
    return -1;
}

int8 CRunningScript::ProcessCommands700To799(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObj;
    float NewX, NewY, NewZ;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    int32 ActualIndex, PickupIndex;
    int16 GarageIndex;
    char GarageName[10];
    char* pString;
    char TextLabel[10];
    CVector TempCoors;
    CNodeAddress ResultNode;
    float GroundZ;
    bool FoundGround;
    float WaterHeight = 0.0f;
    float XComp, YComp;
    float Length;
    float fResult;

    switch (CurrCommand)
    {
        case COMMAND_IS_CAR_IN_WATER:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pVehicle)
            {
                if (pVehicle->m_nPhysicalFlags.bIsInWater)
                    LatestCmpFlagResult = true;
                else if (pVehicle->GetModelIndex() == MODEL_VORTEX)
                {
                    if (((CAutomobile*)pVehicle)->m_aWheelRatios[0] < 1.0f)
                    {
                        if (g_surfaceInfos.IsShallowWater(((CAutomobile*)pVehicle)->m_aWheelColPoints[0].GetSurfaceTypeB()))
                            LatestCmpFlagResult = true;
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CLOSEST_CHAR_NODE:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ResultNode = ThePaths.FindNodeClosestToCoors(CVector(NewX, NewY, NewZ), PFGRAPH_PEDS, PF_HUGE_DIST, true, false, false, false, false);
            if (ResultNode.IsEmpty())
            {
                temp_float = 0.0f;
                ScriptParams[0] = *(int32*)&temp_float;
                ScriptParams[1] = *(int32*)&temp_float;
                ScriptParams[2] = *(int32*)&temp_float;
                LatestCmpFlagResult = false;
            }
            else
            {
                CVector Te = ThePaths.FindNodePointer(ResultNode)->GetCoors();
                *(float*)&ScriptParams[0] = Te.x;
                *(float*)&ScriptParams[1] = Te.y;
                *(float*)&ScriptParams[2] = Te.z;
                LatestCmpFlagResult = true;
            }
            StoreParameters(3);
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CLOSEST_CAR_NODE:
        {
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ResultNode = ThePaths.FindNodeClosestToCoors(CVector(NewX, NewY, NewZ), PFGRAPH_CARS, PF_HUGE_DIST, false, true, false, false, false);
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
                // temp_float's zero, as in case 704 (libGTASA's DW_AT_const_value 0 for temp_float)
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
        case COMMAND_CAR_GOTO_COORDINATES_ACCURATE:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CAR_ON_SCREEN:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (TheCamera.IsSphereVisible(pVehicle->GetBoundCentre(), pVehicle->GetBoundRadius()))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_ON_SCREEN:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (TheCamera.IsSphereVisible(pPed->GetBoundCentre(), pPed->GetBoundRadius()))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_OBJECT_ON_SCREEN:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (TheCamera.IsSphereVisible(pObj->GetBoundCentre(), pObj->GetBoundRadius()))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_GROUND_Z_FOR_3D_COORD:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            GroundZ = CWorld::FindGroundZFor3DCoord(NewX, NewY, NewZ, &FoundGround, NULL);
            *(float*)&ScriptParams[0] = GroundZ;
            StoreParameters(1);
            return 0;
        case COMMAND_START_SCRIPT_FIRE:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ScriptParams[0] = gFireManager.StartScriptFire(CVector(NewX, NewY, NewZ), NULL, FIRE_DEFAULT_SIZE, true, ScriptParams[3], ScriptParams[4]);
            StoreParameters(1);
            return 0;
        case COMMAND_IS_SCRIPT_FIRE_EXTINGUISHED:
            CollectParameters(1);
            ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);
            LatestCmpFlagResult = false;
            if (ActualIndex >= 0 && ActualIndex < MAX_NUM_FIRES)
            {
                if (gFireManager.IsScriptFireExtinguished(ActualIndex))
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_SCRIPT_FIRE:
            CollectParameters(1);
            ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);
            if (ActualIndex >= 0 && ActualIndex < MAX_NUM_FIRES)
                gFireManager.RemoveScriptFire(ActualIndex);
            return 0;
        case COMMAND_BOAT_GOTO_COORDS:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_BOAT_STOP:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_SHOOTING_IN_AREA:
            CollectParameters(6);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed->m_nPedFlags.bFiringWeapon && pPed->IsWithinArea(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]))
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            if (ScriptParams[5])
                CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3],
                                                    *(float*)&ScriptParams[4], SCRIPT_FIND_GROUND_Z);
            return 0;
        case COMMAND_IS_CURRENT_CHAR_WEAPON:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (ScriptParams[1] == WEAPONTYPE_ANYMELEE && pPed->GetWeapon()->IsTypeMelee())
                LatestCmpFlagResult = true;
            else if (pPed->GetWeapon()->m_eWeaponType == ScriptParams[1])
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_BOAT_CRUISE_SPEED:
            // a boat without a player doesn't sail
            CollectParameters(2);
            return 0;
        case COMMAND_GET_RANDOM_CHAR_IN_ZONE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(3);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_SHOOTING:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed->m_nPedFlags.bFiringWeapon)
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_CREATE_MONEY_PICKUP:
            CollectParameters(5);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
            PickupIndex = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
            if (ScriptParams[4])
                ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MODEL_MONEY, PICKUP_MONEY_DOESNTDISAPPEAR, ScriptParams[3], 0, false, NULL);
            else
                ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MODEL_MONEY, PICKUP_MONEY, ScriptParams[3], 0, false, NULL);
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_ACCURACY:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->SetShootingAccuracy(ScriptParams[1]);
            return 0;
        case COMMAND_GET_CAR_SPEED:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            *(float*)&ScriptParams[0] = pVehicle->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND;
            StoreParameters(1);
            return 0;
        case COMMAND_LOAD_CUTSCENE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_CUTSCENE_OBJECT:
        case COMMAND_SET_CUTSCENE_ANIM:
            return 0;
        case COMMAND_START_CUTSCENE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CUTSCENE_TIME:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_HAS_CUTSCENE_FINISHED:
        {
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_CLEAR_CUTSCENE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_RESTORE_CAMERA_JUMPCUT:
            TheCamera.RestoreWithJumpCut();
            return 0;
        case COMMAND_CREATE_COLLECTABLE1:
            CollectParameters(3);
            return 0;
        case COMMAND_SET_COLLECTABLE1_TOTAL:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_PROJECTILE_IN_AREA:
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
            LatestCmpFlagResult = false;
            if (CProjectileInfo::IsProjectileInRange(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, false))
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_CHAR_MODEL:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed->GetModelIndex() == ScriptParams[1])
                LatestCmpFlagResult = true;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_SPECIAL_MODEL:
            return 0;
        case COMMAND_SIN:
            CollectParameters(1);
            *(float*)&ScriptParams[0] = CMaths::Sin(DEGTORAD(*(float*)&ScriptParams[0]));
            StoreParameters(1);
            return 0;
        case COMMAND_COS:
            CollectParameters(1);
            *(float*)&ScriptParams[0] = CMaths::Cos(DEGTORAD(*(float*)&ScriptParams[0]));
            StoreParameters(1);
            return 0;
        case COMMAND_GET_CAR_FORWARD_X:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            XComp = pVehicle->GetMatrix().GetForward().x;
            YComp = pVehicle->GetMatrix().GetForward().y;
            Length = CMaths::Sqrt(XComp * XComp + YComp * YComp);
            fResult = XComp / Length;
            *(float*)&ScriptParams[0] = fResult;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_CAR_FORWARD_Y:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            XComp = pVehicle->GetMatrix().GetForward().x;
            YComp = pVehicle->GetMatrix().GetForward().y;
            Length = CMaths::Sqrt(XComp * XComp + YComp * YComp);
            fResult = YComp / Length;
            *(float*)&ScriptParams[0] = fResult;
            StoreParameters(1);
            return 0;
        case COMMAND_CHANGE_GARAGE_TYPE:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            CollectParameters(1);
            if (GarageIndex >= 0)
                CGarages::ChangeGarageType(GarageIndex, ScriptParams[0], 0);
            return 0;
        case COMMAND_PRINT_WITH_2_NUMBERS_NOW:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(4);
            CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[2], ScriptParams[3], ScriptParams[0], ScriptParams[1], -1, -1, -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_WITH_3_NUMBERS:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(5);
            CMessages::AddMessageWithNumber(pString, ScriptParams[3], ScriptParams[4], ScriptParams[0], ScriptParams[1], ScriptParams[2], -1, -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_WITH_4_NUMBERS:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(6);
            CMessages::AddMessageWithNumber(pString, ScriptParams[4], ScriptParams[5], ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3], -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_WITH_4_NUMBERS_NOW:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(6);
            CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[4], ScriptParams[5], ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3], -1, -1);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PRINT_WITH_6_NUMBERS:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(8);
            CMessages::AddMessageWithNumber(pString, ScriptParams[6], ScriptParams[7], ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4],
                                            ScriptParams[5]);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        case COMMAND_PLAYER_MADE_PROGRESS:
            CollectParameters(1);
            CStats::IncrementStat(PROGRESS_MADE, ScriptParams[0]);
            return 0;
        case COMMAND_SET_PROGRESS_TOTAL:
            CollectParameters(1);
            CStats::SetStatValue(TOTAL_PROGRESS, ScriptParams[0]);
            return 0;
        case COMMAND_REGISTER_MISSION_GIVEN:
            CStats::IncrementStat(MISSIONS_ATTEMPTED, 1.0f);
            return 0;
        case COMMAND_REGISTER_MISSION_PASSED:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_RUNNING:
            return 0;
        case COMMAND_REMOVE_ALL_SCRIPT_FIRES:
            gFireManager.RemoveAllScriptFires();
            return 0;
        case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_WEAPON:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pPed)
            {
                if (ScriptParams[1] == WEAPONTYPE_ANYMELEE || ScriptParams[1] == WEAPONTYPE_ANYWEAPON)
                {
                    if (CTheScripts::CheckDamagedWeaponType(pPed->LastDamagedWeaponType, ScriptParams[1]))
                        LatestCmpFlagResult = true;
                }
                else if (pPed->LastDamagedWeaponType == ScriptParams[1])
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_WEAPON:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = false;
            if (pVehicle)
            {
                if (ScriptParams[1] == WEAPONTYPE_ANYMELEE || ScriptParams[1] == WEAPONTYPE_ANYWEAPON)
                {
                    if (CTheScripts::CheckDamagedWeaponType(pVehicle->LastDamagedWeaponType, ScriptParams[1]))
                        LatestCmpFlagResult = true;
                }
                else if (pVehicle->LastDamagedWeaponType == ScriptParams[1])
                    LatestCmpFlagResult = true;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
    }
    return -1;
}
