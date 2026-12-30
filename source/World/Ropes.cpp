#include "Ropes.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/Sprite.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "Camera/Camera.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Scene/FrameView.h"
#include "World.h"

#include <tracy/Tracy.hpp>

CRope CRopes::aRopes[MAX_ROPES];
int32 CRopes::PlayerControlsCrane;

uint16 RopeIndices[64] = {
    0,  1,  1,  2,  2,  3,  3,  4,  4,  5,  5,  6,  6,  7,  7,  8,  8,  9,  9,  10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16,
    16, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32,
};

void CRopes::Init()
{
    int32 C;
    for (C = 0; C < MAX_ROPES; C++)
        aRopes[C].RopeType = ROPETYPE_NONE;
    PlayerControlsCrane = CONTROL_NONE;
}

bool CRopes::IsCarriedByRope(CPhysical* pPhysical)
{
    if (!pPhysical)
        return false;

    for (int C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE && aRopes[C].m_pWinchCarriedObject == pPhysical)
            return true;
    }
    return false;
}

bool CRope::DoControlsApply()
{
    bool bCraneControlled = (RopeType == ROPETYPE_CRANEDOCKS && CRopes::PlayerControlsCrane == CONTROL_DOCKCRANE) ||
                            (RopeType == ROPETYPE_CRANEBUILDINGSITE && CRopes::PlayerControlsCrane == CONTROL_BUILDINGSITECRANE) ||
                            (RopeType == ROPETYPE_CRANELASVEGAS && CRopes::PlayerControlsCrane == CONTROL_LASVEGASCRANE) ||
                            RopeType == ROPETYPE_CRANEQUARRY && CRopes::PlayerControlsCrane == CONTROL_QUARRYCRANE;
    return (bCraneControlled || RopeType == ROPETYPE_WINCHMAGNET || RopeType == ROPETYPE_RCHELI || RopeType == ROPETYPE_WINCHPEOPLEPICKUP) ? true : false;
}

int32 CRopes::FindRope(uintptr_t ID)
{
    int32 C;
    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE && aRopes[C].ID == ID)
            return C;
    }
    return -1;
}

void CRope::CreateHookObjectForRope()
{
    int32 MI;

    if (m_pWinchHookObject)
        return;

    switch (RopeType)
    {
        case ROPETYPE_WINCHMAGNET:
        case ROPETYPE_CRANEDOCKS:
        case ROPETYPE_CRANEQUARRY:
        case ROPETYPE_CRANELASVEGAS:
            MI = MODEL_INDUS_MAGNET;
            break;
        case ROPETYPE_WINCHPEOPLEPICKUP:
            // the game has no CJ_PLAYER_HARNESS, its lookup gave model 0
            MI = MODEL_NULL;
            break;
        case ROPETYPE_CRANEBUILDINGSITE:
            MI = MODEL_DYN_WREKING_BALL;
            break;
        case ROPETYPE_RCHELI:
            MI = MODEL_MINI_MAGNET;
            break;
        default:
            return;
    }

    m_pWinchHookObject = new CObject(MI, true);
    REGISTER_REFERENCE(m_pWinchHookObject, (CEntity**)&m_pWinchHookObject);
    m_pWinchHookObject->SetPosition(aCoors[31]);
    m_pWinchHookObject->ObjectCreatedBy = GAME_OBJECT;
    m_pWinchHookObject->SetIsStatic(false);
    m_pWinchHookObject->SetNeverGoStatic(true);
    CWorld::Add(m_pWinchHookObject);
    m_pWinchCarriedObject = NULL;
    m_WinchDisabled = 0;
}

bool CRope::UpdateWeightInRope(CVector WeightCoors, float RelativeWeight, CVector* pNewWeightCoors)
{
    int32 i;
    CVector RopeBase = aCoors[FixedAtNode];
    float RopeLength = (ROPE_NUM_POINTS - 1 - FixedAtNode) * m_SegmentLength;
    CVector Diff = WeightCoors - RopeBase;
    float Dist = Diff.Magnitude();

    aCoors[31] = WeightCoors;

    if (Dist < RopeLength)
    {
        for (int32 NumFudgeLoops = 0; NumFudgeLoops < 6; NumFudgeLoops++)
        {
            for (int32 Point = ROPE_NUM_POINTS - 1; Point > FixedAtNode + 1; Point--)
            {
                CVector OldCoors = aCoors[Point - 1];
                float DistBetweenLinks;
                if ((aCoors[Point] - aCoors[Point - 1]).Magnitude() > m_SegmentLength)
                {
                    DistBetweenLinks = (aCoors[Point] - aCoors[Point - 1]).Magnitude();
                    aCoors[Point - 1] = aCoors[Point] + (aCoors[Point - 1] - aCoors[Point]) * (m_SegmentLength / DistBetweenLinks);
                    aSpeeds[Point - 1] = (aCoors[Point - 1] - OldCoors) / CTimer::GetTimeStep();
                }
                else
                    Point = 0;
            }
            for (int32 Point = FixedAtNode + 1; Point < ROPE_NUM_POINTS - 1; Point++)
            {
                CVector OldCoors = aCoors[Point];
                float DistBetweenLinks;
                if ((aCoors[Point] - aCoors[Point - 1]).Magnitude() > m_SegmentLength)
                {
                    DistBetweenLinks = (aCoors[Point] - aCoors[Point - 1]).Magnitude();
                    aCoors[Point] = aCoors[Point - 1] + (aCoors[Point] - aCoors[Point - 1]) * (m_SegmentLength / DistBetweenLinks);
                }
            }
        }
        for (int32 Point = ROPE_NUM_POINTS - 1; Point > FixedAtNode + 1; Point--)
        {
            CVector OldCoors = aCoors[Point - 1];
            float DistBetweenLinks;
            if ((aCoors[Point] - aCoors[Point - 1]).Magnitude() > m_SegmentLength)
            {
                DistBetweenLinks = (aCoors[Point] - aCoors[Point - 1]).Magnitude();
                aCoors[Point - 1] = aCoors[Point] + (aCoors[Point - 1] - aCoors[Point]) * (m_SegmentLength / DistBetweenLinks);
            }
            else
                break;
        }
        return false;
    }

    *pNewWeightCoors = RopeBase + Diff * (RopeLength / Dist);
    for (i = FixedAtNode + 1; i < ROPE_NUM_POINTS; i++)
    {
        Diff.Normalise();
        Diff *= m_SegmentLength;
        aCoors[i] = RopeBase + Diff * (i - FixedAtNode);
    }
    return true;
}

float CRopes::FindPickUpHeight(CEntity* pCarried)
{
    return (CModelInfo::GetColModel(pCarried->GetModelIndex()).GetBoundBoxMax().z);
}

void CRope::Remove()
{
    RopeType = ROPETYPE_NONE;
    if (m_pWinchCarriedObject)
        ReleasePickedUpObject();
    if (m_pWinchHookObject)
    {
        CWorld::Remove(m_pWinchHookObject);
        delete m_pWinchHookObject;
        m_pWinchHookObject = NULL;
    }
}

void CRope::ReleasePickedUpObject()
{
    if (m_pWinchCarriedObject)
    {
        m_pWinchCarriedObject->SetNeverGoStatic(false);
        m_pWinchCarriedObject->m_nPhysicalFlags.bCarriedByRope = false;
        m_pWinchCarriedObject = NULL;
    }
    m_pWinchHookObject->SetUsesCollision(true);
    m_WinchDisabled = 60;
}

void CRope::Render()
{
    int32 C;

    if (g_view.IsSphereVisible(aCoors[ROPE_NUM_POINTS / 2], 20.0f))
    {
        float Dist = (g_view.GetCamPosition() - aCoors[0]).Magnitude2D();
        if (Dist < 120.0f)
        {
            DefinedState();
            for (C = 0; C < ROPE_NUM_POINTS; C++)
            {
                TempVertexBuffer.m_3d[C].setColor(0, 0, 0, 128);
                TempVertexBuffer.m_3d[C].setX(aCoors[C].x);
                TempVertexBuffer.m_3d[C].setY(aCoors[C].y);
                TempVertexBuffer.m_3d[C].setZ(aCoors[C].z);
            }
            rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
            rw::SetRenderState(rw::VERTEXALPHA, TRUE);
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
            rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
            rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
            rw::im3d::Transform(TempVertexBuffer.m_3d, ROPE_NUM_POINTS, NULL, 0);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, RopeIndices, 2 * (ROPE_NUM_POINTS - 1));
                rw::im3d::End();
            }
            if (RopeType == ROPETYPE_CRANEQUARRY)
            {
                TempVertexBuffer.m_3d[0].setColor(0, 0, 0, 128);
                TempVertexBuffer.m_3d[0].setX(aCoors[0].x);
                TempVertexBuffer.m_3d[0].setY(aCoors[0].y);
                TempVertexBuffer.m_3d[0].setZ(aCoors[0].z);
                TempVertexBuffer.m_3d[1].setColor(0, 0, 0, 128);
                TempVertexBuffer.m_3d[1].setX(709.32f);
                TempVertexBuffer.m_3d[1].setY(916.2f);
                TempVertexBuffer.m_3d[1].setZ(53.0f);
                rw::im3d::Transform(TempVertexBuffer.m_3d, 2, NULL, 0);
                {
                    rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, RopeIndices, 2);
                    rw::im3d::End();
                }
            }
        }
    }
}

void CRopes::Render()
{
    CRenderZone zone("CRopes::Render");
    int32 C;
    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE)
            aRopes[C].Render();
    }
}

void CRopes::Shutdown()
{
    int32 C;

    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE)
            aRopes[C].Remove();
    }
}

int32 CRopes::RegisterRope(uintptr_t ID, uint32 ArgRopeType, CVector Coors, bool bKeepAliveForAWhile, uint8 ArgFixedAtNode, bool bArgSitOnGround, CPhysical* pArgConnectedTo,
                           int32 LifeTime)
{
    int32 C, Point;

    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE && aRopes[C].ID == ID)
        {
            aRopes[C].aCoors[0] = Coors;
            aRopes[C].aSpeeds[0] = CVector(0.0f, 0.0f, 0.0f);
            aRopes[C].bUpdatedThisFrame = true;
            aRopes[C].FixedAtNode = ArgFixedAtNode;
            for (int32 i = 0; i <= aRopes[C].FixedAtNode; i++)
            {
                aRopes[C].aCoors[i] = Coors;
                aRopes[C].aSpeeds[i] = CVector(0.0f, 0.0f, 0.0f);
            }
            aRopes[C].CreateHookObjectForRope();
            return true;
        }
    }

    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType == ROPETYPE_NONE)
        {
            aRopes[C].ID = ID;
            aRopes[C].aCoors[0] = Coors;
            aRopes[C].aSpeeds[0] = CVector(0.0f, 0.0f, 0.0f);
            aRopes[C].bUpdatedThisFrame = true;
            aRopes[C].FixedAtNode = ArgFixedAtNode;
            aRopes[C].bWeightInRope = false;
            aRopes[C].bSitOnGround = bArgSitOnGround;
            aRopes[C].GroundHeight = 0.0f;
            aRopes[C].m_pWinchHookObject = NULL;
            aRopes[C].m_pWinchCarriedObject = NULL;
            if (pArgConnectedTo && pArgConnectedTo->GetIsTypeVehicle())
                aRopes[C].m_fWinchHeight = 0.9f;
            else
                aRopes[C].m_fWinchHeight = 0.5f;
            aRopes[C].m_WinchDisabled = 0;
            aRopes[C].pConnectedTo = pArgConnectedTo;
            aRopes[C].RopeType = ArgRopeType;
            if (pArgConnectedTo)
                REGISTER_REFERENCE(aRopes[C].pConnectedTo, (CEntity**)&aRopes[C].pConnectedTo);
            if (bKeepAliveForAWhile)
                aRopes[C].TimeToBeKeptAliveTill = CTimer::GetTimeInMilliseconds() + LifeTime;
            else
                aRopes[C].TimeToBeKeptAliveTill = 0;

            switch (aRopes[C].RopeType)
            {
                case ROPETYPE_CRANEDOCKS:
                    aRopes[C].m_RopeLength = 50.0f;
                    aRopes[C].m_SegmentLength = 50.0f / 31.0f;
                    break;
                case ROPETYPE_CRANEBUILDINGSITE:
                case ROPETYPE_CRANEQUARRY:
                case ROPETYPE_CRANELASVEGAS:
                    aRopes[C].m_RopeLength = 68.0f;
                    aRopes[C].m_SegmentLength = 68.0f / 31.0f;
                    break;
                case ROPETYPE_RCHELI:
                    aRopes[C].m_RopeLength = 10.0f;
                    aRopes[C].m_SegmentLength = 10.0f / 31.0f;
                    break;
                default:
                    aRopes[C].m_RopeLength = 20.0f;
                    aRopes[C].m_SegmentLength = 20.0f / 31.0f;
                    break;
            }

            if (aRopes[C].RopeType >= ROPETYPE_CRANEDOCKS && aRopes[C].RopeType <= ROPETYPE_CRANELASVEGAS)
            {
                for (Point = 1; Point < ROPE_NUM_POINTS; Point++)
                    aRopes[C].aCoors[Point] = aRopes[C].aCoors[Point - 1] - CVector(0.0f, 0.0f, aRopes[C].m_SegmentLength);
            }
            else
            {
                for (Point = 1; Point < ROPE_NUM_POINTS; Point++)
                {
                    if (Point & 1)
                        aRopes[C].aCoors[Point] = aRopes[C].aCoors[Point - 1] + CVector(aRopes[C].m_SegmentLength, 0.0f, 0.0f);
                    else
                        aRopes[C].aCoors[Point] = aRopes[C].aCoors[Point - 1] - CVector(aRopes[C].m_SegmentLength, 0.0f, 0.0f);
                    aRopes[C].aSpeeds[Point] = CVector(0.0f, 0.0f, 0.0f);
                }
            }

            aRopes[C].CreateHookObjectForRope();
            return true;
        }
    }
    return false;
}

void CRope::Update()
{
    int32 Point;
    CVector OldCoors;
    float DampingFactor = CMaths::Pow(0.8f, CTimer::GetTimeStep());
    CPhysical* pWeightPhys;
    float fMoveDistance, RelHookWeight, GapZ;
    CVector NewWeightCoors, CarriedObjectCoors, RoofCoors;
    CVector EndOfRopeCoors, EndOfRopeSpeed, EndOfRopeCoorsLittleHigher, ObjUp;
    int32 i;

    float DistToCam = (TheCamera.GetPosition() - aCoors[0]).Magnitude2D();
    if (DistToCam < 200.0f)
    {
        if (!bUpdatedThisFrame && CTimer::GetTimeInMilliseconds() > TimeToBeKeptAliveTill)
        {
            aSpeeds[0].z -= CTimer::GetTimeStep() * 0.0015f;
            aCoors[0] += aSpeeds[0] * CTimer::GetTimeStep();
        }
        if (bSitOnGround && CTimer::IsTick30Period(8, 2))
            GroundHeight = CWorld::FindGroundZFor3DCoord(aCoors[0].x, aCoors[0].y, aCoors[0].z, NULL, NULL);
        if (bSitOnGround && m_pWinchCarriedObject &&
            (m_pWinchCarriedObject->GetIsTypeVehicle() || m_pWinchCarriedObject->GetModelIndex() == MODEL_KMB_CONTAINER_RED ||
             m_pWinchCarriedObject->GetModelIndex() == MODEL_KMB_CONTAINER_YEL || m_pWinchCarriedObject->GetModelIndex() == MODEL_KMB_CONTAINER_BLUE ||
             m_pWinchCarriedObject->GetModelIndex() == MODEL_KMB_CONTAINER_OPEN))
            GroundHeight = m_pWinchHookObject->GetPosition().z - 0.5f;

        // the rope is 32 points hanging from aCoors[0] (the points up to FixedAtNode don't move): each free point gets
        // a little random sway, its parent's speed blended in and gravity, is pulled back to m_SegmentLength from its
        // parent, and keeps what it actually moved as its speed
        for (Point = FixedAtNode + 1; Point < ROPE_NUM_POINTS; Point++)
        {
            OldCoors = aCoors[Point];
            aSpeeds[Point].x += ((CGeneral::GetRandomNumber() & 15) - 8) * 0.001f;
            aSpeeds[Point].y += ((CGeneral::GetRandomNumber() & 15) - 8) * 0.001f;
            aSpeeds[Point] = aSpeeds[Point - 1] * (1.0f - DampingFactor) + aSpeeds[Point] * DampingFactor;
            aCoors[Point].z -= CTimer::GetTimeStep() * 0.15f;
            if (bSitOnGround)
                aCoors[Point].z = MAX(aCoors[Point].z, GroundHeight + 0.3f);
            aCoors[Point] = aCoors[Point - 1] + (aCoors[Point] - aCoors[Point - 1]) * (m_SegmentLength / (aCoors[Point] - aCoors[Point - 1]).Magnitude());
            aSpeeds[Point] = (aCoors[Point] - OldCoors) / CTimer::GetTimeStep();
        }

        if (RopeType == ROPETYPE_WINCHMAGNET || RopeType == ROPETYPE_WINCHPEOPLEPICKUP || RopeType == ROPETYPE_CRANEDOCKS || RopeType == ROPETYPE_CRANEBUILDINGSITE ||
            RopeType == ROPETYPE_CRANELASVEGAS || RopeType == ROPETYPE_CRANEQUARRY || RopeType == ROPETYPE_RCHELI)
        {
            // m_fWinchHeight is how far the hook is wound up, as a fraction of the rope's length (0.01 to 0.9): the
            // helicopter winches take the pad's car gun up/down, the cranes square to raise and cross to lower, each
            // only while the scripts allow it
            if (DoControlsApply())
            {
                if (RopeType == ROPETYPE_WINCHMAGNET || RopeType == ROPETYPE_WINCHPEOPLEPICKUP || RopeType == ROPETYPE_RCHELI)
                {
                    int16 PadPosition = CPad::GetPad(0)->GetCarGunUpDown();
                    if ((PadPosition < 0 && CTheScripts::bEnableCraneRaise) || (PadPosition > 0 && CTheScripts::bEnableCraneLower))
                        m_fWinchHeight -= CTimer::GetTimeStep() * PadPosition * 0.00001f;
                    m_fWinchHeight = CMaths::Min(0.84f, m_fWinchHeight);
                }
                else
                {
                    if (CTheScripts::bEnableCraneRaise)
                    {
                        fMoveDistance = CTimer::GetTimeStep() * CPad::GetPad(0)->GetButtonSquare() * 0.00001f;
                        if ((RopeType == ROPETYPE_CRANEDOCKS || RopeType == ROPETYPE_CRANEBUILDINGSITE || RopeType == ROPETYPE_CRANELASVEGAS || RopeType == ROPETYPE_CRANEQUARRY) &&
                            fMoveDistance > 0.0f)
                        {
                            if (m_fWinchHeight + fMoveDistance < 0.9f)
                                AudioEngine.ReportMissionAudioEvent(AUDIO_EVENT_CRANE_WINCH_MOVE, pConnectedTo, 0.0f, 1.0f);
                        }
                        m_fWinchHeight += fMoveDistance;
                    }
                    if (CTheScripts::bEnableCraneLower)
                    {
                        fMoveDistance = CTimer::GetTimeStep() * CPad::GetPad(0)->GetButtonCross() * 0.00001f;
                        if ((RopeType == ROPETYPE_CRANEDOCKS || RopeType == ROPETYPE_CRANEBUILDINGSITE || RopeType == ROPETYPE_CRANELASVEGAS || RopeType == ROPETYPE_CRANEQUARRY) &&
                            fMoveDistance > 0.0f)
                        {
                            if (m_fWinchHeight - fMoveDistance > 0.01f)
                                AudioEngine.ReportMissionAudioEvent(AUDIO_EVENT_CRANE_WINCH_MOVE, pConnectedTo, 0.0f, 1.0f);
                        }
                        m_fWinchHeight -= fMoveDistance;
                    }
                }
            }
            m_fWinchHeight = CMaths::Max(0.01f, m_fWinchHeight);
            m_fWinchHeight = CMaths::Min(0.9f, m_fWinchHeight);

            static const float RelHookWeightHook = 0.06f;
            static const float RelHookWeightCar = 0.13f;
            if (m_pWinchCarriedObject)
            {
                pWeightPhys = m_pWinchCarriedObject;
                float LoadMass = pWeightPhys->GetMass();
                if (pWeightPhys->GetModelIndex() == MODEL_SECURICA)
                    LoadMass = 750.0f;
                RelHookWeight = CMaths::Min(0.5f, RelHookWeightHook + LoadMass * (RelHookWeightCar / 1200.0f));
                m_pWinchCarriedObject->m_nNoOfStaticFrames = 0;
            }
            else
            {
                pWeightPhys = m_pWinchHookObject;
                RelHookWeight = RelHookWeightHook;
                m_pWinchHookObject->SetUsesCollision(true);
            }

            if (pWeightPhys)
            {
                if (UpdateWeightInRope(pWeightPhys->GetPosition(), 0.1f, &NewWeightCoors))
                {
                    pWeightPhys->SetPosition(NewWeightCoors);
                    CVector WeightSpeed = pWeightPhys->GetMoveSpeed();
                    CVector OffsetOfRope = aCoors[0] - pConnectedTo->GetPosition();
                    CVector RopeBaseSpeed = pConnectedTo->GetSpeed(OffsetOfRope);
                    if (RopeType == ROPETYPE_CRANEDOCKS || RopeType == ROPETYPE_CRANEBUILDINGSITE || RopeType == ROPETYPE_CRANEQUARRY || RopeType == ROPETYPE_CRANELASVEGAS)
                        RopeBaseSpeed = CVector(0.0f, 0.0f, 0.0f);
                    // relative to the rope's base, the weight may not move away from it (the rope doesn't stretch):
                    // drop the speed's outward part, and share the change between the weight and what holds the rope
                    WeightSpeed -= RopeBaseSpeed;
                    CVector Diff = pWeightPhys->GetPosition() - aCoors[0];
                    Diff.Normalise();
                    float DotPr = DotProduct(Diff, WeightSpeed);
                    if (DotPr > 0.0f)
                        WeightSpeed -= DotPr * Diff;
                    WeightSpeed += RopeBaseSpeed;
                    CVector SpeedChange = WeightSpeed - pWeightPhys->GetMoveSpeed();
                    pWeightPhys->SetMoveSpeed(pWeightPhys->GetMoveSpeed() + SpeedChange * (1.0f - RelHookWeight));
                    pConnectedTo->SetMoveSpeed(pConnectedTo->GetMoveSpeed() - RelHookWeight * SpeedChange);
                    // a carried object turns a tenth of the way per frame towards hanging along the rope; the hook
                    // hangs straight
                    if (m_pWinchCarriedObject)
                    {
                        CMatrix OriginalMatrix(pWeightPhys->GetMatrix());
                        pWeightPhys->GetMatrix().ForceUpVector(-Diff);
                        CMatrix NewMatrix(pWeightPhys->GetMatrix());
                        pWeightPhys->GetMatrix().xx = (0.1f * NewMatrix.xx) + (0.9f * OriginalMatrix.xx);
                        pWeightPhys->GetMatrix().yx = (0.1f * NewMatrix.yx) + (0.9f * OriginalMatrix.yx);
                        pWeightPhys->GetMatrix().zx = (0.1f * NewMatrix.zx) + (0.9f * OriginalMatrix.zx);
                        pWeightPhys->GetMatrix().xy = (0.1f * NewMatrix.xy) + (0.9f * OriginalMatrix.xy);
                        pWeightPhys->GetMatrix().yy = (0.1f * NewMatrix.yy) + (0.9f * OriginalMatrix.yy);
                        pWeightPhys->GetMatrix().zy = (0.1f * NewMatrix.zy) + (0.9f * OriginalMatrix.zy);
                        pWeightPhys->GetMatrix().xz = (0.1f * NewMatrix.xz) + (0.9f * OriginalMatrix.xz);
                        pWeightPhys->GetMatrix().yz = (0.1f * NewMatrix.yz) + (0.9f * OriginalMatrix.yz);
                        pWeightPhys->GetMatrix().zz = (0.1f * NewMatrix.zz) + (0.9f * OriginalMatrix.zz);
                    }
                    else
                        pWeightPhys->GetMatrix().ForceUpVector(-Diff);
                }
                if (m_pWinchCarriedObject)
                {
                    m_pWinchHookObject->GetMatrix() = m_pWinchCarriedObject->GetMatrix();
                    m_pWinchHookObject->SetMoveSpeed(m_pWinchCarriedObject->GetMoveSpeed());
                    m_pWinchHookObject->SetPosition(m_pWinchCarriedObject->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(m_pWinchCarriedObject)));
                }
            }

            EndOfRopeCoors = aCoors[31];

            if (m_pWinchCarriedObject)
            {
                if (DoControlsApply() && CTheScripts::bEnableCraneRelease && CPad::GetPad(0)->CarGunJustDown())
                    ReleasePickedUpObject();
                if (m_pWinchCarriedObject && m_pWinchCarriedObject->m_nPhysicalFlags.bRenderScorched)
                    ReleasePickedUpObject();
                if (m_pWinchCarriedObject && m_pWinchCarriedObject->GetIsTypeVehicle())
                {
                    CVehicle* pCarriedVehicle = (CVehicle*)m_pWinchCarriedObject;
                    if (pCarriedVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE && pCarriedVehicle->pDriver)
                        ReleasePickedUpObject();
                }
            }
            else
            {
                if (m_WinchDisabled)
                    m_WinchDisabled--;
                else
                {
                    bool bPickUpCars = false;
                    bool bPickUpRCTiger = false;
                    bool bPickUpPeds = false;
                    bool bPickUpObjects1 = false;
                    bool bPickUpObjects2 = false;
                    bool bPickUpObjects3 = false;
                    bool bPickUpObjects4 = false;

                    // what each rope can pick up: bPickUpObjects1-4 are the object models tested below
                    switch (RopeType)
                    {
                        case ROPETYPE_WINCHMAGNET:
                            bPickUpCars = true;
                            break;
                        case ROPETYPE_WINCHPEOPLEPICKUP:
                            bPickUpPeds = true;
                            break;
                        case ROPETYPE_CRANEDOCKS:
                            bPickUpCars = true;
                            bPickUpObjects1 = true;
                            break;
                        case ROPETYPE_CRANEBUILDINGSITE:
                            break;
                        case ROPETYPE_CRANELASVEGAS:
                            bPickUpObjects2 = true;
                            break;
                        case ROPETYPE_CRANEQUARRY:
                            bPickUpCars = true;
                            bPickUpObjects3 = true;
                            break;
                        case ROPETYPE_RCHELI:
                            bPickUpObjects4 = true;
                            bPickUpRCTiger = true;
                            break;
                    }

                    if (bPickUpCars || bPickUpRCTiger)
                    {
                        CVehiclePool& VehPool = CPools::GetVehiclePool();
                        CVehicle* pVehicle;
                        i = VehPool.GetSize();
                        while (i--)
                        {
                            pVehicle = VehPool.GetSlot(i);
                            if (pVehicle &&
                                (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE && !pVehicle->pDriver) ||
                                 pVehicle->GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK || pVehicle->GetModelIndex() == MODEL_DINGHY ||
                                 pVehicle->GetModelIndex() == MODEL_VORTEX) &&
                                !pVehicle->m_nPhysicalFlags.bRenderScorched && pVehicle->m_nVehicleFlags.bWinchCanPickMeUp)
                            {
                                if (!bPickUpRCTiger || pVehicle->GetModelIndex() == MODEL_RCTIGER)
                                {
                                    if (pVehicle->WinchType == WINCHTYPE_NONE)
                                    {
                                        RoofCoors = pVehicle->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pVehicle));
                                        float Dist = (RoofCoors - EndOfRopeCoors).Magnitude();
                                        if (Dist < 2.5f)
                                        {
                                            m_pWinchCarriedObject = pVehicle;
                                            REGISTER_REFERENCE(m_pWinchCarriedObject, (CEntity**)&m_pWinchCarriedObject);
                                            m_pWinchCarriedObject->m_nPhysicalFlags.bCarriedByRope = true;
                                            m_pWinchHookObject->SetPosition(m_pWinchCarriedObject->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pVehicle)));
                                            m_pWinchHookObject->SetUsesCollision(false);
                                            GapZ = EndOfRopeCoors.z - RoofCoors.z;
                                            if (GapZ > 0.0f)
                                            {
                                                m_fWinchHeight -= GapZ / m_RopeLength;
                                                m_fWinchHeight -= m_SegmentLength / m_RopeLength;
                                                m_fWinchHeight = CMaths::Max(m_fWinchHeight, 0.01f);
                                            }
                                            break;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    if (bPickUpPeds && !m_pWinchCarriedObject)
                    {
                        CPedPool& PedPool = CPools::GetPedPool();
                        CPed* pPed;
                        i = PedPool.GetSize();
                        while (i--)
                        {
                            pPed = PedPool.GetSlot(i);
                            if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->IsPlayer() && !pPed->m_nPedFlags.bInVehicle)
                            {
                                CVector PickUpCoors = pPed->GetPosition();
                                float Dist = (PickUpCoors - EndOfRopeCoors).Magnitude();
                                if (Dist < 2.5f)
                                {
                                    m_pWinchCarriedObject = pPed;
                                    REGISTER_REFERENCE(m_pWinchCarriedObject, (CEntity**)&m_pWinchCarriedObject);
                                    m_pWinchCarriedObject->m_nPhysicalFlags.bCarriedByRope = true;
                                    m_pWinchHookObject->SetPosition(m_pWinchCarriedObject->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pPed)));
                                    m_pWinchHookObject->SetUsesCollision(false);
                                    GapZ = EndOfRopeCoors.z - RoofCoors.z;
                                    if (GapZ > 0.0f)
                                    {
                                        m_fWinchHeight -= GapZ / m_RopeLength;
                                        m_fWinchHeight -= m_SegmentLength / m_RopeLength;
                                        m_fWinchHeight = CMaths::Max(m_fWinchHeight, 0.01f);
                                    }
                                    break;
                                }
                            }
                        }
                    }

                    if ((bPickUpObjects1 || bPickUpObjects2 || bPickUpObjects3 || bPickUpObjects4) && !m_pWinchCarriedObject)
                    {
                        CObjectPool& ObjectPool = CPools::GetObjectPool();
                        CObject* pObject;
                        i = ObjectPool.GetSize();
                        while (i--)
                        {
                            pObject = ObjectPool.GetSlot(i);
                            if (pObject && pObject->m_nObjectFlags.bWinchCanPickMeUp)
                            {
                                if ((bPickUpObjects1 && (pObject->GetModelIndex() == MODEL_KMB_CONTAINER_RED || pObject->GetModelIndex() == MODEL_KMB_CONTAINER_YEL ||
                                                         pObject->GetModelIndex() == MODEL_KMB_CONTAINER_BLUE || pObject->GetModelIndex() == MODEL_BARREL4 ||
                                                         pObject->GetModelIndex() == MODEL_KMB_CONTAINER_OPEN)) ||
                                    (bPickUpObjects2 && pObject->GetModelIndex() == MODEL_BLOCKPALLET) ||
                                    (bPickUpObjects3 &&
                                     (pObject->GetModelIndex() == MODEL_DYN_QUARRYROCK01 || pObject->GetModelIndex() == MODEL_DYN_QUARRYROCK02 ||
                                      pObject->GetModelIndex() == MODEL_DYN_QUARRYROCK03 || pObject->GetModelIndex() == MODEL_DEAD_TIED_COP) &&
                                     !pObject->m_pAttachToEntity) ||
                                    (bPickUpObjects4 && (pObject->GetModelIndex() == MODEL_WONG_DISH)))
                                {
                                    RoofCoors = pObject->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pObject));
                                    // the magnet crane's crates can be grabbed by whichever side is uppermost:
                                    // Orientation counts the quarter turns about their forward axis (applied once
                                    // picked up) that bring that side to the top
                                    int32 Orientation = 0;
                                    if (pObject->GetModelIndex() == MODEL_KMB_CONTAINER_RED || pObject->GetModelIndex() == MODEL_KMB_CONTAINER_YEL ||
                                        pObject->GetModelIndex() == MODEL_KMB_CONTAINER_BLUE || pObject->GetModelIndex() == MODEL_KMB_CONTAINER_OPEN)
                                    {
                                        CVector RoofCoors2 = pObject->GetMatrix() * CVector(0.0f, 0.0f, -CRopes::FindPickUpHeight(pObject));
                                        if (RoofCoors2.z > RoofCoors.z)
                                        {
                                            RoofCoors = RoofCoors2;
                                            Orientation = 2;
                                        }
                                        RoofCoors2 = pObject->GetMatrix() * CVector(CRopes::FindPickUpHeight(pObject), 0.0f, 0.0f);
                                        if (RoofCoors2.z > RoofCoors.z)
                                        {
                                            RoofCoors = RoofCoors2;
                                            Orientation = 3;
                                        }
                                        RoofCoors2 = pObject->GetMatrix() * CVector(-CRopes::FindPickUpHeight(pObject), 0.0f, 0.0f);
                                        if (RoofCoors2.z > RoofCoors.z)
                                        {
                                            RoofCoors = RoofCoors2;
                                            Orientation = 1;
                                        }
                                    }
                                    float Dist = (RoofCoors - EndOfRopeCoors).Magnitude();
                                    if (Dist < 2.5f)
                                    {
                                        m_pWinchCarriedObject = pObject;
                                        REGISTER_REFERENCE(m_pWinchCarriedObject, (CEntity**)&m_pWinchCarriedObject);
                                        m_pWinchCarriedObject->m_nPhysicalFlags.bCarriedByRope = true;
                                        m_pWinchHookObject->SetPosition(m_pWinchCarriedObject->GetMatrix() * CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pObject)));
                                        m_pWinchHookObject->SetUsesCollision(false);
                                        if (m_pWinchCarriedObject->GetIsStatic())
                                        {
                                            m_pWinchCarriedObject->SetIsStatic(false);
                                            m_pWinchCarriedObject->AddToMovingList();
                                        }
                                        m_pWinchCarriedObject->SetNeverGoStatic(true);
                                        GapZ = EndOfRopeCoors.z - RoofCoors.z;
                                        if (GapZ > 0.0f)
                                        {
                                            m_fWinchHeight -= GapZ / m_RopeLength;
                                            m_fWinchHeight -= m_SegmentLength / m_RopeLength;
                                            m_fWinchHeight = CMaths::Max(m_fWinchHeight, 0.01f);
                                        }
                                        while (Orientation > 0)
                                        {
                                            Orientation--;
                                            CVector Temp = m_pWinchCarriedObject->GetMatrix().GetRight();
                                            m_pWinchCarriedObject->GetMatrix().GetRight() = m_pWinchCarriedObject->GetMatrix().GetUp();
                                            m_pWinchCarriedObject->GetMatrix().GetUp() = -Temp;
                                        }
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (!bUpdatedThisFrame && aCoors[0].z < -50.0f)
            Remove();
        bUpdatedThisFrame = false;
    }
}

void CRopes::Update()
{
    ZoneScopedN("CRopes::Update");
    int32 C;
    for (C = 0; C < MAX_ROPES; C++)
    {
        if (aRopes[C].RopeType != ROPETYPE_NONE)
            aRopes[C].Update();
    }
}
