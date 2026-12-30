#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/ShotInfo.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Scene/Shadows.h"
#include "../World/World.h"
#include "Commands.h"
#include "Script.h"

void CRunningScript::UpdateCompareFlag(bool LatestResult)
{
    bool UseResult;

    if (NotForLatestExpression)
        UseResult = (LatestResult == FALSE);
    else
        UseResult = LatestResult;

    if (AndOrState == 0)
    {
        CmpFlag = UseResult;
    }
    else if (AndOrState >= ANDOR_ALL_MIN && AndOrState <= ANDOR_ALL_MAX)
    {
        CmpFlag &= UseResult;

        if (AndOrState == ANDOR_ALL_MIN)
            AndOrState = 0;
        else
            AndOrState--;
    }
    else if (AndOrState >= ANDOR_ANY_MIN && AndOrState <= ANDOR_ANY_MAX)
    {
        CmpFlag |= UseResult;

        if (AndOrState == ANDOR_ANY_MIN)
            AndOrState = 0;
        else
            AndOrState--;
    }
}

void CRunningScript::DoDeatharrestCheck()
{
    if (DeatharrestCheckEnabled && CTheScripts::OnAMissionFlag && *(int32*)&CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] == 1)
    {
        if (CWorld::Players[CWorld::PlayerInFocus].IsRestartingAfterDeath())
        {
            // return to where the outermost gosub was called from, and leave the mission
            while (StackDepth > 1)
                StackDepth--;

            // not inside a gosub: the mission's script ends
            if (StackDepth == 1)
                PCPointer = PCStack[--StackDepth];
            else
                PCPointer = CTheScripts::GetMainScriptAddress(0);

            CMessages::ClearSmallMessagesOnly();

            *(int32*)&CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] = 0;

            DoneDeatharrest = TRUE;

            ActivateTime = 0;
        }
    }
}

int16 CRunningScript::GetPadState(uint16 PadNumber, uint16 ButtonNumber)
{
    CPad* pPad;

    pPad = CPad::GetPad(PadNumber);

    switch (ButtonNumber)
    {
        case 0:
            return pPad->GetLeftStickX();
        case 1:
            return pPad->GetLeftStickY();
        case 2:
            return pPad->GetRightStickX();
        case 3:
            return pPad->GetRightStickY();
        case 4:
            return pPad->GetLeftShoulder1();
        case 5:
            return pPad->GetLeftShoulder2();
        case 6:
            return pPad->GetRightShoulder1();
        case 7:
            return pPad->GetRightShoulder2();
        case 8:
            return pPad->GetDPadUp();
        case 9:
            return pPad->GetDPadDown();
        case 10:
            return pPad->GetDPadLeft();
        case 11:
            return pPad->GetDPadRight();
        case 12:
            return pPad->GetStart();
        case 13:
            return pPad->GetSelect();
        case 14:
            return pPad->GetButtonSquare();
        case 15:
            return pPad->GetButtonTriangle();
        case 16:
            return pPad->GetButtonCross();
        case 17:
            return pPad->GetButtonCircle();
        case 18:
            return pPad->GetShockButtonL();
        case 19:
            return pPad->GetShockButtonR();
    }

    return 0;
}

void CTheScripts::HighlightImportantArea(uintptr_t AreaID, float X1, float Y1, float X2, float Y2, float CentreZ)
{
    float MinX, MaxX, MinY, MaxY;
    CVector Temp;

    if (X1 > X2)
    {
        MinX = X2;
        MaxX = X1;
    }
    else
    {
        MinX = X1;
        MaxX = X2;
    }

    if (Y1 > Y2)
    {
        MinY = Y2;
        MaxY = Y1;
    }
    else
    {
        MinY = Y1;
        MaxY = Y2;
    }

    Temp.x = (MinX + MaxX) * 0.5f;
    Temp.y = (MinY + MaxY) * 0.5f;

    if (CentreZ <= SCRIPT_FIND_GROUND_Z)
        Temp.z = CWorld::FindGroundZForCoord(Temp.x, Temp.y) + 2.0f;
    else
        Temp.z = CentreZ;

    CShadows::RenderIndicatorShadow(AreaID, SHAD_TYPE_ADDITIVE, NULL, &Temp, MaxX - Temp.x, 0.0f, 0.0f, Temp.y - MaxY, 0);
}

void CTheScripts::HighlightImportantAngledArea(uintptr_t AreaID, float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4, float CentreZ)
{
    float MinX, MaxX, MinY, MaxY;
    CVector Temp;

    float Centre1X, Centre1Y;
    float Centre2X, Centre2Y;
    float Centre3X, Centre3Y;
    float Centre4X, Centre4Y;

    Centre1X = (X1 + X2) * 0.5f;
    Centre1Y = (Y1 + Y2) * 0.5f;

    MinX = Centre1X;
    MaxX = Centre1X;
    MinY = Centre1Y;
    MaxY = Centre1Y;

    Centre2X = (X2 + X3) * 0.5f;
    Centre2Y = (Y2 + Y3) * 0.5f;

    if (Centre2X < MinX)
    {
        MinX = Centre2X;
    }
    else
    {
        if (Centre2X > MaxX)
            MaxX = Centre2X;
    }

    if (Centre2Y < MinY)
    {
        MinY = Centre2Y;
    }
    else
    {
        if (Centre2Y > MaxY)
            MaxY = Centre2Y;
    }

    Centre3X = (X3 + X4) * 0.5f;
    Centre3Y = (Y3 + Y4) * 0.5f;

    if (Centre3X < MinX)
    {
        MinX = Centre3X;
    }
    else
    {
        if (Centre3X > MaxX)
            MaxX = Centre3X;
    }

    if (Centre3Y < MinY)
    {
        MinY = Centre3Y;
    }
    else
    {
        if (Centre3Y > MaxY)
            MaxY = Centre3Y;
    }

    Centre4X = (X1 + X4) * 0.5f;
    Centre4Y = (Y1 + Y4) * 0.5f;

    if (Centre4X < MinX)
    {
        MinX = Centre4X;
    }
    else
    {
        if (Centre4X > MaxX)
            MaxX = Centre4X;
    }

    if (Centre4Y < MinY)
    {
        MinY = Centre4Y;
    }
    else
    {
        if (Centre4Y > MaxY)
            MaxY = Centre4Y;
    }

    Temp.x = (MinX + MaxX) * 0.5f;
    Temp.y = (MinY + MaxY) * 0.5f;

    if (CentreZ <= SCRIPT_FIND_GROUND_Z)
        Temp.z = CWorld::FindGroundZForCoord(Temp.x, Temp.y);
    else
        Temp.z = CentreZ;

    CShadows::RenderIndicatorShadow(AreaID, SHAD_TYPE_ADDITIVE, NULL, &Temp, MaxX - Temp.x, 0.0f, 0.0f, Temp.y - MaxY, 0);
}

bool CTheScripts::IsPedStopped(CPed* pPedToCheck)
{
    eMoveState PedMoveState;

    if (pPedToCheck->m_nPedFlags.bInVehicle && pPedToCheck->m_pMyVehicle)
    {
        if (pPedToCheck->m_pMyVehicle->GetDistanceTravelled() <= 0.01f * CTimer::GetTimeStep())
            return TRUE;
    }
    else
    {
        if (pPedToCheck->IsPlayer())
        {
            CAnimBlendAssociation* pTempAnim;

            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP1);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP2);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (pTempAnim)
                return FALSE;
        }

        PedMoveState = pPedToCheck->GetMoveState();

        if (PedMoveState >= PEDMOVE_WALK)
            return FALSE;

        if (!pPedToCheck->m_nPedFlags.bIsInTheAir && !pPedToCheck->m_nPedFlags.bIsLanding && pPedToCheck->m_nPedFlags.bIsStanding)
        {
            if (pPedToCheck->m_extractedVelocity.x == 0.0f && pPedToCheck->m_extractedVelocity.y == 0.0f)
                return TRUE;
        }
    }

    return FALSE;
}

bool CTheScripts::IsVehicleStopped(CVehicle* pVehicleToCheck)
{
    if (pVehicleToCheck->GetDistanceTravelled() <= 0.01f * CTimer::GetTimeStep())
        return TRUE;
    return FALSE;
}

void CTheScripts::CleanUpThisPed(CPed* pPed)
{
    // no population, ai drivers or wander tasks: the ped is only let go
    if (pPed && pPed->GetCharCreatedBy() == MISSION_CHAR)
    {
        pPed->SetCharCreatedBy(RANDOM_CHAR);
        if (!pPed->m_nPedFlags.bKeepTasksAfterCleanUp)
            pPed->SetStayInSamePlaceFlag(false);
    }
}

void CTheScripts::CleanUpThisVehicle(CVehicle* pVehicle)
{
    if (pVehicle)
    {
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            pVehicle->m_nVehicleFlags.bIsLocked = FALSE;
            pVehicle->m_nPhysicalFlags.bInfiniteMass = FALSE;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = FALSE;

            pVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE);
        }
    }
}

void CRunningScript::LocateCharCommand(int32 CurrCommand)
{
    CPed* pPed;
    CVector CharPos;
    float TargetX, TargetY, TargetZ = 0.0f;
    float TargetWidth, TargetDepth, TargetHeight = 0.0f;
    bool LatestCmpFlagResult = FALSE;
    bool Do3dCheck;
    bool IsWithinRange = FALSE;
    bool SkipRestOfCheck = FALSE;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_CHAR_ANY_MEANS_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_2D:
        case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D:
        case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D:
            if (CTheScripts::IsPedStopped(pPed) == FALSE)
            {
                LatestCmpFlagResult = FALSE;
                SkipRestOfCheck = TRUE;
            }
            break;
    }

    TargetX = *(float*)&ScriptParams[1];
    TargetY = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float*)&ScriptParams[3];
        TargetWidth = *(float*)&ScriptParams[4];
        TargetDepth = *(float*)&ScriptParams[5];
        TargetHeight = *(float*)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float*)&ScriptParams[3];
        TargetDepth = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (SkipRestOfCheck == FALSE)
    {
        LatestCmpFlagResult = FALSE;

        if (Do3dCheck)
        {
            if (CharPos.x >= TargetX - TargetWidth && CharPos.x <= TargetX + TargetWidth && CharPos.y >= TargetY - TargetDepth && CharPos.y <= TargetY + TargetDepth &&
                CharPos.z >= TargetZ - TargetHeight && CharPos.z <= TargetZ + TargetHeight)
            {
                IsWithinRange = TRUE;
            }
            else
                IsWithinRange = FALSE;
        }
        else
        {
            if (CharPos.x >= TargetX - TargetWidth && CharPos.x <= TargetX + TargetWidth && CharPos.y >= TargetY - TargetDepth && CharPos.y <= TargetY + TargetDepth)
            {
                IsWithinRange = TRUE;
            }
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_LOCATE_CHAR_ANY_MEANS_2D:
            case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_2D:
            case COMMAND_LOCATE_CHAR_ANY_MEANS_3D:
            case COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_ON_FOOT_2D:
            case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_2D:
            case COMMAND_LOCATE_CHAR_ON_FOOT_3D:
            case COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D:
                if (!pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_IN_CAR_2D:
            case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_2D:
            case COMMAND_LOCATE_CHAR_IN_CAR_3D:
            case COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D:
                if (pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    // the script and its program counter give each highlighted area a unique id
    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth,
                                                (TargetY + TargetDepth), TargetZ);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth,
                                                (TargetY + TargetDepth), SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::LocateCharCharCommand(int32 CurrCommand)
{
    CPed* pFirstPed;
    CVector FirstCharPos;
    CPed* pTargetPed;
    CVector TargetCharPos;
    float WidthFromTarget, DepthFromTarget, HeightFromTarget = 0.0f;
    bool LatestCmpFlagResult;
    bool Do3dCheck;
    bool IsWithinRange = FALSE;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CHAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    if (pTargetPed->m_nPedFlags.bInVehicle && pTargetPed->m_pMyVehicle)
        TargetCharPos = pTargetPed->m_pMyVehicle->GetPosition();
    else
        TargetCharPos = pTargetPed->GetPosition();

    WidthFromTarget = *(float*)&ScriptParams[2];
    DepthFromTarget = *(float*)&ScriptParams[3];

    if (Do3dCheck)
    {
        HeightFromTarget = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    LatestCmpFlagResult = FALSE;

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetCharPos.x - WidthFromTarget && FirstCharPos.x <= TargetCharPos.x + WidthFromTarget && FirstCharPos.y >= TargetCharPos.y - DepthFromTarget &&
            FirstCharPos.y <= TargetCharPos.y + DepthFromTarget && FirstCharPos.z >= TargetCharPos.z - HeightFromTarget && FirstCharPos.z <= TargetCharPos.z + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetCharPos.x - WidthFromTarget && FirstCharPos.x <= TargetCharPos.x + WidthFromTarget && FirstCharPos.y >= TargetCharPos.y - DepthFromTarget &&
            FirstCharPos.y <= TargetCharPos.y + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_2D:
            case COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_2D:
            case COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_3D:
                if (!pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_IN_CAR_CHAR_2D:
            case COMMAND_LOCATE_CHAR_IN_CAR_CHAR_3D:
                if (pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetCharPos.x - WidthFromTarget, TargetCharPos.y - DepthFromTarget,
                                                TargetCharPos.x + WidthFromTarget, (TargetCharPos.y + DepthFromTarget), TargetCharPos.z);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetCharPos.x - WidthFromTarget, TargetCharPos.y - DepthFromTarget,
                                                TargetCharPos.x + WidthFromTarget, (TargetCharPos.y + DepthFromTarget), SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::LocateCharCarCommand(int32 CurrCommand)
{
    CPed* pFirstPed;
    CVector FirstCharPos;
    CVehicle* pTargetVehicle;
    CVector TargetVehiclePos;
    float WidthFromTarget, DepthFromTarget, HeightFromTarget = 0.0f;
    bool LatestCmpFlagResult;
    bool Do3dCheck;
    bool IsWithinRange = FALSE;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    TargetVehiclePos = pTargetVehicle->GetPosition();

    WidthFromTarget = *(float*)&ScriptParams[2];
    DepthFromTarget = *(float*)&ScriptParams[3];

    if (Do3dCheck)
    {
        HeightFromTarget = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    LatestCmpFlagResult = FALSE;

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetVehiclePos.x - WidthFromTarget && FirstCharPos.x <= TargetVehiclePos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetVehiclePos.y - DepthFromTarget && FirstCharPos.y <= TargetVehiclePos.y + DepthFromTarget &&
            FirstCharPos.z >= TargetVehiclePos.z - HeightFromTarget && FirstCharPos.z <= TargetVehiclePos.z + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetVehiclePos.x - WidthFromTarget && FirstCharPos.x <= TargetVehiclePos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetVehiclePos.y - DepthFromTarget && FirstCharPos.y <= TargetVehiclePos.y + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_2D:
            case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_2D:
            case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D:
                if (!pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_IN_CAR_CAR_2D:
            case COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D:
                if (pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetVehiclePos.x - WidthFromTarget, TargetVehiclePos.y - DepthFromTarget,
                                                TargetVehiclePos.x + WidthFromTarget, (TargetVehiclePos.y + DepthFromTarget), TargetVehiclePos.z);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetVehiclePos.x - WidthFromTarget, TargetVehiclePos.y - DepthFromTarget,
                                                TargetVehiclePos.x + WidthFromTarget, (TargetVehiclePos.y + DepthFromTarget), SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::LocateCharObjectCommand(int32 CurrCommand)
{
    CPed* pFirstPed;
    CVector FirstCharPos;
    CObject* pTargetObj;
    CVector TargetObjectPos;
    float WidthFromTarget, DepthFromTarget, HeightFromTarget = 0.0f;
    bool LatestCmpFlagResult;
    bool Do3dCheck;
    bool IsWithinRange = FALSE;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D:
        case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D:
        case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    TargetObjectPos = pTargetObj->GetPosition();

    WidthFromTarget = *(float*)&ScriptParams[2];
    DepthFromTarget = *(float*)&ScriptParams[3];

    if (Do3dCheck)
    {
        HeightFromTarget = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    LatestCmpFlagResult = FALSE;

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetObjectPos.x - WidthFromTarget && FirstCharPos.x <= TargetObjectPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetObjectPos.y - DepthFromTarget && FirstCharPos.y <= TargetObjectPos.y + DepthFromTarget &&
            FirstCharPos.z >= TargetObjectPos.z - HeightFromTarget && FirstCharPos.z <= TargetObjectPos.z + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetObjectPos.x - WidthFromTarget && FirstCharPos.x <= TargetObjectPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetObjectPos.y - DepthFromTarget && FirstCharPos.y <= TargetObjectPos.y + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_2D:
            case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_2D:
            case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D:
                if (!pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_2D:
            case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D:
                if (pFirstPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetObjectPos.x - WidthFromTarget, TargetObjectPos.y - DepthFromTarget,
                                                TargetObjectPos.x + WidthFromTarget, (TargetObjectPos.y + DepthFromTarget), TargetObjectPos.z);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetObjectPos.x - WidthFromTarget, TargetObjectPos.y - DepthFromTarget,
                                                TargetObjectPos.x + WidthFromTarget, (TargetObjectPos.y + DepthFromTarget), SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::LocateCarCommand(int32 CurrCommand)
{
    CVehicle* pVehicle;
    CVector VehiclePos;
    float TargetX, TargetY, TargetZ = 0.0f;
    float TargetWidth, TargetDepth, TargetHeight = 0.0f;
    bool LatestCmpFlagResult = FALSE;
    bool Do3dCheck;
    bool SkipRestOfCheck = FALSE;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_CAR_3D:
        case COMMAND_LOCATE_STOPPED_CAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_STOPPED_CAR_2D:
        case COMMAND_LOCATE_STOPPED_CAR_3D:
            if (CTheScripts::IsVehicleStopped(pVehicle) == FALSE)
            {
                LatestCmpFlagResult = FALSE;
                SkipRestOfCheck = TRUE;
            }
            break;
    }

    TargetX = *(float*)&ScriptParams[1];
    TargetY = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float*)&ScriptParams[3];
        TargetWidth = *(float*)&ScriptParams[4];
        TargetDepth = *(float*)&ScriptParams[5];
        TargetHeight = *(float*)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float*)&ScriptParams[3];
        TargetDepth = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (SkipRestOfCheck == FALSE)
    {
        VehiclePos = pVehicle->GetPosition();
        LatestCmpFlagResult = FALSE;

        if (Do3dCheck)
        {
            if (VehiclePos.x >= TargetX - TargetWidth && VehiclePos.x <= TargetX + TargetWidth && VehiclePos.y >= TargetY - TargetDepth && VehiclePos.y <= TargetY + TargetDepth &&
                VehiclePos.z >= TargetZ - TargetHeight && VehiclePos.z <= TargetZ + TargetHeight)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        else
        {
            if (VehiclePos.x >= TargetX - TargetWidth && VehiclePos.x <= TargetX + TargetWidth && VehiclePos.y >= TargetY - TargetDepth && VehiclePos.y <= TargetY + TargetDepth)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth,
                                                (TargetY + TargetDepth), TargetZ);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth,
                                                (TargetY + TargetDepth), SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::LocateObjectCommand(int32 CurrCommand)
{
    CObject* pObj;
    CVector ObjectPos;
    float TargetX, TargetY, TargetZ = 0.0f;
    float TargetWidth, TargetDepth, TargetHeight = 0.0f;
    bool LatestCmpFlagResult;
    bool Do3dCheck;
    int32 HighlightArea;

    switch (CurrCommand)
    {
        case COMMAND_LOCATE_OBJECT_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX = *(float*)&ScriptParams[1];
    TargetY = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float*)&ScriptParams[3];
        TargetWidth = *(float*)&ScriptParams[4];
        TargetDepth = *(float*)&ScriptParams[5];
        TargetHeight = *(float*)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float*)&ScriptParams[3];
        TargetDepth = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    ObjectPos = pObj->GetPosition();
    LatestCmpFlagResult = FALSE;

    if (Do3dCheck)
    {
        if (ObjectPos.x >= TargetX - TargetWidth && ObjectPos.x <= TargetX + TargetWidth && ObjectPos.y >= TargetY - TargetDepth && ObjectPos.y <= TargetY + TargetDepth &&
            ObjectPos.z >= TargetZ - TargetHeight && ObjectPos.z <= TargetZ + TargetHeight)
        {
            LatestCmpFlagResult = TRUE;
        }
    }
    else
    {
        if (ObjectPos.x >= TargetX - TargetWidth && ObjectPos.x <= TargetX + TargetWidth && ObjectPos.y >= TargetY - TargetDepth && ObjectPos.y <= TargetY + TargetDepth)
        {
            LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth, TargetY + TargetDepth,
                                                TargetZ);
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX - TargetWidth, TargetY - TargetDepth, TargetX + TargetWidth, TargetY + TargetDepth,
                                                SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::CharInAngledAreaCheckCommand(int32 CurrCommand)
{
    CPed* pPed;
    CVector CharPos;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    bool SkipRestOfCheck = FALSE;
    bool Do3dCheck;
    bool LatestCmpFlagResult = FALSE;
    bool IsWithinRange = FALSE;

    int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToPed;

    float DistanceFrom1To2, DistanceFrom1To4Test;

    switch (CurrCommand)
    {
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_3D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(9);
    else
        CollectParameters(7);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D:
            if (CTheScripts::IsPedStopped(pPed) == FALSE)
            {
                LatestCmpFlagResult = FALSE;
                SkipRestOfCheck = TRUE;
            }
            break;
    }

    TargetX1 = *(float*)&ScriptParams[1];
    TargetY1 = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[3];
        TargetX2 = *(float*)&ScriptParams[4];
        TargetY2 = *(float*)&ScriptParams[5];
        TargetZ2 = *(float*)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float*)&ScriptParams[7];
        HighlightArea = ScriptParams[8];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        DistanceFrom1To4 = *(float*)&ScriptParams[5];
        HighlightArea = ScriptParams[6];
    }

    RadiansBetweenFirstTwoPoints = CMaths::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4)) + TargetX2;
    TargetY3 = TargetY2 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, (TargetY2 - TargetY1));
    vec1To4 = CVector2D(TargetX4 - TargetX1, TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    if (SkipRestOfCheck == FALSE)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            CharPos = pPed->m_pMyVehicle->GetPosition();
        else
            CharPos = pPed->GetPosition();

        LatestCmpFlagResult = FALSE;
        vec1ToPed = CVector2D(CharPos.x - TargetX1, CharPos.y - TargetY1);

        vec1To2.Normalise();
        TestDistance = DotProduct(vec1ToPed, vec1To2);

        if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
        {
            vec1To4.Normalise();
            TestDistance = DotProduct(vec1ToPed, vec1To4);

            if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
            {
                if (Do3dCheck)
                {
                    if (CharPos.z >= TargetZ1 && CharPos.z <= TargetZ2)
                        IsWithinRange = TRUE;
                }
                else
                    IsWithinRange = TRUE;
            }
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D:
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D:
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D:
                if (!pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D:
            case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D:
                if (pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::ObjectInAngledAreaCheckCommand(int32 CurrCommand)
{
    CObject* pObject;
    CVector ObjectPos;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    bool Do3dCheck;
    bool LatestCmpFlagResult;

    int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToObject;

    float DistanceFrom1To2, DistanceFrom1To4Test;

    switch (CurrCommand)
    {
        case COMMAND_IS_OBJECT_IN_ANGLED_AREA_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(9);
    else
        CollectParameters(7);

    pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX1 = *(float*)&ScriptParams[1];
    TargetY1 = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[3];
        TargetX2 = *(float*)&ScriptParams[4];
        TargetY2 = *(float*)&ScriptParams[5];
        TargetZ2 = *(float*)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float*)&ScriptParams[7];
        HighlightArea = ScriptParams[8];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        DistanceFrom1To4 = *(float*)&ScriptParams[5];
        HighlightArea = ScriptParams[6];
    }

    RadiansBetweenFirstTwoPoints = CMaths::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4)) + TargetX2;
    TargetY3 = TargetY2 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, (TargetY2 - TargetY1));
    vec1To4 = CVector2D((TargetX4 - TargetX1), TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    ObjectPos = pObject->GetPosition();

    LatestCmpFlagResult = FALSE;
    vec1ToObject = CVector2D(ObjectPos.x - TargetX1, ObjectPos.y - TargetY1);

    vec1To2.Normalise();
    TestDistance = DotProduct(vec1ToObject, vec1To2);

    if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
    {
        vec1To4.Normalise();
        TestDistance = DotProduct(vec1ToObject, vec1To4);

        if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
        {
            if (Do3dCheck)
            {
                if (ObjectPos.z >= TargetZ1 && ObjectPos.z <= TargetZ2)
                    LatestCmpFlagResult = TRUE;
            }
            else
                LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::FlameInAngledAreaCheckCommand(int32 CurrCommand)
{
    CVector FlamePos;
    uint16 FlameLoop;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    bool Do3dCheck;
    bool LatestCmpFlagResult = FALSE;

    int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToFlame;

    float DistanceFrom1To2, DistanceFrom1To4Test;

    switch (CurrCommand)
    {
        case COMMAND_IS_FLAME_IN_ANGLED_AREA_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    TargetX1 = *(float*)&ScriptParams[0];
    TargetY1 = *(float*)&ScriptParams[1];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[2];
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        TargetZ2 = *(float*)&ScriptParams[5];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float*)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[2];
        TargetY2 = *(float*)&ScriptParams[3];
        DistanceFrom1To4 = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    RadiansBetweenFirstTwoPoints = CMaths::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4)) + TargetX2;
    TargetY3 = TargetY2 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 + (-DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, TargetY2 - TargetY1);
    vec1To4 = CVector2D(TargetX4 - TargetX1, TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    // every shot in ShotInfo.cpp's gaShotInfo[MAX_SHOTS] that may be a flame
    FlameLoop = 0;
    while (FlameLoop < MAX_SHOTS && LatestCmpFlagResult == FALSE)
    {
        if (CShotInfo::GetPositionOfPossibleFlame(FlameLoop, FlamePos))
        {
            vec1ToFlame = CVector2D(FlamePos.x - TargetX1, FlamePos.y - TargetY1);

            vec1To2.Normalise();
            TestDistance = DotProduct(vec1ToFlame, vec1To2);

            if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
            {
                vec1To4.Normalise();
                TestDistance = DotProduct(vec1ToFlame, vec1To4);

                if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
                {
                    if (Do3dCheck)
                    {
                        if (FlamePos.z >= TargetZ1 && FlamePos.z <= TargetZ2)
                            LatestCmpFlagResult = TRUE;
                    }
                    else
                        LatestCmpFlagResult = TRUE;
                }
            }
        }

        FlameLoop++;
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::CharInAreaCheckCommand(int32 CurrCommand)
{
    CPed* pPed;
    CVector CharPos;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float temp_float;

    bool SkipRestOfCheck = FALSE;
    bool Do3dCheck;
    bool LatestCmpFlagResult = FALSE;
    bool IsWithinRange = FALSE;

    int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
        case COMMAND_IS_CHAR_IN_AREA_3D:
        case COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();

    switch (CurrCommand)
    {
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D:
        case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D:
            if (CTheScripts::IsPedStopped(pPed) == FALSE)
            {
                LatestCmpFlagResult = FALSE;
                SkipRestOfCheck = TRUE;
            }
            break;
    }

    TargetX1 = *(float*)&ScriptParams[1];
    TargetY1 = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[3];
        TargetX2 = *(float*)&ScriptParams[4];
        TargetY2 = *(float*)&ScriptParams[5];
        TargetZ2 = *(float*)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    if (SkipRestOfCheck == FALSE)
    {
        LatestCmpFlagResult = FALSE;
        if (Do3dCheck)
        {
            if (CharPos.x >= TargetX1 && CharPos.x <= TargetX2 && CharPos.y >= TargetY1 && CharPos.y <= TargetY2 && CharPos.z >= TargetZ1 && CharPos.z <= TargetZ2)
                IsWithinRange = TRUE;
            else
                IsWithinRange = FALSE;
        }
        else
        {
            if (CharPos.x >= TargetX1 && CharPos.x <= TargetX2 && CharPos.y >= TargetY1 && CharPos.y <= TargetY2)
                IsWithinRange = TRUE;
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
            case COMMAND_IS_CHAR_IN_AREA_2D:
            case COMMAND_IS_CHAR_IN_AREA_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_3D:
                LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_IS_CHAR_IN_AREA_ON_FOOT_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D:
            case COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D:
                if (!pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
            case COMMAND_IS_CHAR_IN_AREA_IN_CAR_2D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D:
            case COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D:
            case COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D:
                if (pPed->m_nPedFlags.bInVehicle)
                    LatestCmpFlagResult = TRUE;
                break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::CarInAreaCheckCommand(int32 CurrCommand)
{
    CVehicle* pVehicle;
    CVector VehiclePos;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float temp_float;

    bool SkipRestOfCheck = FALSE;
    bool Do3dCheck;
    bool LatestCmpFlagResult = FALSE;

    int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
        case COMMAND_IS_CAR_IN_AREA_3D:
        case COMMAND_IS_CAR_STOPPED_IN_AREA_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
        case COMMAND_IS_CAR_STOPPED_IN_AREA_2D:
        case COMMAND_IS_CAR_STOPPED_IN_AREA_3D:
            if (CTheScripts::IsVehicleStopped(pVehicle) == FALSE)
            {
                LatestCmpFlagResult = FALSE;
                SkipRestOfCheck = TRUE;
            }
            break;
    }

    TargetX1 = *(float*)&ScriptParams[1];
    TargetY1 = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[3];
        TargetX2 = *(float*)&ScriptParams[4];
        TargetY2 = *(float*)&ScriptParams[5];
        TargetZ2 = *(float*)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    if (SkipRestOfCheck == FALSE)
    {
        VehiclePos = pVehicle->GetPosition();
        LatestCmpFlagResult = FALSE;

        if (Do3dCheck)
        {
            if (VehiclePos.x >= TargetX1 && VehiclePos.x <= TargetX2 && VehiclePos.y >= TargetY1 && VehiclePos.y <= TargetY2 && VehiclePos.z >= TargetZ1 &&
                VehiclePos.z <= TargetZ2)
                LatestCmpFlagResult = TRUE;
        }
        else
        {
            if (VehiclePos.x >= TargetX1 && VehiclePos.x <= TargetX2 && VehiclePos.y >= TargetY1 && VehiclePos.y <= TargetY2)
                LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, SCRIPT_FIND_GROUND_Z);
    }
}

void CRunningScript::ObjectInAreaCheckCommand(int32 CurrCommand)
{
    CObject* pObj;
    CVector ObjectPos;

    float TargetX1, TargetY1, TargetZ1 = 0.0f;
    float TargetX2, TargetY2, TargetZ2 = 0.0f;
    float temp_float;

    bool Do3dCheck;
    bool LatestCmpFlagResult;

    int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
        case COMMAND_IS_OBJECT_IN_AREA_3D:
            Do3dCheck = TRUE;
            break;
        default:
            Do3dCheck = FALSE;
            break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX1 = *(float*)&ScriptParams[1];
    TargetY1 = *(float*)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float*)&ScriptParams[3];
        TargetX2 = *(float*)&ScriptParams[4];
        TargetY2 = *(float*)&ScriptParams[5];
        TargetZ2 = *(float*)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float*)&ScriptParams[3];
        TargetY2 = *(float*)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    ObjectPos = pObj->GetPosition();

    LatestCmpFlagResult = FALSE;
    if (Do3dCheck)
    {
        if (ObjectPos.x >= TargetX1 && ObjectPos.x <= TargetX2 && ObjectPos.y >= TargetY1 && ObjectPos.y <= TargetY2 && ObjectPos.z >= TargetZ1 && ObjectPos.z <= TargetZ2)
            LatestCmpFlagResult = TRUE;
    }
    else
    {
        if (ObjectPos.x >= TargetX1 && ObjectPos.x <= TargetX2 && ObjectPos.y >= TargetY1 && ObjectPos.y <= TargetY2)
            LatestCmpFlagResult = TRUE;
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((uintptr_t)this + (uintptr_t)PCPointer, TargetX1, TargetY1, TargetX2, TargetY2, SCRIPT_FIND_GROUND_Z);
    }
}
