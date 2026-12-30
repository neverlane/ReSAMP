#include "../Animation/RpAnimBlend.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Quaternion.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedPlacement.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Route.h"
#include "../Peds/Tasks/TaskAnims.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Peds/Tasks/TaskJumpFall.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Renderer/Font.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Train.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/2dEffect.h"
#include "../World/Buildings/IplStore.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Glass.h"
#include "../World/Objects/BreakObject.h"
#include "../World/Objects/Object.h"
#include "../World/Objects/ObjectData.h"
#include "../World/Pools.h"
#include "../World/Ropes.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Script.h"

#include <stdlib.h>
#include <string.h>

const float default_object_activation_range = 5.0f;

void CRunningScript::ScriptTaskPickUpObject(int32 CurrCommand)
{
    CObject* pObj;
    CPed* pPed;
    float NewX, NewY, NewZ;
    CVector TempVec;
    char AnimName[24], AnimGroupName[16];
    CTask* pTaskSecond;

    CollectParameters(7);

    const int iPedID = ScriptParams[0];
    pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
    NewX = *(float*)&ScriptParams[2];
    NewY = *(float*)&ScriptParams[3];
    NewZ = *(float*)&ScriptParams[4];
    TempVec = CVector(NewX, NewY, NewZ);
    const uint8 nBone = ScriptParams[5];
    const uint8 nOrientateFlags = ScriptParams[6];
    const AnimationId nAnimId = ANIM_STD_NUM;

    ReadTextLabelFromScript(AnimName, sizeof(AnimName));
    ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);

    bool bUseBlankId = false;
    if (strcmp(AnimName, "NULL") == 0)
        bUseBlankId = true;
    else if (strcmp(AnimGroupName, "NULL") == 0)
        bUseBlankId = true;

    int32 flags;
    CollectParameters(1);
    flags = ABA_FLAG_ISPARTIAL;
    if (!ScriptParams[0])
        flags = ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE;

    if (bUseBlankId)
        pTaskSecond = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, nAnimId, ANIM_STD_PED, false);
    else
        pTaskSecond = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, AnimName, AnimGroupName, flags);

    if (iPedID != -1)
    {
        pPed = CPools::GetPedPool().GetAt(iPedID);
        if (CurrCommand == COMMAND_TASK_PICK_UP_OBJECT)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTaskSecond);
        else
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(pTaskSecond);
        {
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            if (iVacantSlot >= 0)
                CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, pTaskSecond);
        }
    }
    else
    {
        // no sequences to add it to
        delete pTaskSecond;
    }
}

int8 CRunningScript::ProcessCommands1800To1899(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed* pPed;
    CVehicle* pVehicle;
    CEntity* pEntityBeingHeld;
    CObject* pObj;
    CVector TempVec, CentreVec, VecDiff;
    float temp_float, Radius;
    int16 ZoneIndex;
    char ZoneLabel[10];
    float CentreX, CentreY;
    float Width, Height;
    int32 RandomCarIndex, CarPoolIndex;
    float fHeading;
    int32 loop;
    CTask* pTask;
    float ClosestDistance, Distance;
    uint32 ItemID;
    char AnimName[24], AnimGroupName[16];
    int32 ModelIndex;
    float NewX;
    float NewY;
    float NewZ;

    switch (CurrCommand)
    {
        case COMMAND_CLEAR_CHAR_DECISION_MAKER_EVENT_RESPONSE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ADD_CHAR_DECISION_MAKER_EVENT_RESPONSE:
        {
            CollectParameters(9);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_PICK_UP_OBJECT:
            ScriptTaskPickUpObject(CurrCommand);
            return 0;
        case COMMAND_DROP_OBJECT:
        {
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            bool bAtSpeed = false;
            if (ScriptParams[1])
                bAtSpeed = true;
            if (pPed->GetPedIntelligence()->GetTaskHold(false))
                pPed->GetPedIntelligence()->GetTaskHold(false)->DropEntity(pPed, bAtSpeed);
            return 0;
        }
        case COMMAND_EXPLODE_CAR_IN_CUTSCENE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetCanBeDamaged(true);
            pVehicle->BlowUpCar(NULL, true);
            return 0;
        case COMMAND_BUILD_PLAYER_MODEL:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLANE_ATTACK_PLAYER:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLANE_FLY_IN_DIRECTION:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLANE_FOLLOW_ENTITY:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ALLOCATE_SCRIPT_TO_PED_GENERATOR:
            return 0;
        case COMMAND_ALLOCATE_SCRIPT_TO_RANDOM_PED:
            return 0;
        case COMMAND_TASK_DRIVE_BY:
        {
            CollectParameters(10);
            // only the player: npcs would need the target and LookForTarget, the player aims with the camera
            pPed = ScriptParams[0] != -1 ? CPools::GetPedPool().GetAt(ScriptParams[0]) : NULL;
            if (pPed == NULL || !pPed->IsPlayer())
            {
                CommandNotSupported(CurrCommand);
                return 0;
            }
            const CTask* pCurrent = pPed->GetPedIntelligence()->GetTaskPrimary();
            if (pCurrent && pCurrent->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
                return 0;
            pTask = new CTaskSimpleGangDriveBy(*(float*)&ScriptParams[6], ScriptParams[9], ScriptParams[7], ScriptParams[8] != 0);
            ((CTaskSimpleGangDriveBy*)pTask)->SetFromScriptCommand(true);
            GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_STAY_IN_SLOW_LANE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TAKE_REMOTE_CONTROL_OF_CAR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CLOSEST_OBJECT_OF_TYPE_SMASHED_OR_DAMAGED:
        {
            CollectParameters(7);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            Radius = *(float*)&ScriptParams[3];
            ModelIndex = ScriptParams[4];
            if (ModelIndex < 0)
                ModelIndex = CTheScripts::UsedObjectArray[-ModelIndex].Index;
            pObj = (CObject*)CWorld::FindNearestObjectOfType(ModelIndex, CVector(NewX, NewY, NewZ), Radius, false, false, false, false, true, true);
            LatestCmpFlagResult = FALSE;
            if (pObj && pObj->GetIsTypeObject())
            {
                if (pObj->m_nObjectFlags.bHasBeenShattered && ScriptParams[5])
                    LatestCmpFlagResult = TRUE;
                if (pObj->IsObjectDamaged() && ScriptParams[6])
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_START_SETTING_UP_CONVERSATION:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_UP_CONVERSATION_NODE:
            return 0;
        case COMMAND_FINISH_SETTING_UP_CONVERSATION:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CONVERSATION_AT_NODE:
        {
            CollectParameters(1);
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_CLEAR_ALL_CONVERSATIONS:
            return 0;
        case COMMAND_GET_CHAR_LIGHTING:
            return 0;
        case COMMAND_SET_CLOSEST_OBJECT_OF_TYPE_RENDER_SCORCHED:
            return 0;
        case COMMAND_GET_OBJECT_HEALTH:
            CollectParameters(1);
            ScriptParams[0] = CPools::GetObjectPool().GetAt(ScriptParams[0])->m_fHealth;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_OBJECT_HEALTH:
            CollectParameters(2);
            CPools::GetObjectPool().GetAt(ScriptParams[0])->m_fHealth = ScriptParams[1];
            return 0;
        case COMMAND_GET_VEHICLE_WHEEL_UPGRADE_CLASS:
            return 0;
        case COMMAND_GET_NUM_WHEELS_IN_UPGRADE_CLASS:
            return 0;
        case COMMAND_GET_WHEEL_IN_UPGRADE_CLASS:
            return 0;
        case COMMAND_BREAK_OBJECT:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (CGlass::IsObjectGlass(pObj))
            {
                CGlass::WindowRespondsToCollision(pObj, 99999.9f, CVector(0.0f, 0.0f, 0.0f), pObj->GetPosition(), false);
                pObj->m_nObjectFlags.bHasBeenShattered = true;
            }
            else
            {
                {
                    CVector vel;
                    vel.x = pObj->m_pObjectInfo->m_breakVelX;
                    vel.y = pObj->m_pObjectInfo->m_breakVelY;
                    vel.z = pObj->m_pObjectInfo->m_breakVelZ;
                    if (ScriptParams[1])
                        g_breakMan.Add(pObj, (rw::V3d*)&vel, pObj->m_pObjectInfo->m_breakVelRand, 1);
                    else
                        g_breakMan.Add(pObj, (rw::V3d*)&vel, pObj->m_pObjectInfo->m_breakVelRand, 0);
                }
                pObj->m_nFlags.bUsesCollision = false;
                pObj->m_nFlags.bIsVisible = false;
                if (!pObj->GetIsStatic())
                    pObj->RemoveFromMovingList();
                pObj->m_nFlags.bIsStatic = true;
                pObj->SetIgnoresExplosions(true);
                pObj->m_vecMoveSpeed.x = 0.0f;
                pObj->m_vecMoveSpeed.y = 0.0f;
                pObj->m_vecMoveSpeed.z = 0.0f;
                pObj->m_vecTurnSpeed.x = 0.0f;
                pObj->m_vecTurnSpeed.y = 0.0f;
                pObj->m_vecTurnSpeed.z = 0.0f;
                pObj->m_nObjectFlags.bHasBeenShattered = true;
                pObj->DeleteRwObject();
            }
            return 0;
        case COMMAND_HELI_ATTACK_PLAYER:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_HELI_FLY_IN_DIRECTION:
            return 0;
        case COMMAND_HELI_FOLLOW_ENTITY:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_POLICE_HELI_CHASE_ENTITY:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_UP_CONVERSATION_END_NODE:
            return 0;
        case COMMAND_TASK_USE_MOBILE_PHONE:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int state = ScriptParams[1];
            if (state > 0)
            {
                pTask = new CTaskComplexUseMobilePhone(-1);
                GivePedScriptedTask(iPedID, pTask, CurrCommand);
            }
            else
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                CTask* pTaskPrimary = pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
                if (pTaskPrimary && pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
                {
                    CTaskComplexUseMobilePhone* pTaskPhone = (CTaskComplexUseMobilePhone*)pTaskPrimary;
                    pTaskPhone->Stop(pPed);
                }
            }
            return 0;
        }
        case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_DRIVER:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            CTaskSimpleCarSetPedInAsDriver* pDriverTask = new CTaskSimpleCarSetPedInAsDriver(pVehicle, NULL);
            pDriverTask->SetIsWarpingPedIntoCar();
            GivePedScriptedTask(iPedID, pDriverTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_PASSENGER:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            int iTargetDoor = 0;
            const int iSeat = ScriptParams[2];
            if (iSeat >= 0)
                iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
            CTaskSimpleCarSetPedInAsPassenger* pPassengerTask = new CTaskSimpleCarSetPedInAsPassenger(pVehicle, iTargetDoor, NULL);
            pPassengerTask->SetIsWarpingPedIntoCar();
            GivePedScriptedTask(iPedID, pPassengerTask, CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_COPS_ON_BIKES:
            CollectParameters(1);
            if (ScriptParams[0])
                CStreaming::DisableCopBikes(false);
            else
                CStreaming::DisableCopBikes(true);
            return 0;
        case COMMAND_IS_FLAME_IN_ANGLED_AREA_2D:
        case COMMAND_IS_FLAME_IN_ANGLED_AREA_3D:
            FlameInAngledAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_ADD_STUCK_CAR_CHECK_WITH_WARP:
        {
            CollectParameters(7);

            bool bStuckFlag, bUpsideDownFlag, bInWaterFlag;
            int32 NumberOfNodesToCheck;

            bStuckFlag = FALSE;
            if (ScriptParams[3])
                bStuckFlag = TRUE;
            bUpsideDownFlag = FALSE;
            if (ScriptParams[4])
                bUpsideDownFlag = TRUE;
            bInWaterFlag = FALSE;
            if (ScriptParams[5])
                bInWaterFlag = TRUE;

            NumberOfNodesToCheck = ScriptParams[6];

            CTheScripts::StuckCars.AddCarToCheck(ScriptParams[0], *(float*)&ScriptParams[1], ScriptParams[2], TRUE, bStuckFlag, bUpsideDownFlag, bInWaterFlag,
                                                 NumberOfNodesToCheck);
            return 0;
        }
        case COMMAND_DAMAGE_CAR_PANEL:
        {
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            const ePanels iPanel = (ePanels)ScriptParams[1];
            ((CAutomobile*)pVehicle)->Damage.ApplyDamage((CAutomobile*)pVehicle, (tComponent)(iPanel + CT_PANEL_FRONT_LEFT), DAMAGE_THESHOLD, 1.0f);
            return 0;
        }
        case COMMAND_SET_CAR_ROLL:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            temp_float = *(float*)&ScriptParams[1];
            TempVec = pVehicle->GetPosition();
            fHeading = pVehicle->GetHeading();
            pVehicle->GetMatrix().SetRotateZ(fHeading);
            pVehicle->GetMatrix().RotateY(DEGTORAD(temp_float));
            pVehicle->GetMatrix().Translate(TempVec);
            return 0;
        case COMMAND_SUPPRESS_CAR_MODEL:
        case COMMAND_DONT_SUPPRESS_CAR_MODEL:
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        case COMMAND_DONT_SUPPRESS_ANY_CAR_MODELS:
            CommandNotSupported(CurrCommand);
            return 0;
        case COMMAND_IS_PS2_KEYBOARD_KEY_PRESSED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_IS_PS2_KEYBOARD_KEY_JUST_PRESSED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_IS_CHAR_HOLDING_OBJECT:
            CollectParameters(2);
            if (ScriptParams[0] >= 0)
                pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            else
                pPed = NULL;
            if (ScriptParams[1] >= 0)
                pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            else
                pObj = NULL;
            LatestCmpFlagResult = FALSE;
            if (pPed)
            {
                pEntityBeingHeld = NULL;
                if (pPed->GetPedIntelligence()->GetTaskHold(false) && pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed))
                    pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
                if (pObj)
                {
                    if (pObj == pEntityBeingHeld)
                        LatestCmpFlagResult = TRUE;
                }
                else
                {
                    if (pEntityBeingHeld)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
            {
                loop = CPools::GetPedPool().GetSize();
                while (loop-- && !LatestCmpFlagResult)
                {
                    pPed = CPools::GetPedPool().GetSlot(loop);
                    if (pPed)
                    {
                        pEntityBeingHeld = NULL;
                        if (pPed->GetPedIntelligence()->GetTaskHold(false) && pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed))
                            pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
                        if (pObj)
                        {
                            if (pObj == pEntityBeingHeld)
                                LatestCmpFlagResult = TRUE;
                        }
                        else
                        {
                            if (pEntityBeingHeld)
                                LatestCmpFlagResult = TRUE;
                        }
                    }
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_ZONE_RADAR_COLOURS:
            return 0;
        case COMMAND_GIVE_LOWRIDER_SUSPENSION_TO_CAR:
            return 0;
        case COMMAND_DOES_CAR_HAVE_LOWRIDER_SUSPENSION:
            return 0;
        case COMMAND_SET_CAR_CAN_GO_AGAINST_TRAFFIC:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DAMAGE_CAR_DOOR:
        {
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            const eDoors iDoor = (eDoors)ScriptParams[1];
            ((CAutomobile*)pVehicle)->Damage.ApplyDamage((CAutomobile*)pVehicle, (tComponent)(iDoor + CT_DOOR_BONNET), DAMAGE_THESHOLD, 1.0f);
            return 0;
        }
        case COMMAND_GET_RANDOM_CAR_IN_SPHERE:
            return 0;
        case COMMAND_GET_RANDOM_CAR_IN_SPHERE_NO_SAVE:
        {
            CollectParameters(5);
            CentreVec.x = *(float*)&ScriptParams[0];
            CentreVec.y = *(float*)&ScriptParams[1];
            CentreVec.z = *(float*)&ScriptParams[2];
            Radius = *(float*)&ScriptParams[3];
            ClosestDistance = 9999.9f;
            RandomCarIndex = -1;
            CarPoolIndex = CPools::GetVehiclePool().GetSize();
            while (CarPoolIndex--)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
                if (pVehicle)
                {
                    if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                    {
                        if (!pVehicle->GetIsLawEnforcer())
                        {
                            if (((int32)pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) && pVehicle->CanBeDeleted())
                            {
                                TempVec = pVehicle->GetPosition();
                                VecDiff = TempVec - CentreVec;
                                Distance = VecDiff.Magnitude();
                                if (Distance < Radius && Distance < ClosestDistance)
                                {
                                    RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                                    ClosestDistance = Distance;
                                }
                            }
                        }
                    }
                }
            }
            ScriptParams[0] = RandomCarIndex;
            StoreParameters(1);
            return 0;
        }
        case COMMAND_GET_RANDOM_CHAR_IN_SPHERE:
        {
            CollectParameters(7);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_COORDS_OF_CLOSEST_COLLECTABLE1:
            return 0;
        case COMMAND_HAS_CHAR_BEEN_ARRESTED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_PLANE_THROTTLE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_HELI_LAND_AT_COORDS:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_STAT_CHANGE_AMOUNT:
            return 0;
        case COMMAND_PLANE_STARTS_IN_AIR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->GetModelIndex() == MODEL_HYDRA)
                ((CAutomobile*)pVehicle)->m_nSuspensionHydraulics = 0;
            return 0;
        case COMMAND_SET_RELATIONSHIP:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_RELATIONSHIP:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_ALL_RELATIONSHIPS:
            return 0;
        case COMMAND_CLEAR_GROUP_DECISION_MAKER_EVENT_RESPONSE:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ADD_GROUP_DECISION_MAKER_EVENT_RESPONSE:
        {
            CollectParameters(9);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DRAW_SPRITE_WITH_ROTATION:
            CollectParameters(10);
            CentreX = *(float*)&ScriptParams[1];
            CentreY = *(float*)&ScriptParams[2];
            Width = *(float*)&ScriptParams[3] * 0.5f;
            Height = *(float*)&ScriptParams[4] * 0.5f;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType = WINDOW_SPRITE_WITH_ROTATION;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex = ScriptParams[0] - 1;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX = ((CentreX - Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY =
                ((CentreY - Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX = ((CentreX + Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY =
                ((CentreY + Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation = DEGTORAD(*(float*)&ScriptParams[5]);
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour =
                CRGBA(ScriptParams[6], ScriptParams[7], ScriptParams[8], ScriptParams[9]);
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle[0] = '\0';
            if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
                CTheScripts::NumberOfIntroRectanglesThisFrame++;
            return 0;
        case COMMAND_TASK_USE_ATTRACTOR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SHOOT_AT_CHAR:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iOtherPedID = ScriptParams[1];
            const int iTime = ScriptParams[2];
            pPed = CPools::GetPedPool().GetAt(iOtherPedID);
            pTask = new CTaskSimpleGunControl(pPed, NULL, NULL, FTASK_FIRE_RANDOM_BURSTS, 1, iTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_INFORM_RESPECTED_FRIENDS:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_RESPONDING_TO_EVENT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_OBJECT_VISIBLE:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObj->m_nFlags.bIsVisible = true;
            else
                pObj->m_nFlags.bIsVisible = false;
            return 0;
        case COMMAND_TASK_FLEE_CHAR_ANY_MEANS:
        {
            CollectParameters(8);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STOP_RECORDING_CAR:
            CollectParameters(1);
            return 0;
        case COMMAND_FLUSH_PATROL_ROUTE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_EXTEND_PATROL_ROUTE:
        {
            CollectParameters(3);
            {
                char Label[sizeof(AnimName) + 1];
                ReadTextLabelFromScript(Label, sizeof(AnimName));
            }
            {
                char Label[SCRIPT_TEXT_LABEL16_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL16_LENGTH);
            }
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_SPECIAL_EVENT:
            return 0;
        case COMMAND_SET_ATTRACTOR_AS_COVER_NODE:
            return 0;
        case COMMAND_PLAY_OBJECT_ANIM:
        {
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
            CollectParameters(3);
            float fBlendDelta = *(float*)&ScriptParams[0];
            CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock(AnimGroupName);
            CAnimBlendHierarchy* pAnimHierarchy = CAnimManager::GetAnimation(AnimName, pAnimBlock);
            int32 Flags = 0;
            if (ScriptParams[1])
                Flags |= ABA_FLAG_ISLOOPED;
            if (ScriptParams[2] == 0)
                Flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
            if (pObj->m_pRwObject)
            {
                if (!RpAnimBlendClumpIsInitialized((rw::Clump*)pObj->m_pRwObject))
                    RpAnimBlendClumpInit((rw::Clump*)pObj->GetRwObject());
                CAnimManager::BlendAnimation((rw::Clump*)pObj->m_pRwObject, pAnimHierarchy, Flags, fBlendDelta);
                LatestCmpFlagResult = TRUE;
            }
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        }
        case COMMAND_SET_RADAR_ZOOM:
            CollectParameters(1);
            CTheScripts::RadarZoomValue = ScriptParams[0];
            return 0;
        case COMMAND_DOES_BLIP_EXIST:
            CollectParameters(1);
            if (CRadar::GetActualBlipArrayIndex(ScriptParams[0]) != -1)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_PRICES:
        {
            char PriceSectionName[16];
            ReadTextLabelFromScript(PriceSectionName, SCRIPT_TEXT_LABEL16_LENGTH);
            CShopping::LoadPrices(PriceSectionName);
            return 0;
        }
        case COMMAND_LOAD_SHOP:
        {
            char ShopName[16];
            ReadTextLabelFromScript(ShopName, SCRIPT_TEXT_LABEL16_LENGTH);
            CShopping::LoadShop(ShopName);
            return 0;
        }
        case COMMAND_GET_NUMBER_OF_ITEMS_IN_SHOP:
            ScriptParams[0] = CShopping::GetNumItemsInShop();
            StoreParameters(1);
            return 0;
        case COMMAND_GET_ITEM_IN_SHOP:
            CollectParameters(1);
            ScriptParams[0] = CShopping::GetItemInShop(ScriptParams[0]);
            StoreParameters(1);
            return 0;
        case COMMAND_GET_PRICE_OF_ITEM:
            CollectParameters(1);
            ItemID = ScriptParams[0];
            ScriptParams[0] = CShopping::GetPrice(ItemID);
            StoreParameters(1);
            return 0;
        case COMMAND_TASK_DEAD:
            CollectParameters(1);
            pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false);
            GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
            return 0;
        case COMMAND_SET_CAR_AS_MISSION_CAR:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CarPoolIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
            if (IsThisAMissionScript)
            {
                switch (pVehicle->GetVehicleCreatedBy())
                {
                    case RANDOM_VEHICLE:
                    case PARKED_VEHICLE:
                        pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE);

                        CTheScripts::MissionCleanUp.AddEntityToList(CarPoolIndex, CLEANUP_CAR);
                        break;
                }
            }
            return 0;
        case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_2D:
            return 0;
        case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_3D:
            return 0;
        case COMMAND_SWITCH_SEARCHLIGHT_BULB:
            return 0;
        case COMMAND_SET_ZONE_POPULATION_TYPE:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_ZONE_DEALER_STRENGTH:
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
            if (ZoneIndex >= 0)
                CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].DealerStrength = ScriptParams[0];
            return 0;
        case COMMAND_GET_ZONE_DEALER_STRENGTH:
        {
            {
                char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
                ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            }
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
    }
    return -1;
}

int8 CRunningScript::ProcessCommands1900To1999(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    int16 ZoneIndex;
    char ZoneLabel[10];
    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObj;
    CBaseModelInfo* pModelInfo;
    CVehicleModelInfo* pVehicleModelInfo;
    CTask* pTask;
    CVector TempCoors;
    int32 IPLSlotIndex;
    char IPLName[18];
    uint32 ItemID;
    CTrain* pTrainEngine;
    int32* pGlobalVar;
    int32 SearchLightIndex;
    CQuaternion temp_quat(0.0f, 0.0f, 0.0f, 0.0f);
    rw::Matrix* pRwMatrix;
    rw::Matrix temp_matrix;

    float MaxX;
    float MaxY;
    float MaxZ;
    float MinX;
    float MinY;
    float MinZ;
    CVehicle* pTrailer;
    CTrain* pTrainCarriage;
    float temp_float;
    float tempfloat;
    float fRopeHeight;
    CPhysical* pPhysical;

    switch (CurrCommand)
    {
        case COMMAND_SET_ZONE_GANG_STRENGTH:
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(2);
            ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
            if (ZoneIndex >= 0)
            {
                CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].aGangStrengths[ScriptParams[0]] = ScriptParams[1];
            }
            return 0;
        case COMMAND_GET_ZONE_GANG_STRENGTH:
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CollectParameters(1);
            ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
            ScriptParams[0] = CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].aGangStrengths[ScriptParams[0]];
            StoreParameters(1);
            return 0;
        case COMMAND_IS_MESSAGE_BEING_DISPLAYED:
            LatestCmpFlagResult = FALSE;
            if (CMessages::BriefMessages[0].pMessage)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_CHAR_IS_TARGET_PRIORITY:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bThisPedIsATargetPriority = true;
            else
                pPed->m_nPedFlags.bThisPedIsATargetPriority = false;
            return 0;
        case COMMAND_CUSTOM_PLATE_DESIGN_FOR_NEXT_CAR:
            CollectParameters(2);
            pModelInfo = (uint32)ScriptParams[0] < NUM_STOCK_MODEL_INFOS ? CModelInfo::GetModelInfo(ScriptParams[0]) : NULL;
            if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
            {
                pVehicleModelInfo = (CVehicleModelInfo*)pModelInfo;
                if (pVehicleModelInfo->CustomCarPlatingAvailable())
                    pVehicleModelInfo->SetCustomCarPlateDesign(ScriptParams[1]);
            }
            return 0;
        case COMMAND_TASK_GOTO_CAR:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REQUEST_IPL:
            ReadTextLabelFromScript(IPLName, sizeof(IPLName));
            IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
            CIplStore::RequestIplAndIgnore(IPLSlotIndex);
            return 0;
        case COMMAND_REMOVE_IPL:
            ReadTextLabelFromScript(IPLName, sizeof(IPLName));
            IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
            CIplStore::RemoveIplAndIgnore(IPLSlotIndex);
            return 0;
        case COMMAND_REMOVE_IPL_DISCREETLY:
            ReadTextLabelFromScript(IPLName, sizeof(IPLName));
            IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
            CIplStore::RemoveIplWhenFarAway(IPLSlotIndex);
            return 0;
        case COMMAND_SET_CHAR_RELATIONSHIP:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_CHAR_RELATIONSHIP:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_ALL_CHAR_RELATIONSHIPS:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_CAR_PITCH:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            temp_float = RADTODEG(((CAutomobile*)pVehicle)->GetCarPitch());
            if (temp_float < 0.0f)
                temp_float += 360.0f;
            if (temp_float > 360.0f)
                temp_float -= 360.0f;
            ScriptParams[0] = *(int32*)&temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_AREA_VISIBLE:
            ScriptParams[0] = CGame::currArea;
            StoreParameters(1);
            return 0;
        case COMMAND_HELI_KEEP_ENTITY_IN_VIEW:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_WEAPONTYPE_MODEL:
            CollectParameters(1);
            ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->GetModelId();
            StoreParameters(1);
            return 0;
        case COMMAND_GET_WEAPONTYPE_SLOT:
            CollectParameters(1);
            ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->m_nWeaponSlot;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_SHOPPING_EXTRA_INFO:
        {
            CollectParameters(2);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GIVE_PLAYER_CLOTHES:
            CollectParameters(4);
            CWorld::Players[ScriptParams[0]].PlayerPedData.m_pClothes->SetTextureAndModel(ScriptParams[1], ScriptParams[2], ScriptParams[3]);
            return 0;
        case COMMAND_GET_NUMBER_OF_FIRES_IN_AREA:
            CollectParameters(6);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MinZ = *(float*)&ScriptParams[2];

            MaxX = *(float*)&ScriptParams[3];
            MaxY = *(float*)&ScriptParams[4];
            MaxZ = *(float*)&ScriptParams[5];

            if (MinX > MaxX)
            {
                tempfloat = MinX;
                MinX = MaxX;
                MaxX = tempfloat;
            }

            if (MinY > MaxY)
            {
                tempfloat = MinY;
                MinY = MaxY;
                MaxY = tempfloat;
            }

            if (MinZ > MaxZ)
            {
                tempfloat = MinZ;
                MinZ = MaxZ;
                MaxZ = tempfloat;
            }

            ScriptParams[0] = gFireManager.GetNumFiresInArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
            StoreParameters(1);
            return 0;
        case COMMAND_ATTACH_WINCH_TO_HELI:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->InitWinch(ScriptParams[1]);
            return 0;
        case COMMAND_RELEASE_ENTITY_FROM_WINCH:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->ReleasePickedUpEntityWithWinch();
            return 0;
        case COMMAND_GET_TRAIN_CARRIAGE:
            CollectParameters(2);
            pTrainEngine = (CTrain*)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pTrainCarriage = CTrain::FindCarriage(pTrainEngine, ScriptParams[1]);
            if (pTrainCarriage)
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pTrainCarriage);
            else
                ScriptParams[0] = -1;
            StoreParameters(1);
            return 0;
        case COMMAND_GRAB_ENTITY_ON_WINCH:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            ScriptParams[0] = -1;
            ScriptParams[1] = -1;
            ScriptParams[2] = -1;
            pPhysical = pVehicle->QueryPickedUpEntityWithWinch();
            if (pPhysical)
            {
                switch (pPhysical->GetType())
                {
                    case ENTITY_TYPE_VEHICLE:
                        ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle*)pPhysical);
                        break;
                    case ENTITY_TYPE_PED:
                        ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed*)pPhysical);
                        break;
                    case ENTITY_TYPE_OBJECT:
                        ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject*)pPhysical);
                        break;
                }
            }
            StoreParameters(3);
            return 0;
        case COMMAND_GET_NAME_OF_ITEM:
        {
            CollectParameters(1);
            ItemID = ScriptParams[0];
            const char* pItemName = CShopping::GetNameTag(ItemID);
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            strncpy((char*)pGlobalVar, pItemName, SCRIPT_TEXT_LABEL_LENGTH);
            return 0;
        }
        case COMMAND_TASK_CLIMB:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const bool bUsePlayerLaunchForce = ScriptParams[1] != 0;
            pTask = new CTaskComplexClimb();
            ((CTaskComplexClimb*)pTask)->SetUsePlayerLaunchForce(bUsePlayerLaunchForce);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_BUY_ITEM:
            CollectParameters(1);
            ItemID = ScriptParams[0];
            CShopping::Buy(ItemID);
            return 0;
        case COMMAND_CLEAR_CHAR_TASKS_IMMEDIATELY:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->GetPedIntelligence()->FlushImmediately(true);
            return 0;
        case COMMAND_STORE_CLOTHES_STATE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_RESTORE_CLOTHES_STATE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_ROPE_HEIGHT_FOR_OBJECT:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            fRopeHeight = pObj->GetRopeHeight();
            *(float*)&ScriptParams[0] = fRopeHeight;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_ROPE_HEIGHT_FOR_OBJECT:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pObj->SetRopeHeight(*(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_GRAB_ENTITY_ON_ROPE_FOR_OBJECT:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            ScriptParams[0] = -1;
            ScriptParams[1] = -1;
            ScriptParams[2] = -1;
            pPhysical = pObj->GetObjectCarriedWithRope();
            if (pPhysical)
            {
                switch (pPhysical->GetType())
                {
                    case ENTITY_TYPE_VEHICLE:
                        ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle*)pPhysical);
                        break;
                    case ENTITY_TYPE_PED:
                        ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed*)pPhysical);
                        break;
                    case ENTITY_TYPE_OBJECT:
                        ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject*)pPhysical);
                        break;
                }
            }
            StoreParameters(3);
            return 0;
        case COMMAND_RELEASE_ENTITY_FROM_ROPE_FOR_OBJECT:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pObj->ReleaseObjectCarriedWithRope();
            return 0;
        case COMMAND_PLAYER_ENTERED_DOCK_CRANE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLAYER_ENTERED_BUILDINGSITE_CRANE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PLAYER_LEFT_CRANE:
        {
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PERFORM_SEQUENCE_TASK_FROM_PROGRESS:
        {
            CollectParameters(4);
            const int iPedID = ScriptParams[0];
            const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
            const int iProgress1 = ScriptParams[2];
            const int iProgress2 = ScriptParams[3];
            if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
            {
                CTaskComplexUseSequence* pSequenceTask = new CTaskComplexUseSequence(iTaskID);
                pSequenceTask->SetProgress(iProgress1, iProgress2);
                GivePedScriptedTask(iPedID, pSequenceTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_SET_NEXT_DESIRED_MOVE_STATE:
        {
            CollectParameters(1);
            const int iNextDesiredEnterCarMoveState = ScriptParams[0];
            CPedIntelligence::ms_iDesiredMoveState = iNextDesiredEnterCarMoveState;
            return 0;
        }
        case COMMAND_TASK_GOTO_CHAR_AIMING:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_SEQUENCE_PROGRESS_RECURSIVE:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];

            pPed = CPools::GetPedPool().GetAt(iPedID);

            int iProgress1 = -1;
            int iProgress2 = -1;
            const CTask* pPrimaryTask = pPed->GetPedIntelligence()->GetTaskPrimary();
            if (CPedScriptedTaskRecord::GetStatus(pPed, COMMAND_PERFORM_SEQUENCE_TASK) != CPedScriptedTaskRecordData::EVENT_STAGE && pPrimaryTask &&
                pPrimaryTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
            {
                const CTaskComplexUseSequence* pTaskSequence = (const CTaskComplexUseSequence*)pPrimaryTask;
                iProgress1 = pTaskSequence->GetProgress1();

                const CTask* pSubTask = pTaskSequence->GetSubTask();
                if (pSubTask && pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
                {
                    iProgress2 = ((const CTaskComplexUseSequence*)pSubTask)->GetProgress1();
                }
            }
            ScriptParams[0] = iProgress1;
            ScriptParams[1] = iProgress2;
            StoreParameters(2);
            return 0;
        }
        case COMMAND_TASK_KILL_CHAR_ON_FOOT_TIMED:
        {
            CollectParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_NEAREST_TAG_POSITION:
        {
            CollectParameters(3);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(3);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_JETPACK:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];
            pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_AREA51_SAM_SITE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_IN_ANY_SEARCHLIGHT:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            ScriptParams[0] = -1;
            if (CTheScripts::IsEntityWithinAnySearchLight(pPed, &SearchLightIndex))
            {
                ScriptParams[0] = SearchLightIndex;
                LatestCmpFlagResult = TRUE;
            }
            StoreParameters(1);
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_TRAILER_ATTACHED_TO_CAB:
            CollectParameters(2);
            if (ScriptParams[0] == -1)
                pTrailer = NULL;
            else
                pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] == -1)
                pVehicle = NULL;
            else
                pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pTrailer)
            {
                if (pVehicle)
                {
                    if (pTrailer->m_pTowingVehicle == pVehicle)
                        LatestCmpFlagResult = TRUE;
                }
                else
                {
                    if (pTrailer->m_pTowingVehicle != NULL)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
            {
                if (pVehicle->GetVehicleTowedByThisOne() != NULL)
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DETACH_TRAILER_FROM_CAB:
            CollectParameters(2);
            if (ScriptParams[0] == -1)
                pTrailer = NULL;
            else
                pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1] == -1)
                pVehicle = NULL;
            else
                pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            if (pTrailer)
            {
                if (pVehicle)
                    pTrailer->BreakTowLink();
                else
                    pTrailer->BreakTowLink();
            }
            else
            {
                pTrailer = pVehicle->GetVehicleTowedByThisOne();
                if (pTrailer)
                    pTrailer->BreakTowLink();
            }
            return 0;
        case COMMAND_GET_PLAYER_GROUP:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_LOADED_SHOP:
        {
            GetPointerToScriptVariable(SCOPE_GLOBAL);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_BEAT_PROXIMITY:
        {
            CollectParameters(1);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(3);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_GROUP_DEFAULT_TASK_ALLOCATOR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_PLAYER_GROUP_RECRUITMENT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_ACTIVATE_HELI_SPEED_CHEAT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SET_CHAR_DECISION_MAKER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_DELETE_MISSION_TRAIN:
            CollectParameters(1);
            pTrainEngine = (CTrain*)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pTrainEngine)
                CTrain::RemoveOneMissionTrain(pTrainEngine);
            return 0;
        case COMMAND_MARK_MISSION_TRAIN_AS_NO_LONGER_NEEDED:
            CollectParameters(1);
            pTrainEngine = (CTrain*)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pTrainEngine)
                CTrain::ReleaseOneMissionTrain(pTrainEngine);
            return 0;
        case COMMAND_SET_BLIP_ALWAYS_DISPLAY_ON_ZOOMED_RADAR:
            CollectParameters(2);
            CRadar::SetBlipAlwaysDisplayInZoom(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_REQUEST_CAR_RECORDING:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_HAS_CAR_RECORDING_BEEN_LOADED:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_GET_OBJECT_QUATERNION:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pRwMatrix = pObj->GetRwMatrix();
            temp_quat.Set(*pRwMatrix);
            *(float*)&ScriptParams[0] = temp_quat.x;
            *(float*)&ScriptParams[1] = temp_quat.y;
            *(float*)&ScriptParams[2] = temp_quat.z;
            *(float*)&ScriptParams[3] = temp_quat.w;
            StoreParameters(4);
            return 0;
        case COMMAND_SET_OBJECT_QUATERNION:
            CollectParameters(5);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            temp_quat.Set(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]);
            temp_quat.Get(&temp_matrix);
            TempCoors = pObj->GetPosition();
            pObj->SetMatrix(&temp_matrix);
            pObj->SetPosition(TempCoors);
            return 0;
        case COMMAND_GET_VEHICLE_QUATERNION:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pRwMatrix = pVehicle->GetRwMatrix();
            temp_quat.Set(*pRwMatrix);
            *(float*)&ScriptParams[0] = temp_quat.x;
            *(float*)&ScriptParams[1] = temp_quat.y;
            *(float*)&ScriptParams[2] = temp_quat.z;
            *(float*)&ScriptParams[3] = temp_quat.w;
            StoreParameters(4);
            return 0;
        case COMMAND_SET_VEHICLE_QUATERNION:
            CollectParameters(5);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            temp_quat.Set(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]);
            temp_quat.Get(&temp_matrix);
            TempCoors = pVehicle->GetPosition();
            pVehicle->SetMatrix(&temp_matrix);
            pVehicle->SetPosition(TempCoors);
            return 0;
        case COMMAND_SET_MISSION_TRAIN_COORDINATES:
            CollectParameters(4);
            pTrainEngine = (CTrain*)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CTrain::SetNewTrainPosition(pTrainEngine, CVector(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3]));
            return 0;
        case COMMAND_TASK_COMPLEX_PICKUP_OBJECT:
        {
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
            pTask = new CTaskComplexGoPickUpEntity(pObj, ANIM_CARRY_BOX);
            GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
            return 0;
        }
        case COMMAND_LISTEN_TO_PLAYER_GROUP_COMMANDS:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
            else
                pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = true;
            return 0;
        case COMMAND_SET_PLAYER_ENTER_CAR_BUTTON:
            CollectParameters(2);
            if (ScriptParams[1])
                CPad::GetPad(ScriptParams[0])->bDisablePlayerEnterCar = FALSE;
            else
                CPad::GetPad(ScriptParams[0])->bDisablePlayerEnterCar = TRUE;
            return 0;
        case COMMAND_TASK_CHAR_SLIDE_TO_COORD:
        {
            CollectParameters(6);
            const int iPedID = ScriptParams[0];
            const float x = *(float*)&ScriptParams[1];
            const float y = *(float*)&ScriptParams[2];
            const float z = *(float*)&ScriptParams[3];
            const float heading = DEGTORAD(*(float*)&ScriptParams[4]);
            float speed = *(float*)&ScriptParams[5];
            if (speed < 0.0f)
                speed = 0.1f;

            CVector v(x, y, z);

            pTask = new CTaskComplexSequence;
            ((CTaskComplexSequence*)pTask)
                ->AddTask(new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, v, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                                                 CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
            ((CTaskComplexSequence*)pTask)->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed));

            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_NO_POLICE_DURING_LA_RIOTS:
            return 0;
        case COMMAND_CLEAR_HELP_WITH_THIS_LABEL:
            return 0;
        case COMMAND_IS_SEARCHLIGHT_BULB_ON:
            return 0;
        case COMMAND_CREATE_OIL_PUDDLE:
            return 0;
        case COMMAND_TASK_OPEN_PASSENGER_DOOR:
            return 0;
        case COMMAND_ADD_INT_TO_VAR_CONSOLE:
            return 0;
        case COMMAND_GIVE_PLAYER_TATTOO:
            return 0;
        case COMMAND_SET_CHAR_TYRES_CAN_BE_BURST:
            return 0;
        case COMMAND_ADD_FLOAT_TO_VAR_CONSOLE:
            return 0;
        case COMMAND_TASK_DRAG_CHAR_FROM_CAR:
            return 0;
        case COMMAND_BUY_TATTOO:
            return 0;
        case COMMAND_DELETE_WINCH_FOR_HELI:
            return 0;
        case COMMAND_ATTACH_CAR_TO_ROPE_FOR_OBJECT:
            return 0;
        case COMMAND_ATTACH_CHAR_TO_ROPE_FOR_OBJECT:
            return 0;
        case COMMAND_ATTACH_OBJECT_TO_ROPE_FOR_OBJECT:
            return 0;
        case COMMAND_SET_NEXT_EVENT_RESPONSE_SEQUENCE:
            return 0;
        case COMMAND_GET_SEARCHLIGHT_COORDS:
            return 0;
        case COMMAND_GET_TRAILER_ATTACHED_TO_CAB:
            return 0;
        case COMMAND_GET_CAB_ATTACHED_TO_TRAILER:
            return 0;
        case COMMAND_SET_BEAT_ZONE_SIZE:
            return 0;
        case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS:
            return 0;
        case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS_WITH_STRING:
            return 0;
        case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS:
            return 0;
        case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS_WITH_STRING:
            return 0;
        case COMMAND_HELI_AIM_AHEAD_OF_TARGET_ENTITY:
            return 0;
        case COMMAND_DISPLAY_PLAYBACK_RECORDED_CAR:
            return 0;
        case COMMAND_DISPLAY_DEBUG_MESSAGE:
            return 0;
        case COMMAND_TASK_SIMPLE_PUTDOWN_OBJECT:
            return 0;
        case COMMAND_SET_BULLET_WHIZZ_BY_DISTANCE:
            return 0;
        case COMMAND_SET_TWO_PLAYER_CAM_MODE_SEPARATE_CARS:
            return 0;
    }
    return -1;
}
