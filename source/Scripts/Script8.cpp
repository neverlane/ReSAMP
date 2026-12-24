#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/Events/Events.h"
#include "../Peds/IK/IKChain.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/Player.h"
#include "../Peds/Route.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskAnims.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Peds/Tasks/TaskJumpFall.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Renderer/Color.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/FxEmitter.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/DriverlessControl.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../World/2dEffect.h"
#include "../World/Camera/Camera.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Commands.h"
#include "Script.h"

#include <string.h>

int8 CRunningScript::ProcessCommands1400To1499(int32 CurrCommand)
{
    bool LatestCmpFlagResult;

    CPed* pPed;
    CVehicle* pVehicle;
    CObject* pObj;

    CPlayerInfo* pPlayer;

    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;

    CVector ObjRightVec, ObjUpVec, ObjForwardVec;
    CVector forwardVec, rightVec, upVec;
    CVector VelocityVector;

    char ZoneLabel[10];

    char debug_string[130];

    uint64 FindZoneInt;
    float XComponent, YComponent, ZComponent;
    float temp_float;
    int16 temp_int;
    int16 temp_int2;

    float temp_float1, temp_float2, temp_float3, temp_float4;
    float temp_float5, temp_float6, temp_float7, temp_float8;
    float temp_float9, temp_float10;

    float NewX, NewY;

    int16 CardStackAddresses[NUM_CARDS_IN_STACK];
    int16 CardStackSpacesAvailable;
    float fResult;

    float left1, right1, top1, bottom1;
    float left2, right2, top2, bottom2;
    CVector CurrentObjectSpeed;

    char TextLabel[10];

    int32* pGlobalVar;
    int32* pLocalVar;

    float m1, m2;
    float c1, c2;
    float a, b;
    float determinant1, determinant2, determinant3;

    CTask* pTask;

    switch (CurrCommand)
    {
        case COMMAND_WANTED_STARS_ARE_FLASHING:
            return 0;
        case COMMAND_PLAY_ANNOUNCEMENT:
            return 0;
        case COMMAND_SET_PLAYER_IS_IN_STADIUM:
            CollectParameters(1);
            CRadar::ms_bPlayerIsOffTheMap = ScriptParams[0] != 0;
            return 0;
        case COMMAND_GET_BUS_FARES_COLLECTED_BY_PLAYER:
            return 0;
        case COMMAND_DISPLAY_RADAR:
            CollectParameters(1);
            CHud::bScriptDontDisplayRadar = ScriptParams[0] == 0;
            return 0;
        case COMMAND_REGISTER_BEST_POSITION:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_PLAYER_IN_INFO_ZONE:
            CollectParameters(1);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
            FindZoneInt = 0;
            strcpy((char*)&FindZoneInt, ZoneLabel);
            TempCoors = pPlayer->GetPos();
            LatestCmpFlagResult = CTheZones::DoesPointLieWithinZoneWithGivenName(&TempCoors, FindZoneInt, ZONE_INFORMATION) != FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_IN_CAR_FIRE_BUTTON_PRESSED:
            return 0;
        case COMMAND_SET_LOAD_COLLISION_FOR_CAR_FLAG:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pVehicle->m_nPhysicalFlags.bDontLoadCollision = false;
                if (IsThisAMissionScript)
                {
                    CWorld::Remove(pVehicle);
                    pVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
                    CWorld::Add(pVehicle);
                }
            }
            else
            {
                pVehicle->m_nPhysicalFlags.bDontLoadCollision = true;
                if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
                {
                    pVehicle->m_nFlags.bIsStaticWaitingForCollision = false;
                    if (!pVehicle->GetIsStatic())
                        pVehicle->AddToMovingList();
                }
            }
            return 0;
        case COMMAND_SET_LOAD_COLLISION_FOR_CHAR_FLAG:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                pPed->m_nPhysicalFlags.bDontLoadCollision = false;
                if (IsThisAMissionScript)
                {
                    CWorld::Remove(pPed);
                    pPed->m_nFlags.bIsStaticWaitingForCollision = true;
                    CWorld::Add(pPed);
                }
            }
            else
            {
                pPed->m_nPhysicalFlags.bDontLoadCollision = true;
                if (pPed->m_nFlags.bIsStaticWaitingForCollision)
                {
                    pPed->m_nFlags.bIsStaticWaitingForCollision = false;
                    if (!pPed->GetIsStatic())
                        pPed->AddToMovingList();
                }
            }
            return 0;
        case COMMAND_ADD_BIG_GUN_FLASH:
            CollectParameters(6);
            temp_float1 = *(float*)&ScriptParams[0];
            temp_float2 = *(float*)&ScriptParams[1];
            temp_float3 = *(float*)&ScriptParams[2];

            temp_float4 = *(float*)&ScriptParams[3];
            temp_float5 = *(float*)&ScriptParams[4];
            temp_float6 = *(float*)&ScriptParams[5];

            {
                CVector origin(temp_float1, temp_float2, temp_float3);
                CVector target(temp_float4, temp_float5, temp_float6);
                CVector shotDir = target - origin;
                shotDir.Normalise();

                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, origin, CVector(0.0f, 0.0f, 0.0f), 5.0f, 1.0f, 0.8f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);
                g_fx.TriggerGunshot(NULL, origin, shotDir, true);
            }
            return 0;
        case COMMAND_GET_PROGRESS_PERCENTAGE:
        {
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_SHORTCUT_PICKUP_POINT:
            return 0;
        case COMMAND_SET_SHORTCUT_DROPOFF_POINT_FOR_MISSION:
            return 0;
        case COMMAND_UNLOCK_ALL_CAR_DOORS_IN_AREA:
            return 0;
        case COMMAND_SET_GANG_ATTACK_PLAYER_WITH_COPS:
            return 0;
        case COMMAND_SET_VEHICLE_TO_FADE_IN:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            CVisibilityPlugins::SetClumpAlpha((rw::Clump*)pVehicle->GetRwObject(), ScriptParams[1]);
            return 0;
        case COMMAND_REGISTER_ODDJOB_MISSION_PASSED:
            CStats::IncrementStat(MISSIONS_PASSED, 1.0f);
            return 0;
        case COMMAND_IS_PLAYER_IN_SHORTCUT_TAXI:
            CollectParameters(1);
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_IS_CHAR_DUCKING:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bIsDucking)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_AUSTRALIAN_GAME:
            UpdateCompareFlag(FALSE);
            return 0;
        case COMMAND_DISARM_CAR_BOMB:
            return 0;
        case COMMAND_SET_ONSCREEN_COUNTER_FLASH_WHEN_FIRST_DISPLAYED:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(1);
            OnscreenTimer.SetCounterFlashWhenFirstDisplayed(VarIndex, ScriptParams[0] != 0);
            return 0;
        }
        case COMMAND_SHUFFLE_CARD_DECKS:
            CollectParameters(1);
            for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
                CTheScripts::CardStack[i] = 0;
            for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
                CardStackAddresses[i] = i;
            CardStackSpacesAvailable = ScriptParams[0] * NUM_CARDS_IN_DECK;
            for (int i = 1; i < NUM_CARDS_IN_DECK + 1; i++)
            {
                for (int n = 0; n < ScriptParams[0]; n++)
                {
                    temp_int = CGeneral::GetRandomNumberInRange(0, CardStackSpacesAvailable);
                    temp_int2 = CardStackAddresses[temp_int];
                    CTheScripts::CardStack[temp_int2] = i;
                    for (int j = temp_int; j < CardStackSpacesAvailable; j++)
                    {
                        if (j > NUM_CARDS_IN_STACK - 2)
                            CardStackAddresses[j] = 0;
                        else
                            CardStackAddresses[j] = CardStackAddresses[j + 1];
                    }
                    CardStackSpacesAvailable--;
                }
            }
            CTheScripts::CardStackPosition = 0;
            return 0;
        case COMMAND_FETCH_NEXT_CARD:
            if (CTheScripts::CardStack[CTheScripts::CardStackPosition] == 0)
                CTheScripts::CardStackPosition = 0;
            ScriptParams[0] = CTheScripts::CardStack[CTheScripts::CardStackPosition];
            CTheScripts::CardStackPosition++;
            if (CTheScripts::CardStackPosition == NUM_CARDS_IN_STACK)
                CTheScripts::CardStackPosition = 0;
            StoreParameters(1);
            return 0;
        case COMMAND_GET_OBJECT_VELOCITY:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            {
                const CVector& TempVel = pObj->GetMoveSpeed();
                temp_float = TempVel.x * TIMER_STEPS_PER_SECOND;
                *(float*)&ScriptParams[0] = temp_float;
                temp_float = TempVel.y * TIMER_STEPS_PER_SECOND;
                *(float*)&ScriptParams[1] = temp_float;
                temp_float = TempVel.z * TIMER_STEPS_PER_SECOND;
                *(float*)&ScriptParams[2] = temp_float;
            }
            StoreParameters(3);
            return 0;
        case COMMAND_IS_DEBUG_CAMERA_ON:
            LatestCmpFlagResult = FALSE;
            if (TheCamera.WorldViewerBeingUsed)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_ADD_TO_OBJECT_ROTATION_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempVec = pObj->GetTurnSpeed();
            XComponent = *(float*)&ScriptParams[1];
            YComponent = *(float*)&ScriptParams[2];
            ZComponent = *(float*)&ScriptParams[3];
            XComponent /= TIMER_STEPS_PER_SECOND;
            YComponent /= TIMER_STEPS_PER_SECOND;
            ZComponent /= TIMER_STEPS_PER_SECOND;
            VelocityVector = CVector(XComponent, YComponent, ZComponent);
            VelocityVector = Multiply3x3(pObj->GetMatrix(), VelocityVector);
            TempVec.x += VelocityVector.x;
            TempVec.y += VelocityVector.y;
            TempVec.z += VelocityVector.z;
            if (pObj->m_nFlags.bIsStatic)
            {
                pObj->SetIsStatic(false);
                pObj->AddToMovingList();
            }
            pObj->SetTurnSpeed(TempVec);
            return 0;
        case COMMAND_SET_OBJECT_ROTATION_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            XComponent = *(float*)&ScriptParams[1];
            YComponent = *(float*)&ScriptParams[2];
            ZComponent = *(float*)&ScriptParams[3];
            XComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            YComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            ZComponent *= SCRIPT_ONE_OFF_TIME_STEP;
            VelocityVector = CVector(XComponent, YComponent, ZComponent);
            VelocityVector = Multiply3x3(pObj->GetMatrix(), VelocityVector);
            if (pObj->m_nFlags.bIsStatic)
            {
                pObj->SetIsStatic(false);
                pObj->AddToMovingList();
            }
            XComponent = VelocityVector.x / TIMER_STEPS_PER_SECOND;
            YComponent = VelocityVector.y / TIMER_STEPS_PER_SECOND;
            ZComponent = VelocityVector.z / TIMER_STEPS_PER_SECOND;
            pObj->SetTurnSpeed(XComponent, YComponent, ZComponent);
            return 0;
        case COMMAND_IS_OBJECT_STATIC:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pObj->GetIsStatic())
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_ANGLE_BETWEEN_2D_VECTORS:
            CollectParameters(4);
            temp_float1 = *(float*)&ScriptParams[0];
            temp_float2 = *(float*)&ScriptParams[1];
            temp_float3 = *(float*)&ScriptParams[2];
            temp_float4 = *(float*)&ScriptParams[3];
            fResult = temp_float1 * temp_float3 + temp_float2 * temp_float4;
            fResult =
                CMaths::ACos(fResult / (CMaths::Sqrt(temp_float1 * temp_float1 + temp_float2 * temp_float2) * CMaths::Sqrt(temp_float3 * temp_float3 + temp_float4 * temp_float4)));
            fResult = RADTODEG(fResult);
            *(float*)&ScriptParams[0] = fResult;
            StoreParameters(1);
            return 0;
        case COMMAND_DO_2D_RECTANGLES_COLLIDE:
            CollectParameters(8);
            temp_float1 = *(float*)&ScriptParams[0];
            temp_float2 = *(float*)&ScriptParams[1];
            temp_float3 = *(float*)&ScriptParams[2];
            temp_float4 = *(float*)&ScriptParams[3];
            temp_float5 = *(float*)&ScriptParams[4];
            temp_float6 = *(float*)&ScriptParams[5];
            temp_float7 = *(float*)&ScriptParams[6];
            temp_float8 = *(float*)&ScriptParams[7];

            top1 = temp_float2 - temp_float4 * 0.5;
            top2 = temp_float6 - temp_float8 * 0.5;
            bottom1 = temp_float2 + temp_float4 * 0.5;
            bottom2 = temp_float6 + temp_float8 * 0.5;

            left1 = temp_float1 - temp_float3 * 0.5;
            left2 = temp_float5 - temp_float7 * 0.5;
            right1 = temp_float1 + temp_float3 * 0.5;
            right2 = temp_float5 + temp_float7 * 0.5;

            LatestCmpFlagResult = TRUE;
            if (bottom1 < top2)
                LatestCmpFlagResult = FALSE;
            if (top1 > bottom2)
                LatestCmpFlagResult = FALSE;
            if (right1 < left2)
                LatestCmpFlagResult = FALSE;
            if (left1 > right2)
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_OBJECT_ROTATION_VELOCITY:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempVec = pObj->GetTurnSpeed();
            TempVec = Multiply3x3(TempVec, pObj->GetMatrix());
            temp_float = TempVec.x * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[0] = temp_float;
            temp_float = TempVec.y * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[1] = temp_float;
            temp_float = TempVec.z * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[2] = temp_float;
            StoreParameters(3);
            return 0;
        case COMMAND_ADD_VELOCITY_RELATIVE_TO_OBJECT_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempCoors.x = *(float*)&ScriptParams[1];
            TempCoors.y = *(float*)&ScriptParams[2];
            TempCoors.z = *(float*)&ScriptParams[3];
            TempCoors *= SCRIPT_ONE_OFF_TIME_STEP;
            TempCoors /= TIMER_STEPS_PER_SECOND;
            if (!pObj->m_nFlags.bIsStatic)
            {
                CurrentObjectSpeed = pObj->GetMoveSpeed();
                CurrentObjectSpeed.Normalise();
                ObjForwardVec = CurrentObjectSpeed;
                if (ObjForwardVec.z != 1.0)
                {
                    ObjUpVec = CVector(0.0f, 0.0f, 1.0f);
                    ObjRightVec = CrossProduct(CurrentObjectSpeed, ObjUpVec);
                    ObjRightVec.Normalise();
                    ObjUpVec = CrossProduct(ObjRightVec, ObjForwardVec);
                    ObjUpVec.Normalise();

                    CurrentObjectSpeed = pObj->GetMoveSpeed();
                    CurrentObjectSpeed += ObjRightVec * TempCoors.x;
                    CurrentObjectSpeed += ObjForwardVec * TempCoors.y;
                    CurrentObjectSpeed += ObjUpVec * TempCoors.z;

                    if (pObj->m_nFlags.bIsStatic)
                    {
                        pObj->SetIsStatic(false);
                        pObj->AddToMovingList();
                    }
                    pObj->SetMoveSpeed(CurrentObjectSpeed);
                }
            }
            return 0;
        case COMMAND_GET_OBJECT_SPEED:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            temp_float = pObj->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND;
            *(float*)&ScriptParams[0] = temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_VAR_TEXT_LABEL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            strncpy((char*)pGlobalVar, TextLabel, 8);
            return 0;
        case COMMAND_SET_LVAR_TEXT_LABEL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            strncpy((char*)pLocalVar, TextLabel, 8);
            return 0;
        case COMMAND_IS_VAR_TEXT_LABEL_EQUAL_TO_TEXT_LABEL:
            pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            LatestCmpFlagResult = FALSE;
            if (strncmp((char*)pGlobalVar, TextLabel, 8) == 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_LVAR_TEXT_LABEL_EQUAL_TO_TEXT_LABEL:
            pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            LatestCmpFlagResult = FALSE;
            if (strncmp((char*)pLocalVar, TextLabel, 8) == 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_2D_LINES_INTERSECT_POINT:
            CollectParameters(8);
            temp_float1 = *(float*)&ScriptParams[0];
            temp_float2 = *(float*)&ScriptParams[1];
            temp_float3 = *(float*)&ScriptParams[2];
            temp_float4 = *(float*)&ScriptParams[3];
            temp_float5 = *(float*)&ScriptParams[4];
            temp_float6 = *(float*)&ScriptParams[5];
            temp_float7 = *(float*)&ScriptParams[6];
            temp_float8 = *(float*)&ScriptParams[7];

            LatestCmpFlagResult = TRUE;
            if (temp_float1 - temp_float3 == 0.0)
                temp_float9 = 0.000001f;
            else
                temp_float9 = temp_float1 - temp_float3;

            if (temp_float5 - temp_float7 == 0.0)
                temp_float10 = 0.000001f;
            else
                temp_float10 = temp_float5 - temp_float7;

            m1 = (temp_float2 - temp_float4) / temp_float9;
            m2 = (temp_float6 - temp_float8) / temp_float10;

            c1 = temp_float2 - temp_float1 * m1;
            c2 = temp_float6 - temp_float5 * m2;

            a = -m1;
            b = -m2;
            determinant1 = a - b;
            determinant2 = c1 - c2;
            determinant3 = a * c2 - b * c1;
            if (determinant1 == 0.0)
            {
                NewX = -1000000.0f;
                NewY = -1000000.0f;
                LatestCmpFlagResult = FALSE;
            }
            else
            {
                if (temp_float1 - temp_float3 == 0.0)
                    NewX = temp_float1;
                else
                    NewX = determinant2 / determinant1;

                if (temp_float2 - temp_float4 == 0.0)
                    NewY = temp_float2;
                else
                    NewY = determinant3 / determinant1;

                if (temp_float1 > temp_float3)
                {
                    temp_float = temp_float1;
                    temp_float1 = temp_float3;
                    temp_float3 = temp_float;
                }
                if (temp_float2 > temp_float4)
                {
                    temp_float = temp_float2;
                    temp_float2 = temp_float4;
                    temp_float4 = temp_float;
                }
                if (temp_float5 > temp_float7)
                {
                    temp_float = temp_float5;
                    temp_float5 = temp_float7;
                    temp_float7 = temp_float;
                }
                if (temp_float6 > temp_float8)
                {
                    temp_float = temp_float6;
                    temp_float6 = temp_float8;
                    temp_float8 = temp_float;
                }

                temp_float1 -= 0.01;
                temp_float2 -= 0.01;
                temp_float3 += 0.01;
                temp_float4 += 0.01;
                temp_float5 -= 0.01;
                temp_float6 -= 0.01;
                temp_float7 += 0.01;
                temp_float8 += 0.01;

                if ((NewX >= temp_float1) && (NewX <= temp_float3) && (NewX >= temp_float5) && (NewX <= temp_float7) && (NewY >= temp_float2) && (NewY <= temp_float4) &&
                    (NewY >= temp_float6) && (NewY <= temp_float8))
                {
                }
                else
                {
                    NewX = -1000000.0f;
                    NewY = -1000000.0f;
                    LatestCmpFlagResult = FALSE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            ScriptParams[0] = *(int32*)&NewX;
            ScriptParams[1] = *(int32*)&NewY;
            StoreParameters(2);
            return 0;
        case COMMAND_IS_2D_POINT_IN_TRIANGLE:
            return 0;
        case COMMAND_IS_2D_POINT_IN_RECTANGLE_ON_LEFT_SIDE_OF_LINE:
            return 0;
        case COMMAND_IS_2D_POINT_ON_LEFT_SIDE_OF_2D_LINE:
            return 0;
        case COMMAND_APPLY_COLLISION_ON_OBJECT:
            return 0;
        case COMMAND_SAVE_STRING_TO_DEBUG_FILE:
            for (uint16 CharLoop = 0; CharLoop < 128; CharLoop++)
                debug_string[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
            return 0;
        case COMMAND_TASK_PLAYER_ON_FOOT:
            return 0;
        case COMMAND_TASK_PLAYER_IN_CAR:
            return 0;
        case COMMAND_TASK_PAUSE:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iPauseTime = ScriptParams[1];

            pTask = new CTaskSimplePause(iPauseTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_STAND_STILL:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iStandStillTime = ScriptParams[1];

            if (iStandStillTime == SCRIPT_TIME_DEFAULT)
                pTask = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
            else if (iStandStillTime == SCRIPT_TIME_FOREVER)
                pTask = new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f);
            else
                pTask = new CTaskSimpleStandStill(iStandStillTime, false, false, 8.0f);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_FALL_AND_GET_UP:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iDirection = ScriptParams[1];
            const int iPauseTime = ScriptParams[2];

            pTask = new CTaskComplexFallAndGetUp(iDirection, iPauseTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_JUMP:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int useplayerlaunchforce = ScriptParams[1];

            pTask = new CTaskComplexJump(0);
            ((CTaskComplexJump*)pTask)->SetUsePlayerLaunchForce(useplayerlaunchforce);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_TIRED:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iTiredTime = ScriptParams[1];

            pTask = new CTaskSimpleTired(iTiredTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_DIE:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];

            pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_LOOK_AT_CHAR:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iOtherPedID = ScriptParams[1];
            int iTime = ScriptParams[2];

            if (iTime == SCRIPT_TIME_DEFAULT)
                iTime = SCRIPT_LOOK_AT_TIME;
            else if (iTime == SCRIPT_TIME_FOREVER)
                iTime = -1;

            CPed* pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_CHAR", pPed, pOtherPed, iTime, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, 6, true);
            }
            else
            {
                rw::V3d offset = {0.0f, 0.0f, 0.0f};
                pTask = new CTaskSimpleTriggerLookAt(pOtherPed, iTime, BONETAG_HEAD, offset, true, LOOK_AT_DEFAULT_SPEED, 1000, LOOK_AT_DEFAULT_PRIORITY);
                GivePedScriptedTask(-1, pTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_TASK_LOOK_AT_VEHICLE:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            int iTime = ScriptParams[2];

            if (iTime == SCRIPT_TIME_DEFAULT)
                iTime = SCRIPT_LOOK_AT_TIME;
            else if (iTime == SCRIPT_TIME_FOREVER)
                iTime = SCRIPT_LOOK_AT_FOREVER;

            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_VEHICLE", pPed, pVehicle, iTime, -1, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, 6, true);
            }
            else
            {
                rw::V3d offset = {0.0f, 0.0f, 0.0f};
                pTask = new CTaskSimpleTriggerLookAt(pVehicle, iTime, -1, offset, true, LOOK_AT_DEFAULT_SPEED, 1000, LOOK_AT_DEFAULT_PRIORITY);
                GivePedScriptedTask(-1, pTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_TASK_SAY:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SHAKE_FIST:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_COWER:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];

            pTask = new CTaskSimpleCower();
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_HANDS_UP:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            int iTime = ScriptParams[1];

            if (iTime == SCRIPT_TIME_DEFAULT)
                iTime = SCRIPT_LOOK_AT_TIME;
            else if (iTime == SCRIPT_TIME_FOREVER)
                iTime = SCRIPT_LOOK_AT_FOREVER;

            pTask = new CTaskSimpleHandsUp(iTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_DUCK:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iTime = ScriptParams[1];

            if (iTime == SCRIPT_TIME_FOREVER)
                pTask = new CTaskSimpleDuck(DUCK_STANDALONE, 0, -1);
            else if (iTime == SCRIPT_TIME_DEFAULT)
                pTask = new CTaskSimpleDuck(DUCK_STANDALONE, CTaskSimpleDuck::ms_nLengthOfDuck, -1);
            else
                pTask = new CTaskSimpleDuck(DUCK_STANDALONE, iTime, -1);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_DETONATE:
            return 0;
        case COMMAND_TASK_USE_ATM:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];

            pTask = new CTaskSimpleUseAtm();
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SCRATCH_HEAD:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];

            pTask = new CTaskSimpleScratchHead();
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_LOOK_ABOUT:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            int iTime = ScriptParams[1];

            if (iTime == SCRIPT_TIME_DEFAULT)
                iTime = SCRIPT_LOOK_AT_TIME;
            else if (iTime == SCRIPT_TIME_FOREVER)
                iTime = SCRIPT_LOOK_AT_FOREVER;

            CTask* pTask = new CTaskSimpleLookAbout(iTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_ENTER_CAR_AS_PASSENGER:
        {
            CollectParameters(4);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            const int iTime = ScriptParams[2];
            const int iSeat = ScriptParams[3];

            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

            int iTargetDoor = 0;
            if (iSeat != -1)
                iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);

            if (iTime == SCRIPT_TIME_FOREVER)
                pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor, -1, true);
            else if (iTime == SCRIPT_TIME_DEFAULT)
                pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor, CTaskComplexEnterCarAsPassengerTimed::ms_iTime, true);
            else
                pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor, iTime, true);
            ((CTaskComplexEnterCarAsPassengerTimed*)pTask)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
            CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_ENTER_CAR_AS_DRIVER:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            const int iTime = ScriptParams[2];

            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

            if (iTime == SCRIPT_TIME_FOREVER)
                pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, -1);
            else if (iTime == SCRIPT_TIME_DEFAULT)
                pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, CTaskComplexEnterCarAsDriverTimed::ms_iTime);
            else
                pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, iTime);
            ((CTaskComplexEnterCarAsDriverTimed*)pTask)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
            CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_STEAL_CAR:
            return 0;
        case COMMAND_TASK_LEAVE_CAR:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];

            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            pTask = new CTaskComplexLeaveCar(pVehicle, 0, 0, true, false);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_LEAVE_CAR_AND_DIE:
            return 0;
        case COMMAND_TASK_LEAVE_CAR_AND_FLEE:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_CAR_DRIVE:
            return 0;
        case COMMAND_TASK_CAR_DRIVE_TO_COORD:
        {
            CollectParameters(9);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_CAR_DRIVE_WANDER:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_GO_STRAIGHT_TO_COORD:
        {
            CollectParameters(6);
            const int iPedID = ScriptParams[0];
            const float x = *(float*)&ScriptParams[1];
            const float y = *(float*)&ScriptParams[2];
            const float z = *(float*)&ScriptParams[3];
            CVector vTarget(x, y, z);
            const int iMoveState = ScriptParams[4];
            const int iTime = ScriptParams[5];

            const float fTargetRadius = CTaskComplexGoToPointAndStandStill::ms_fTargetRadius;
            const float fSlowDownDistance = CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance;

            if (iTime == SCRIPT_TIME_FOREVER)
                pTask = new CTaskComplexGoToPointAndStandStill(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, false, true);
            else if (iTime == SCRIPT_TIME_DEFAULT)
                pTask = new CTaskComplexGoToPointAndStandStillTimed(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, CTaskComplexGoToPointAndStandStillTimed::ms_iTime);
            else
                pTask = new CTaskComplexGoToPointAndStandStillTimed(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, iTime);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_ACHIEVE_HEADING:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const float fHeadingDegrees = *(float*)&ScriptParams[1];
            const float fHeadingRadians = DEGTORAD(fHeadingDegrees);

            pTask = new CTaskSimpleAchieveHeading(fHeadingRadians, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_IN_DISGUISE:
            return 0;
        case COMMAND_FLUSH_ROUTE:
            CTaskComplexFollowPointRoute::ms_pointRoute.Clear();
            return 0;
        case COMMAND_EXTEND_ROUTE:
        {
            CollectParameters(3);
            const float x = *(float*)&ScriptParams[0];
            const float y = *(float*)&ScriptParams[1];
            const float z = *(float*)&ScriptParams[2];
            CVector vTarget(x, y, z);
            CTaskComplexFollowPointRoute::ms_pointRoute.Add(vTarget);
            return 0;
        }
        case COMMAND_TASK_FOLLOW_POINT_ROUTE:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iMoveState = ScriptParams[1];
            const int iMode = ScriptParams[2];

            pTask = new CTaskComplexFollowPointRoute(iMoveState, CTaskComplexFollowPointRoute::ms_pointRoute, iMode, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                                                     CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_GOTO_CHAR:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_FLEE_POINT:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_FLEE_CHAR:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
    }
    return -1;
}

int8 CRunningScript::ProcessCommands1500To1599(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle* pVehicle;
    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;
    CVector ObjRightVec, ObjUpVec, ObjForwardVec;
    CVector rightVec, upVec, forwardVec;
    float temp_float;
    CVector CurrentObjectSpeed;
    CRGBA tempRGBA;
    char AnimName[24];
    CAnimBlendAssociation* pAnim;
    CTask* pTask;
    int32 SequenceTaskID, UniqueID, ActualIndex;
    float MaxX;
    float MaxY;
    float MinX;
    float MinY;

    switch (CurrCommand)
    {
        case COMMAND_TASK_SMART_FLEE_POINT:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SMART_FLEE_CHAR:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_WANDER_STANDARD:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_KILL_CHAR_ON_FOOT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_START_RECORDING_CAR:
            CollectParameters(2);
            return 0;
        case COMMAND_START_PLAYBACK_RECORDED_CAR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STOP_PLAYBACK_RECORDED_CAR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_PAUSE_PLAYBACK_RECORDED_CAR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_UNPAUSE_PLAYBACK_RECORDED_CAR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_ESCORT_CAR_LEFT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_ESCORT_CAR_RIGHT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_ESCORT_CAR_REAR:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAR_ESCORT_CAR_FRONT:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_2D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_3D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D:
            CharInAngledAreaCheckCommand(CurrCommand);
            return 0;
        case COMMAND_IS_CHAR_IN_TAXI:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetModelIndex() == MODEL_TAXI || pPed->m_pMyVehicle->GetModelIndex() == MODEL_CABBIE)
                    LatestCmpFlagResult = TRUE; // the Taxi and the Cabbie
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_TASK_GO_TO_COORD_ANY_MEANS:
        {
            CollectParameters(6);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_GET_HEADING_FROM_VECTOR_2D:
            CollectParameters(2);
            temp_float = CGeneral::GetATanOfXY(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1]);
            temp_float = RADTODEG(temp_float);
            temp_float = temp_float - 90.0f;
            while (temp_float < 0.0f)
                temp_float += 360.0f;
            ScriptParams[0] = *(int32*)&temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_TASK_PLAY_ANIM:
            PlayAnimScriptCommand(CurrCommand);
            return 0;
        case COMMAND_LOAD_PATH_NODES_IN_AREA:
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
            ThePaths.MakeRequestForNodesToBeLoaded(MinX, MaxX, MinY, MaxY);
            return 0;
        case COMMAND_RELEASE_PATH_NODES:
            ThePaths.ReleaseRequestedNodes();
            return 0;
        case COMMAND_LOAD_CHAR_DECISION_MAKER:
        {
            CollectParameters(1);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CHAR_DECISION_MAKER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_TEXT_DROPSHADOW:
            CollectParameters(5);
            tempRGBA = CRGBA(ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4]);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadowColour = tempRGBA;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadow = ScriptParams[0];
            return 0;
        case COMMAND_IS_PLAYBACK_GOING_ON_FOR_CAR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            UpdateCompareFlag(false);
            return 0;
        }
        case COMMAND_SET_SENSE_RANGE:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const float fRange = *(float*)&ScriptParams[1];
            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                pPed->GetPedIntelligence()->SetSeeingRange(fRange);
                pPed->GetPedIntelligence()->SetHearingRange(fRange);
            }
            else
            {
                CPtrNode* pNode = CWorld::ms_listMovingEntityPtrs.GetHeadPtr();
                while (pNode)
                {
                    CEntity* pEntity = (CEntity*)pNode->GetPtr();
                    pNode = pNode->GetNextPtr();
                    if (pEntity->GetType() == ENTITY_TYPE_PED)
                    {
                        pPed = (CPed*)pEntity;
                        if (pPed->GetCharCreatedBy() == MISSION_CHAR)
                        {
                            pPed->GetPedIntelligence()->SetSeeingRange(fRange);
                            pPed->GetPedIntelligence()->SetHearingRange(fRange);
                        }
                    }
                }
            }
            return 0;
        }
        case COMMAND_IS_CHAR_PLAYING_ANIM:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            LatestCmpFlagResult = FALSE;
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            if (pAnim)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SET_CHAR_ANIM_PLAYING_FLAG:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            CollectParameters(1);
            if (pAnim)
            {
                if (ScriptParams[0])
                    pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                else
                    pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            }
            return 0;
        case COMMAND_GET_CHAR_ANIM_CURRENT_TIME:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            temp_float = 0.0f;
            if (pAnim)
                temp_float = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            ScriptParams[0] = *(int32*)&temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CHAR_ANIM_CURRENT_TIME:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            CollectParameters(1);
            temp_float = *(float*)&ScriptParams[0];
            if (pAnim)
            {
                temp_float = temp_float * pAnim->GetTotalTime();
                pAnim->SetCurrentTime(temp_float);
            }
            return 0;
        case COMMAND_OPEN_SEQUENCE_TASK:
        {
            SequenceTaskID = CollectNextParameterWithoutIncreasingPC();
            ActualIndex = CTheScripts::GetActualScriptThingIndex(SequenceTaskID, SCRIPT_THING_SEQUENCE_TASK);
            const int iTaskID = CTaskSequences::GetAvailableSlot(IsThisAMissionScript);
            if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
            {
                CTaskSequences::ms_bIsOpened[iTaskID] = true;
                CTaskSequences::ms_taskSequence[iTaskID].Flush();
                CTaskSequences::ms_iActiveSequence = iTaskID;
                ScriptParams[0] = CTheScripts::GetNewUniqueScriptThingIndex(iTaskID, SCRIPT_THING_SEQUENCE_TASK);
                if (IsThisAMissionScript)
                    CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_SEQUENCE_TASK);
            }
            else
            {
                ScriptParams[0] = -1;
            }
            StoreParameters(1);
            return 0;
        }
        case COMMAND_CLOSE_SEQUENCE_TASK:
        {
            CollectParameters(1);
            const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEQUENCE_TASK);
            if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
            {
                CTaskSequences::ms_bIsOpened[iTaskID] = false;
                CTaskSequences::ms_iActiveSequence = -1;
            }
            return 0;
        }
        case COMMAND_PERFORM_SEQUENCE_TASK:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
            if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
            {
                CTask* pTask = new CTaskComplexUseSequence(iTaskID);
                GivePedScriptedTask(iPedID, pTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_SET_CHAR_COLLISION:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->SetUsesCollision(true);
            else
                pPed->SetUsesCollision(false);
            return 0;
        case COMMAND_GET_CHAR_ANIM_TOTAL_TIME:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            temp_float = 0.0f;
            if (pAnim)
                temp_float = pAnim->GetTotalTime() * 1000.0;
            ScriptParams[0] = *(int32*)&temp_float;
            StoreParameters(1);
            return 0;
        case COMMAND_CLEAR_SEQUENCE_TASK:
            CollectParameters(1);
            UniqueID = ScriptParams[0];
            ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_SEQUENCE_TASK);
            if (ActualIndex >= 0 && ActualIndex < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
            {
                CTaskSequences::ms_bIsOpened[ActualIndex] = false;
                CTaskSequences::ms_taskSequence[ActualIndex].SetCanBeEmptied(true);
                CTheScripts::ScriptSequenceTaskArray[ActualIndex].bUsed = false;
            }
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(UniqueID, CLEANUP_SEQUENCE_TASK);
            return 0;
        case COMMAND_ADD_ATTRACTOR:
        {
            CollectParameters(6);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_ATTRACTOR:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CREATE_CHAR_AT_ATTRACTOR:
        {
            CollectParameters(4);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_LEAVE_CAR_IMMEDIATELY:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            pTask = new CTaskComplexLeaveCar(pVehicle, 0, 0, false, false);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_INCREMENT_INT_STAT:
            CollectParameters(2);
            CStats::IncrementStat(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_INCREMENT_FLOAT_STAT:
            CollectParameters(2);
            CStats::IncrementStat(ScriptParams[0], *(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_DECREMENT_INT_STAT:
            CollectParameters(2);
            CStats::DecrementStat(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_DECREMENT_FLOAT_STAT:
            CollectParameters(2);
            CStats::DecrementStat(ScriptParams[0], *(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_REGISTER_INT_STAT:
            CollectParameters(2);
            CStats::SetNewRecordStat(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_REGISTER_FLOAT_STAT:
            CollectParameters(2);
            CStats::SetNewRecordStat(ScriptParams[0], *(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_SET_INT_STAT:
            CollectParameters(2);
            CStats::SetStatValue(ScriptParams[0], ScriptParams[1]);
            return 0;
        case COMMAND_SET_FLOAT_STAT:
            CollectParameters(2);
            CStats::SetStatValue(ScriptParams[0], *(float*)&ScriptParams[1]);
            return 0;
        case COMMAND_GET_SCRIPT_TASK_STATUS:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            pPed = CPools::GetPedPool().GetAt(iPedID);
            const int iCommandType = ScriptParams[1];
            const int iTaskStatus = CPedScriptedTaskRecord::GetStatus(pPed, iCommandType);
            // no record of the task: the status is past the last stage
            ScriptParams[0] = iTaskStatus;
            if (iTaskStatus == -1)
                ScriptParams[0] = CPedScriptedTaskRecordData::MAX_NUM_STAGES;
            StoreParameters(1);
            return 0;
        }
        case COMMAND_CREATE_GROUP:
        {
            CollectParameters(1);
            CollectNextParameterWithoutIncreasingPC();
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_GROUP_LEADER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_GROUP_MEMBER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_REMOVE_GROUP:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_LEAVE_ANY_CAR:
        {
            CollectParameters(1);
            const int iPedID = ScriptParams[0];
            pTask = new CTaskComplexLeaveAnyCar(0, true, false);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_KILL_CHAR_ON_FOOT_WHILE_DUCKING:
        {
            CollectParameters(5);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_AIM_GUN_AT_CHAR:
        {
            CollectParameters(3);
            const int iPedID = ScriptParams[0];
            const int iTargetPedID = ScriptParams[1];
            pSecondPed = CPools::GetPedPool().GetAt(iTargetPedID);
            pTask = new CTaskSimpleGunControl(pSecondPed, NULL, NULL, FTASK_AIM, 1, ScriptParams[2]);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_SIDE_STEP_AND_SHOOT:
            CollectParameters(9);
            return 0;
        case COMMAND_TASK_GO_TO_COORD_WHILE_SHOOTING:
        {
            CollectParameters(8);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_TASK_STAY_IN_SAME_PLACE:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                CTaskSimpleSetStayInSamePlace task(ScriptParams[1] != 0);
                task.ProcessPed(pPed);
            }
            else
            {
                pTask = new CTaskSimpleSetStayInSamePlace(ScriptParams[1] != 0);
                GivePedScriptedTask(-1, pTask, CurrCommand);
            }
            return 0;
        }
        case COMMAND_TASK_TURN_CHAR_TO_FACE_CHAR:
        {
            CollectParameters(2);
            const int iPedID = ScriptParams[0];
            const int iOtherPedID = ScriptParams[1];
            CPed* pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);
            pTask = new CTaskComplexTurnToFaceEntityOrCoord(pOtherPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
            return 0;
        }
        case COMMAND_TASK_WANDER_COP:
            return 0;
        case COMMAND_TASK_WANDER_CRIMINAL:
            return 0;
        case COMMAND_TASK_FOLLOW_LEADER_IN_FORMATION:
            return 0;
        case COMMAND_START_ADDING_STUNT_POINTS:
            return 0;
        case COMMAND_ADD_STUNT_POINT:
            return 0;
        case COMMAND_START_PLAYING_STUNT:
            return 0;
        case COMMAND_HAS_STUNT_ENDED:
            return 0;
        case COMMAND_HAS_STUNT_FAILED:
            return 0;
        case COMMAND_START_RECORDING_STUNT:
            return 0;
        case COMMAND_STOP_RECORDING_CARS:
            return 0;
        case COMMAND_SET_CAR_PROTECT_CAR_REAR:
            return 0;
        case COMMAND_SET_CAR_PROTECT_CAR_FRONT:
            return 0;
        case COMMAND_HAVE_PATH_NODES_BEEN_LOADED:
            return 0;
        case COMMAND_LOAD_ALL_PATH_NODES_FOR_DEBUG:
            return 0;
        case COMMAND_CLEAR_ALL_DECISION_MAKERS:
            return 0;
        case COMMAND_SET_HEARING_RANGE:
            return 0;
        case COMMAND_SCRIPT_EVENT:
            return 0;
        case COMMAND_CLEAR_ALL_SEQUENCE_TASKS:
            return 0;
        case COMMAND_CLEAR_ALL_ATTRACTORS:
            return 0;
        case COMMAND_TASK_PLAY_ANIM_FOR_TIME:
            return 0;
        case COMMAND_GET_ATTEMPTS_FOR_THIS_MISSION:
            return 0;
        case COMMAND_REGISTER_THIS_MISSION_HAS_BEEN_ATTEMPTED:
            return 0;
        case COMMAND_REGISTER_THIS_MISSION_HAS_BEEN_PASSED:
            return 0;
    }
    return -1;
}

int ScriptReturnIntMax()
{
    return 0x7FFFFFFF;
}
