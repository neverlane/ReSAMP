#include "WorldTick.h"

#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/Console.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/ActorPool.h"
#include "../Network/RemotePlayer.h"
#include "../Peds/IK/PedIK.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/Task.h"
#include "../Renderer/Draw.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Vehicle.h"
#include "Camera/Camera.h"
#include "Entity/Physical.h"
#include "Pools.h"
#include "Scene/GpuScene.h"
#include "World.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <vector>

// what's this near our player or the camera, or can get to our player in this many seconds, never goes without collision
static const float TICK_FULL_RANGE = 15.0f;
static const float TICK_FULL_SECONDS = 1.0f;
// what's out of sight and further from our player than this, and can't get to it in this many seconds, isn't
static const float TICK_TOUCH_RANGE = 3.0f;
static const float TICK_TOUCH_SECONDS = 0.5f;
// further away it has half the turns
static const float TICK_NEAR_RANGE = 40.0f;
static const int32 TICK_DEFAULT_RATE = 60;
static const int32 TICK_LEAST_RATE = 30;
static const float TICK_FOV = 70.0f;
// peds in a square of this size have their turns together, the crowd's contacts are solved between those that have
static const float TICK_CELL = 12.0f;
// what's left after a time step of the difference in how it's shown, and the least of it
static const float TICK_ERROR_LEFT = 0.75f;
static const float TICK_MIN_ERROR = 0.002f;
// put this far away it's there at once, it isn't shown on its way
static const float TICK_JUMP = 1.0f;
// a turn shorter than this part of the period waits for the next one
static const float TICK_LEAST_TURN = 0.25f;
// the most a frame's time step can be
static const float TICK_MAX_STEP = 3.0f;
// how long it has to be out of sight to go without collision, and what's added to its size for a camera that turns: so
// much and a part of the distance
static const float TICK_UNSEEN_TIME = 0.3f * TIMER_STEPS_PER_SECOND;
static const float TICK_UNSEEN_MARGIN = 2.0f;
// one that rests and moves has a turn after so long without packets, it has to stop when none come
static const float TICK_REST_TIME = 0.5f * TIMER_STEPS_PER_SECOND;
static const uint32 TICK_REST_MS = 500;
static const float TICK_UNSEEN_MARGIN_SHARE = 0.2f;
// and how far it gets in this many seconds, so one that runs to a corner is there before it's seen
static const float TICK_UNSEEN_AHEAD = 0.25f;
// an actor this near its heading has turned
static const float TICK_ACTOR_TURNED = 0.01f;
// a vehicle with less health burns
static const float TICK_BURNING_HEALTH = 250.0f;
// further from its sync's place than this something holds it, that's its collision's to solve
static const float TICK_MAX_OFFSET = 1.5f;
static const float TICK_MAX_OFFSET_Z = 0.7f;
// what's left of a led ped's way to its sync's place after a time step
static const float TICK_WALK_ERROR_LEFT = 0.85f;
// a ped that ran into something, jumped or lost the ground has its collision for so long
static const float TICK_COLLIDES_TIME = 0.5f * TIMER_STEPS_PER_SECOND;
// it goes up and down stairs and slopes in one turn no further than this, faster up or down by its sync it's in the air
static const float TICK_MAX_STEP_UP = 0.4f;
static const float TICK_MAX_WALK_SPEED_Z = 0.1f;
static const float TICK_PED_RADIUS = 0.35f;
// what's left after a time step of the way to where a vehicle's sync has it, that's about 200 ms. the most that isn't a jump
static const float TICK_VEHICLE_ERROR_LEFT = 0.9f;
static const float TICK_VEHICLE_JUMP = 15.0f;

static void OnTickRateChanged(CConVarBase& variable);
static CConVar<int32> s_tickRate("cl_remote_tickrate", TICK_DEFAULT_RATE, 0, 240,
                                 "Turns a second of the remote players, half of it far away. 0 is every frame for those in sight, 30 the least", CVAR_SAVE, OnTickRateChanged);

static CConVar s_hiddenPhysics("cl_remote_hidden_physics", false, "Remote players out of sight have the physics of those in sight", CVAR_SAVE);

static void OnTickRateChanged(CConVarBase&)
{
    if (s_tickRate.Get() != 0 && s_tickRate.Get() < TICK_LEAST_RATE)
        s_tickRate.Set(TICK_LEAST_RATE);
}

static float s_fNearPeriod = TIMER_STEPS_PER_SECOND / TICK_DEFAULT_RATE;
static float s_fFarPeriod = s_fNearPeriod * 2.0f;

static float s_fFrameStep = 1.0f;
// of what's being processed
static float s_fStep = 1.0f;
// in the near periods, a far one is two
static float s_fClock;

// the poses of a ped's last two turns. what's done to the shown one after (the ik, the head, the poses of the special
// actions) is done in place each frame, from these again and not on top of itself
struct SPedPose
{
    CPed* pPed = nullptr;
    rw::Clump* pClump = nullptr;
    bool bSlopePitch = false;
    bool bDontUpdateHierarchy = false;
    bool bFrom = false;
    std::vector<RpHAnimBlendInterpFrame> aFrom, aTo;
};
static SPedPose s_aPoses[NUM_PEDS];

// how a vehicle steers and leans, its turns' and the shown one
struct SVehicleAngles
{
    static const int32 NUM = 3;
    float aFrom[NUM], aTo[NUM], aShown[NUM];
};
static SVehicleAngles s_aAngles[NUM_VEHICLES];

// our own player and what it drives: always every frame, by the frame's time step, where their own physics has them
static bool IsOurs(const CEntity* pEntity)
{
    const CPed* pPlayer = FindPlayerPed();
    return pPlayer && (pEntity == pPlayer || (pPlayer->m_nPedFlags.bInVehicle && pPlayer->m_pMyVehicle == pEntity && pPlayer->m_pMyVehicle->pDriver == pPlayer));
}

struct SPlace
{
    CVector vecRight, vecForward, vecUp, vecPos;
};

struct SPlaces
{
    // what the last two turns left
    SPlace from, to;
    // where it is for its sync and its next turn, and where it's shown
    SPlace own, shown;
};
static SPlaces s_aPedPlaces[NUM_PEDS];
static SPlaces s_aVehiclePlaces[NUM_VEHICLES];

static SPlaces& GetPlaces(CPhysical* pPhysical)
{
    ASSERT(pPhysical->GetIsTypePed() || pPhysical->GetIsTypeVehicle(), "only peds and vehicles have turns");
    if (pPhysical->GetIsTypePed())
        return s_aPedPlaces[CPools::GetPedPool().GetJustIndex((CPed*)pPhysical)];
    return s_aVehiclePlaces[CPools::GetVehiclePool().GetJustIndex((CVehicle*)pPhysical)];
}

static SPlace GetPlace(CPhysical* pPhysical)
{
    const CMatrix& mat = pPhysical->GetMatrix();
    return {mat.GetRight(), mat.GetForward(), mat.GetUp(), mat.GetTranslate()};
}

static bool IsSame(const CVector& a, const CVector& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

static bool IsSameRotation(const SPlace& a, const SPlace& b)
{
    return IsSame(a.vecRight, b.vecRight) && IsSame(a.vecForward, b.vecForward) && IsSame(a.vecUp, b.vecUp);
}

static void CopyRotation(SPlace& to, const SPlace& from)
{
    to.vecRight = from.vecRight;
    to.vecForward = from.vecForward;
    to.vecUp = from.vecUp;
}

static void SetMatrix(CPhysical* pPhysical, const SPlace& place)
{
    CMatrix& mat = pPhysical->GetMatrix();
    mat.GetRight() = place.vecRight;
    mat.GetForward() = place.vecForward;
    mat.GetUp() = place.vecUp;
    mat.GetTranslate() = place.vecPos;
}

static void Put(CPhysical* pPhysical, const SPlace& place)
{
    const SPlace now = GetPlace(pPhysical);
    if (IsSame(now.vecPos, place.vecPos) && IsSameRotation(now, place))
        return;
    ASSERT(!IsOurs(pPhysical), "only its own physics moves our player");
    SetMatrix(pPhysical, place);
    CWorld::UpdateMoved(pPhysical);
}

static SPlace GetBetween(const SPlace& from, const SPlace& to, float fShare)
{
    if (fShare >= 1.0f)
        return to;
    SPlace place = to;
    place.vecPos = from.vecPos + (to.vecPos - from.vecPos) * fShare;
    // turned further than this it was put so
    const float LEAST_COS = 0.5f;
    if (IsSameRotation(from, to) || DotProduct(from.vecForward, to.vecForward) < LEAST_COS || DotProduct(from.vecUp, to.vecUp) < LEAST_COS)
        return place;
    CMatrix mat;
    mat.GetRight() = from.vecRight + (to.vecRight - from.vecRight) * fShare;
    mat.GetForward() = from.vecForward + (to.vecForward - from.vecForward) * fShare;
    mat.GetUp() = from.vecUp + (to.vecUp - from.vecUp) * fShare;
    mat.Reorthogonalise();
    place.vecRight = mat.GetRight();
    place.vecForward = mat.GetForward();
    place.vecUp = mat.GetUp();
    return place;
}

// the shown time is a period behind the frame's
static float GetShare(const STick& tick)
{
    if (tick.fPeriod == 0.0f || tick.bRests || tick.fLastStep == 0.0f)
        return 1.0f;
    return CLAMP(1.0f - (tick.fPeriod - tick.fStep) / tick.fLastStep, 0.0f, 1.0f);
}

// the time between its last two turns is no shorter than its period, as if it had gone the same way before
static void Stretch(STick& tick, SPlaces& places)
{
    if (tick.fLastStep == 0.0f || tick.fLastStep >= tick.fPeriod)
        return;
    places.from.vecPos = places.to.vecPos - (places.to.vecPos - places.from.vecPos) * (tick.fPeriod / tick.fLastStep);
    tick.fLastStep = tick.fPeriod;
}

static int32 GetAngles(CVehicle* pVehicle, float* apAngles[SVehicleAngles::NUM])
{
    apAngles[0] = &pVehicle->m_fSteerAngle;
    const int32 type = pVehicle->GetVehicleType();
    CRideAnimData* pRide = nullptr;
    if (type == VEHICLE_TYPE_BIKE || type == VEHICLE_TYPE_BMX)
        pRide = &((CBike*)pVehicle)->RideAnimData;
    else if (type == VEHICLE_TYPE_QUADBIKE)
        pRide = &((CQuadBike*)pVehicle)->RideAnimData;
    if (!pRide)
        return 1;
    apAngles[1] = &pRide->m_fBarSteerAngle;
    apAngles[2] = &pRide->m_fLeanAngle;
    return 3;
}

static SVehicleAngles& GetTickAngles(CVehicle* pVehicle)
{
    return s_aAngles[CPools::GetVehiclePool().GetJustIndex(pVehicle)];
}

static void SaveAngles(CVehicle* pVehicle, bool bNew)
{
    SVehicleAngles& angles = GetTickAngles(pVehicle);
    float* apAngles[SVehicleAngles::NUM];
    const int32 num = GetAngles(pVehicle, apAngles);
    for (int32 i = 0; i < num; i++)
    {
        angles.aFrom[i] = bNew ? *apAngles[i] : angles.aTo[i];
        angles.aTo[i] = angles.aShown[i] = *apAngles[i];
    }
}

static void ShowAngles(CVehicle* pVehicle, float fShare)
{
    SVehicleAngles& angles = GetTickAngles(pVehicle);
    float* apAngles[SVehicleAngles::NUM];
    const int32 num = GetAngles(pVehicle, apAngles);
    for (int32 i = 0; i < num; i++)
    {
        // somebody has set it since
        if (*apAngles[i] != angles.aShown[i])
            angles.aFrom[i] = angles.aTo[i] = *apAngles[i];
        *apAngles[i] = angles.aShown[i] = angles.aFrom[i] + (angles.aTo[i] - angles.aFrom[i]) * fShare;
    }
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ((CBike*)pVehicle)->m_bLeanMatrix = false;
}

static CAnimBlendClumpData* GetSkinnedClumpData(CPed* pPed)
{
    rw::Clump* pClump = (rw::Clump*)pPed->GetRwObject();
    if (!pClump || !IsClumpSkinned(pClump))
        return nullptr;
    CAnimBlendClumpData* pData = RPANIMBLENDCLUMPDATAPTR(pClump);
    return pData && pData->GetFrameDataArray() ? pData : nullptr;
}

static bool HasOffscreenPose(CPed* pPed)
{
    CAnimBlendClumpData* pData = GetSkinnedClumpData(pPed);
    return pData && (pData->GetFrameDataArray()[0].Flags & ANIMFRAME_UPDATED_OFFSCREEN);
}

static void SavePose(CPed* pPed, bool bNew)
{
    SPedPose& pose = s_aPoses[CPools::GetPedPool().GetJustIndex(pPed)];
    CAnimBlendClumpData* pData = GetSkinnedClumpData(pPed);
    // one made off the screen has only a part of the bones, the rest may be made any time
    if (!pData || (pData->GetFrameDataArray()[0].Flags & ANIMFRAME_UPDATED_OFFSCREEN))
    {
        pose.pPed = nullptr;
        return;
    }
    const size_t num = pData->GetNumberOfBones();
    pose.bFrom = !bNew && pose.pPed == pPed && pose.pClump == (rw::Clump*)pPed->GetRwObject() && pose.aTo.size() == num;
    pose.aFrom.swap(pose.aTo);
    pose.pPed = pPed;
    pose.pClump = (rw::Clump*)pPed->GetRwObject();
    pose.bSlopePitch = pPed->m_ik.IsFlagSet(PEDIK_SLOPE_PITCH);
    pose.bDontUpdateHierarchy = pPed->m_nFlags.bDontUpdateHierarchy;
    pose.aTo.resize(num);
    const AnimBlendFrameData* pFrames = pData->GetFrameDataArray();
    for (size_t i = 0; i < num; i++)
    {
        if (pFrames[i].pStdKeyFrame)
            pose.aTo[i] = *pFrames[i].pStdKeyFrame;
    }
}

static RpHAnimBlendInterpFrame GetBetween(const RpHAnimBlendInterpFrame& from, const RpHAnimBlendInterpFrame& to, float fShare)
{
    RpHAnimBlendInterpFrame frame;
    const rw::Quat &a = from.q, &b = to.q;
    // the shorter way round
    const float fFrom = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f ? fShare - 1.0f : 1.0f - fShare;
    rw::Quat& q = frame.q;
    q.x = a.x * fFrom + b.x * fShare;
    q.y = a.y * fFrom + b.y * fShare;
    q.z = a.z * fFrom + b.z * fShare;
    q.w = a.w * fFrom + b.w * fShare;
    const float fLength = CMaths::Sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (fLength > 0.0f)
    {
        q.x /= fLength;
        q.y /= fLength;
        q.z /= fLength;
        q.w /= fLength;
    }
    frame.t.x = from.t.x + (to.t.x - from.t.x) * fShare;
    frame.t.y = from.t.y + (to.t.y - from.t.y) * fShare;
    frame.t.z = from.t.z + (to.t.z - from.t.z) * fShare;
    return frame;
}

static void ShowPose(CPed* pPed, float fShare)
{
    ASSERT(!IsOurs(pPed), "our player's pose is its own animations'");
    const SPedPose& pose = s_aPoses[CPools::GetPedPool().GetJustIndex(pPed)];
    if (pose.pPed != pPed || pose.pClump != (rw::Clump*)pPed->GetRwObject())
        return;
    CAnimBlendClumpData* pData = GetSkinnedClumpData(pPed);
    if (!pData || (size_t)pData->GetNumberOfBones() != pose.aTo.size())
        return;
    const bool bBetween = pose.bFrom && fShare < 1.0f;
    AnimBlendFrameData* pFrames = pData->GetFrameDataArray();
    for (size_t i = 0; i < pose.aTo.size(); i++)
    {
        if (pFrames[i].pStdKeyFrame)
            *pFrames[i].pStdKeyFrame = bBetween ? GetBetween(pose.aFrom[i], pose.aTo[i], fShare) : pose.aTo[i];
    }
    if (pose.bSlopePitch)
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    pPed->m_nFlags.bDontUpdateHierarchy = pose.bDontUpdateHierarchy;
}

// what flies or floats
static bool IsCraft(CVehicle* pVehicle)
{
    const int32 type = pVehicle->GetVehicleType();
    return type == VEHICLE_TYPE_HELI || type == VEHICLE_TYPE_PLANE || type == VEHICLE_TYPE_BOAT;
}

// one a remote player drives, not a train, not one that tows
static bool CanVehicleWait(CVehicle* pVehicle)
{
    const int32 type = pVehicle->GetVehicleType();
    if (type != VEHICLE_TYPE_CAR && type != VEHICLE_TYPE_QUADBIKE && type != VEHICLE_TYPE_BIKE && type != VEHICLE_TYPE_BMX && !IsCraft(pVehicle))
        return false;
    CPed* pPlayer = FindPlayerPed();
    if (pVehicle->m_nVehicleFlags.bIsRCVehicle || pVehicle->GetStatus() == STATUS_WRECKED || !pVehicle->GetUsesCollision() || pVehicle->m_pAttachToEntity ||
        pVehicle->m_pTowingVehicle || pVehicle->m_pVehicleBeingTowed || pVehicle->m_nVehicleFlags.bRestingOnPhysical || pPlayer->m_pMyVehicle == pVehicle ||
        pPlayer->m_pGroundPhysical == pVehicle)
        return false;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pVehicle->pDriver);
    return pRemote && pRemote->GetState() == PLAYER_STATE_DRIVER && pVehicle->pDriver->m_nPedFlags.bInVehicle && pRemote->GetVehicle() == pVehicle;
}

// the vehicle a remote player sits in, it has its turns with it. null when it's getting out or the vehicle has none
static CVehicle* GetRidden(CPhysical* pPhysical)
{
    if (!pPhysical->GetIsTypePed())
        return nullptr;
    CPed* pPed = (CPed*)pPhysical;
    CVehicle* pVehicle = pPed->m_nPedFlags.bInVehicle ? pPed->m_pMyVehicle : nullptr;
    if (!pVehicle || !pVehicle->m_pMovingListNode || !pPed->IsAlive() || !CRemotePlayer::FindFromPed(pPed) || pPed->HasLeaveCarTask())
        return nullptr;
    return pVehicle;
}

// a remote player on foot, whose place and speed are its sync's
static bool CanWait(CPhysical* pPhysical)
{
    if (pPhysical->GetIsTypeVehicle())
        return CanVehicleWait((CVehicle*)pPhysical);
    CPed* pPed = (CPed*)pPhysical;
    if (pPed->m_nPedFlags.bInVehicle || pPed->m_pAttachToEntity || !pPed->GetUsesCollision() || !pPed->IsAlive())
        return false;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed);
    return pRemote && pRemote->WalksBySync();
}

// off the screen and out of the mirror, or behind something as the culling had it some frames ago
static bool IsUnseen(CPhysical* pPhysical)
{
    CVector vecCentre;
    float fRadius;
    pPhysical->GetBoundSphere(vecCentre, fRadius);
    fRadius += TICK_UNSEEN_MARGIN + (vecCentre - TheCamera.GetPosition()).Magnitude() * TICK_UNSEEN_MARGIN_SHARE;
    fRadius += pPhysical->m_vecMoveSpeed.Magnitude() * TIMER_STEPS_PER_SECOND * TICK_UNSEEN_AHEAD;
    if (TheCamera.m_bMirrorActive && TheCamera.IsSphereVisible(vecCentre, fRadius, &TheCamera.GetMirrorInverseMatrix()))
        return false;
    return !TheCamera.IsSphereVisible(vecCentre, fRadius, &TheCamera.GetInverseMatrix()) || CGpuScene::IsTestHidden(pPhysical);
}

static bool IsActor(CPhysical* pPhysical)
{
    return pPhysical->GetIsTypePed() && pNetGame && pNetGame->GetActorPool()->FindIDFromGtaPtr((CPed*)pPhysical) != INVALID_ACTOR_ID;
}

// bFar is whether it's far enough to go without collision
static float GetPeriod(CPhysical* pPhysical, bool& bFar)
{
    bFar = false;
    CPed* pPlayer = FindPlayerPed();
    if (!pNetGame || !pPlayer)
        return 0.0f;
    CPhysical* pOurs = pPlayer->m_nPedFlags.bInVehicle && pPlayer->m_pMyVehicle ? (CPhysical*)pPlayer->m_pMyVehicle : pPlayer;
    const CVector& pos = pPhysical->GetPosition();
    // through a scope it's as near as it looks
    const float fZoom = CMaths::Min(CDraw::GetFOV() / TICK_FOV, 1.0f);
    const float fDistance = CMaths::Min((pos - pOurs->GetPosition()).Magnitude(), (pos - TheCamera.GetPosition()).Magnitude() * fZoom);
    const float fSpeed = (pPhysical->m_vecMoveSpeed - pOurs->m_vecMoveSpeed).Magnitude() * TIMER_STEPS_PER_SECOND;
    const float fFullRange = TICK_FULL_RANGE + fSpeed * TICK_FULL_SECONDS;
    const float fTouchRange = TICK_TOUCH_RANGE + fSpeed * TICK_TOUCH_SECONDS;
    STick& tick = pPhysical->m_tick;
    const bool bTouches = (pos - pOurs->GetPosition()).Magnitude() < fTouchRange;
    const bool bCanWait = CanWait(pPhysical);
    if (s_hiddenPhysics.Get() || bTouches || !(bCanWait || IsActor(pPhysical)) || !IsUnseen(pPhysical))
        tick.fUnseen = 0.0f;
    else
        tick.fUnseen += s_fFrameStep;
    if (!bCanWait)
        return 0.0f;
    const bool bUnseen = tick.fUnseen > TICK_UNSEEN_TIME;
    if (s_tickRate.Get() == 0 && !bUnseen)
        return 0.0f;
    bFar = bUnseen || fDistance >= fFullRange;
    // long steps are too rough for what flies or floats
    if (fDistance < CMaths::Max(TICK_NEAR_RANGE, fFullRange) || (!bUnseen && pPhysical->GetIsTypeVehicle() && IsCraft((CVehicle*)pPhysical)))
        return s_fNearPeriod;
    return s_fFarPeriod;
}

static float* GetWheelRatios(CVehicle* pVehicle)
{
    return pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ? ((CBike*)pVehicle)->m_aWheelRatios : ((CAutomobile*)pVehicle)->m_aWheelRatios;
}

// it stands on the world, not on something that moves, and its sync has it there too
static bool CanBeLed(CVehicle* pVehicle)
{
    STick& tick = pVehicle->m_tick;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pVehicle->pDriver);
    CRemotePlayer::SDrivenPlace place;
    if (!pRemote || !pRemote->GetDrivenPlace(place))
        return false;
    // its sync has all of it, there's no ground
    if (IsCraft(pVehicle))
        return true;
    tick.vecOffset = pVehicle->GetPosition() - place.vecPos;
    if (tick.vecOffset.Magnitude2D() > TICK_MAX_OFFSET || fabsf(tick.vecOffset.z) > TICK_MAX_OFFSET_Z)
        return false;
    const float* pRatios = GetWheelRatios(pVehicle);
    int32 nOnGround = 0;
    for (int32 i = 0; i < 4; i++)
    {
        tick.aWheelRatios[i] = pRatios[i];
        nOnGround += pRatios[i] < 1.0f;
    }
    return nOnGround >= 3;
}

static void ChooseLed(CPhysical* pPhysical, bool bFar)
{
    STick& tick = pPhysical->m_tick;
    if (pPhysical->GetIsTypePed())
    {
        tick.fCollides = CMaths::Max(0.0f, tick.fCollides - tick.fTurnStep);
        tick.bLed = bFar && tick.fCollides == 0.0f;
        return;
    }
    if (!bFar || tick.fUnseen <= TICK_UNSEEN_TIME)
        tick.bLed = false;
    else if (!tick.bLed)
        tick.bLed = CanBeLed((CVehicle*)pPhysical);
}

// its own part of the period, 0 to 1
static float GetPhase(CPhysical* pPhysical)
{
    // a vehicle goes through the squares too fast
    if (pPhysical->GetIsTypeVehicle())
        return fmodf(CPools::GetVehiclePool().GetJustIndex((CVehicle*)pPhysical) * 0.618034f, 1.0f);
    const CVector& pos = pPhysical->GetPosition();
    const uint32 cell = (uint32)(int32)floorf(pos.x / TICK_CELL) * 73856093u ^ (uint32)(int32)floorf(pos.y / TICK_CELL) * 19349663u;
    return (float)((cell * 2654435769u) >> 16) / 65536.0f;
}

// how long ago its period began, by the clock and not by its own time, so they stay spread over the frames
static float GetPeriodTime(CPhysical* pPhysical)
{
    const float fPeriod = pPhysical->m_tick.fPeriod;
    return fmodf(s_fClock * s_fNearPeriod + GetPhase(pPhysical) * fPeriod, fPeriod);
}

// it was put where its matrix is now
static void Jump(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    SPlaces& places = GetPlaces(pPhysical);
    places.from = places.to = places.own = places.shown = GetPlace(pPhysical);
    tick.vecError = CVector(0.0f, 0.0f, 0.0f);
    tick.bSmooth = false;
}

// something else than its turns moved the shown place since: the server, a script
static void TakeChanges(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    SPlaces& places = GetPlaces(pPhysical);
    const SPlace now = GetPlace(pPhysical);
    const CVector vecMoved = now.vecPos - places.shown.vecPos;
    const bool bTurned = !IsSameRotation(now, places.shown);
    if (IsSame(now.vecPos, places.shown.vecPos) && !bTurned)
        return;
    if (vecMoved.MagnitudeSqr() > TICK_JUMP * TICK_JUMP)
    {
        Jump(pPhysical);
        // that's where it is now
        tick.fStep = 0.0f;
        return;
    }
    for (SPlace* pPlace : {&places.from, &places.to, &places.own, &places.shown})
    {
        pPlace->vecPos += vecMoved;
        if (bTurned)
            CopyRotation(*pPlace, now);
    }
}

// between what its last two turns left, one that rests goes on from the last
static void Show(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    SPlaces& places = GetPlaces(pPhysical);
    const float fShare = GetShare(tick);
    SPlace place = GetBetween(places.from, places.to, fShare);
    if (tick.bRests)
        place.vecPos += pPhysical->m_vecMoveSpeed * tick.fStep;
    if (tick.bSmooth)
    {
        // it goes on from where it was shown
        tick.vecError = places.shown.vecPos + pPhysical->m_vecMoveSpeed * s_fFrameStep - place.vecPos;
        const float fMost = TICK_JUMP + pPhysical->m_vecMoveSpeed.Magnitude() * s_fFarPeriod;
        if (tick.vecError.MagnitudeSqr() > fMost * fMost)
            tick.vecError = CVector(0.0f, 0.0f, 0.0f);
        tick.bSmooth = false;
    }
    tick.vecError *= CMaths::Pow(TICK_ERROR_LEFT, s_fFrameStep);
    if (tick.vecError.MagnitudeSqr() < TICK_MIN_ERROR * TICK_MIN_ERROR)
        tick.vecError = CVector(0.0f, 0.0f, 0.0f);
    place.vecPos += tick.vecError;
    Put(pPhysical, place);
    places.shown = place;
    if (pPhysical->GetIsTypeVehicle())
        ShowAngles((CVehicle*)pPhysical, fShare);
}

// its own place for its turn
static void Unshow(CPhysical* pPhysical)
{
    Put(pPhysical, GetPlaces(pPhysical).own);
    if (pPhysical->GetIsTypeVehicle())
        ShowAngles((CVehicle*)pPhysical, 1.0f);
}

static void Move(CPhysical* pPhysical, const CVector& pos)
{
    ASSERT(!IsOurs(pPhysical), "only its own physics moves our player");
    pPhysical->GetMatrix().GetTranslate() = pos;
    CWorld::UpdateMoved(pPhysical);
}

static void Turn(CPhysical* pPhysical, const CVector& vecTurn)
{
    CMatrix& mat = pPhysical->GetMatrix();
    mat.GetRight() += CrossProduct(vecTurn, mat.GetRight());
    mat.GetForward() += CrossProduct(vecTurn, mat.GetForward());
    mat.GetUp() += CrossProduct(vecTurn, mat.GetUp());
    mat.Reorthogonalise();
}

static bool StandsStill(CEntity* pEntity)
{
    return !pEntity->GetIsPhysical() || (pEntity->GetIsTypeObject() && pEntity->GetIsStatic());
}

// it walks, runs or stands on something that doesn't move. what jumps, falls, swims, climbs or is knocked down is its
// collision's
static bool IsOnItsFeet(CPed* pPed)
{
    const CTask* pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    const int32 type = pTask ? pTask->GetTaskType() : CTaskTypes::TASK_NONE;
    if (type != CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT && type != CTaskTypes::TASK_SIMPLE_NAMED_ANIM)
        return false;
    if (!pPed->GetIsStanding() || pPed->m_nPhysicalFlags.bIsInWater || pPed->m_nPedFlags.bIsInTheAir || pPed->m_nPedFlags.bKnockedOffBike ||
        pPed->m_nPedFlags.bHeadStuckInCollision)
        return false;
    return !pPed->m_pGroundPhysical || StandsStill(pPed->m_pGroundPhysical);
}

// its animations go round or have ended, and none of them comes or goes: nobody can tell when it's seen again whether they
// went on
static bool HasSettledAnims(CPed* pPed)
{
    for (CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->GetRwObject()); pAnim; pAnim = RpAnimBlendGetNextAssociation(pAnim))
    {
        if (pAnim->GetBlendDelta() != 0.0f || (pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && !pAnim->IsFlagSet(ABA_FLAG_ISLOOPED)))
            return false;
    }
    return true;
}

static bool IsStill(CPhysical* pPhysical)
{
    return pPhysical->m_vecMoveSpeed.x == 0.0f && pPhysical->m_vecMoveSpeed.y == 0.0f && pPhysical->m_vecMoveSpeed.z == 0.0f;
}

static bool HoldsFire(CPed* pPed)
{
    CRemotePlayer* pRemote = pPed ? CRemotePlayer::FindFromPed(pPed) : nullptr;
    return pRemote && pRemote->HoldsFire();
}

// a vehicle that goes by its sync alone, with nobody shooting from it
static bool CanVehicleRest(CVehicle* pVehicle)
{
    if (!pVehicle->m_tick.bLed || pVehicle->m_nHealth < TICK_BURNING_HEALTH || HoldsFire(pVehicle->pDriver))
        return false;
    for (CPed* pPassenger : pVehicle->pPassengers)
    {
        if (HoldsFire(pPassenger))
            return false;
    }
    return CanWait(pVehicle);
}

// nobody sees it and nothing has happened to it: what a player does is all in its packets then, on foot when it only
// walks, runs or stands, maybe in an animation that goes round. an actor stands
static bool CanRest(CPhysical* pPhysical)
{
    if (pPhysical->m_tick.fUnseen <= TICK_UNSEEN_TIME || pPhysical->m_tick.fCollides > 0.0f)
        return false;
    if (pPhysical->GetIsTypeVehicle())
        return CanVehicleRest((CVehicle*)pPhysical);
    CPed* pPed = (CPed*)pPhysical;
    CPedIntelligence* pIntelligence = pPed->GetPedIntelligence();
    if (pPed->m_pFire || pIntelligence->GetNumEventsInQueue() || pIntelligence->GetTaskSecondaryAttack())
        return false;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed);
    if (!pRemote)
    {
        // it turns to where the server wants it
        const bool bTurned = fabsf(CMaths::LimitRadianAngle(pPed->m_fDesiredHeading - pPed->m_fCurrentHeading)) < TICK_ACTOR_TURNED;
        return bTurned && IsActor(pPed) && pPed->GetIsStanding() && IsStill(pPed) && HasSettledAnims(pPed);
    }
    if (!pRemote->OnlyWalks() || !IsOnItsFeet(pPed))
        return false;
    return pIntelligence->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT || (IsStill(pPed) && HasSettledAnims(pPed));
}

// a packet with something new came, or none for so long that it has to stop
static bool IsRestOver(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    CPed* pPed = pPhysical->GetIsTypePed() ? (CPed*)pPhysical : nullptr;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed ? pPed : ((CVehicle*)pPhysical)->pDriver);
    if (!pRemote)
        return false;
    const bool bPacket = pRemote->GetPacketTime() != tick.nPacketTime;
    tick.nPacketTime = pRemote->GetPacketTime();
    return (bPacket || tick.fStep > TICK_REST_TIME) && (pRemote->HasNewPlace() || (pPed && !HasSettledAnims(pPed)));
}

void CWorldTick::BeginFrame()
{
    s_fFrameStep = s_fStep = CTimer::GetTimeStep();
    // with 0 it's for those out of sight
    const int32 rate = s_tickRate.Get() == 0 ? TICK_DEFAULT_RATE : CMaths::Max(s_tickRate.Get(), TICK_LEAST_RATE);
    s_fNearPeriod = TIMER_STEPS_PER_SECOND / rate;
    // a turn has no more time than a frame can
    s_fFarPeriod = s_fNearPeriod * 2.0f <= TICK_MAX_STEP ? s_fNearPeriod * 2.0f : s_fNearPeriod;
    s_fClock = fmodf(s_fClock + s_fFrameStep / s_fNearPeriod, 2.0f);
}

// what our player is, stands on or gets in: every frame from now on, whatever it was till then
static bool IsUnderOurs(const CEntity* pEntity)
{
    const CPed* pPlayer = FindPlayerPed();
    return pPlayer && (pEntity == pPlayer || pEntity == pPlayer->m_pMyVehicle || pEntity == pPlayer->m_pGroundPhysical);
}

static void TakeOurs(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    SPlaces& places = GetPlaces(pPhysical);
    ASSERT(pPhysical != FindPlayerPed() || (!tick.bShown && !tick.bWaits && !tick.bLed && tick.fTurnStep == 0.0f), "our player has no turns");
    if (tick.bShown)
    {
        TakeChanges(pPhysical);
        SetMatrix(pPhysical, places.own);
        CWorld::UpdateMoved(pPhysical);
        if (pPhysical->GetIsTypeVehicle())
            ShowAngles((CVehicle*)pPhysical, 1.0f);
    }
    CWorldTick::Forget(pPhysical);
}

void CWorldTick::Begin(CEntity* pEntity)
{
    if (!pEntity->GetIsTypePed() && !pEntity->GetIsTypeVehicle())
        return;
    CPhysical* pPhysical = (CPhysical*)pEntity;
    STick& tick = pPhysical->m_tick;
    if (IsUnderOurs(pPhysical))
    {
        TakeOurs(pPhysical);
        return;
    }
    if (tick.nBegunFrame == CTimer::m_FrameCounter)
        return;
    tick.nBegunFrame = CTimer::m_FrameCounter;
    CVehicle* pRidden = GetRidden(pPhysical);
    if (pRidden)
        Begin(pRidden);
    bool bFar = false;
    const float fPeriodBefore = tick.fPeriod;
    tick.fPeriod = pRidden ? pRidden->m_tick.fPeriod : GetPeriod(pPhysical, bFar);
    // it has its turns with a vehicle that rests
    if (pRidden && pRidden->m_tick.bRests && tick.fPeriod == 0.0f)
        tick.fPeriod = s_fNearPeriod;
    // every frame, with nothing left of its turns
    if (tick.fPeriod == 0.0f && !tick.bShown && !tick.bWaits && !tick.bHadTurn && !bFar && !tick.bLed && !tick.bRests && tick.fUnseen <= TICK_UNSEEN_TIME)
        return;

    if (pRidden)
        tick.bShown = false;
    tick.bNew = pRidden ? !tick.bHadTurn : !tick.bShown;
    if (tick.bNew)
    {
        tick.fStep = 0.0f;
        Jump(pPhysical);
    }
    else if (!pRidden)
    {
        TakeChanges(pPhysical);
        if (tick.fPeriod != fPeriodBefore)
            tick.bSmooth = true;
        Stretch(tick, GetPlaces(pPhysical));
    }

    tick.fStep += s_fFrameStep;
    tick.nMs += CTimer::GetTimeElapsedInMilliseconds();
    tick.nTicks30 += CTimer::GetTicks30();

    // what of the time is left for the next turn. the first one is a frame's, at once
    float fLeft = 0.0f;
    bool bTurn = true;
    if (pRidden)
    {
        bTurn = tick.bNew || !pRidden->m_tick.bWaits;
        fLeft = tick.bNew ? 0.0f : pRidden->m_tick.fStep;
    }
    else if (tick.fPeriod > 0.0f && !tick.bNew)
    {
        fLeft = GetPeriodTime(pPhysical);
        bTurn = tick.fStep - fLeft > tick.fPeriod * TICK_LEAST_TURN;
    }
    // it starts to rest after a turn, and has one at once when it's over: that brings it to where it is by now
    const bool bRested = tick.bRests;
    const bool bRests = !pRidden && CanRest(pPhysical);
    if (bRests && bRested)
        bTurn = IsRestOver(pPhysical);
    else if (bRested)
        bTurn = true;
    if (bRests || bRested)
        fLeft = 0.0f;
    tick.bWakes = bRested && !bRests;
    tick.bRests = bRests || tick.bWakes;
    // it came on the screen with the few bones of a pose made off it
    CPed* pPed = pPhysical->GetIsTypePed() ? (CPed*)pPhysical : nullptr;
    if (!bTurn && pPed && !pPed->m_nFlags.bOffscreen && HasOffscreenPose(pPed))
    {
        bTurn = true;
        fLeft = 0.0f;
    }
    if (fLeft >= tick.fStep)
        fLeft = 0.0f;

    tick.bWaits = !bTurn;
    if (tick.bWaits)
    {
        tick.fTurnStep = 0.0f;
        tick.nFramesWaited++;
        tick.nFramesSkipped++;
        // one in a vehicle is put in its seat after the collision passes
        if (!pRidden)
            Show(pPhysical);
        // the others' collisions don't wait for it
        pPhysical->SetIsInSafePosition(true);
        if (pPed)
            ShowPose(pPed, GetShare(tick));
        return;
    }

    tick.fTurnStep = CMaths::Min(tick.fStep - fLeft, TICK_MAX_STEP);
    if (tick.bRests || (pRidden && pRidden->m_tick.bRests))
    {
        // it may have been minutes
        tick.nMs = MIN(tick.nMs, TICK_REST_MS);
        tick.nTicks30 = MIN(tick.nTicks30, TICK_REST_MS * 30 / 1000);
    }
    if (tick.bShown)
        Unshow(pPhysical);
    if (!pRidden)
        ChooseLed(pPhysical, bFar || (tick.bRests && CanWait(pPhysical)));
    tick.fStep = fLeft;
}

static void EndTurn(CPhysical* pPhysical)
{
    STick& tick = pPhysical->m_tick;
    SPlaces& places = GetPlaces(pPhysical);
    CPed* pPed = pPhysical->GetIsTypePed() ? (CPed*)pPhysical : nullptr;
    const float fTurnStep = tick.fTurnStep;
    const float fSpeed = pPhysical->m_vecMoveSpeed.Magnitude();
    const SPlace now = GetPlace(pPhysical);
    // its place is another's now
    const bool bOthers = !pPhysical->GetUsesCollision() || pPhysical->m_pAttachToEntity || (pPed && pPed->m_nPedFlags.bInVehicle);
    const bool bWaits = tick.fPeriod > 0.0f || (tick.bRests && !tick.bWakes);
    const bool bNew = tick.bNew || tick.bWakes;
    const float fMost = TICK_JUMP + fSpeed * fTurnStep * 2.0f;
    const bool bJumped = !bNew && !tick.bRests && (now.vecPos - places.to.vecPos).MagnitudeSqr() > fMost * fMost;

    places.from = bNew || bJumped ? now : places.to;
    places.to = places.own = now;
    tick.fLastStep = fTurnStep;
    if (bNew)
    {
        // as if it had come here at this speed
        places.from.vecPos -= pPhysical->m_vecMoveSpeed * tick.fPeriod;
        tick.fLastStep = tick.fPeriod;
        tick.bSmooth = bWaits || tick.bWakes;
    }
    Stretch(tick, places);
    if (bJumped)
    {
        tick.vecError = CVector(0.0f, 0.0f, 0.0f);
        tick.bSmooth = false;
    }
    tick.fTurnStep = 0.0f;
    tick.nMs = tick.nTicks30 = tick.nFramesWaited = 0;
    if (tick.bWakes)
        tick.bRests = tick.bWakes = false;
    tick.bNew = false;
    tick.bHadTurn = tick.fPeriod > 0.0f;

    if (!pPed)
        SaveAngles((CVehicle*)pPhysical, bNew || bJumped);
    if (pPed && bWaits)
    {
        SavePose(pPed, bNew);
        ShowPose(pPed, GetShare(tick));
    }
    tick.bShown = false;
    if (bOthers)
    {
        tick.vecError = CVector(0.0f, 0.0f, 0.0f);
        return;
    }
    Show(pPhysical);
    tick.bShown = bWaits || !IsSame(tick.vecError, CVector(0.0f, 0.0f, 0.0f));
}

void CWorldTick::End()
{
    CPtrNode* pNode = CWorld::ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        // no time is one that's processed every frame
        if (!pEntity->GetIsPhysical() || ((CPhysical*)pEntity)->m_tick.fTurnStep == 0.0f)
            continue;
        // it's our player's since this frame, and it's where its turn left it
        if (IsUnderOurs(pEntity))
            Forget((CPhysical*)pEntity);
        else
            EndTurn((CPhysical*)pEntity);
    }
    ASSERT(CTimer::GetTimeStep() == s_fFrameStep, "a turn's time step is left");
}

// the wheels stay on the ground they were on, or the engine would race and the tyres squeal
static void LeadWheels(CVehicle* pVehicle)
{
    const bool bBike = pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE;
    const CCollisionData* pColData = pVehicle->GetColModel().GetCollisionData();
    float* pRatios = GetWheelRatios(pVehicle);
    CColPoint* pPoints = bBike ? ((CBike*)pVehicle)->m_aWheelColPoints : ((CAutomobile*)pVehicle)->m_aWheelColPoints;
    for (int32 i = 0; i < 4; i++)
    {
        pRatios[i] = pVehicle->m_tick.aWheelRatios[i];
        if (!pColData || pColData->m_useDisksNotLines || i >= pColData->m_nNoOfLines)
            continue;
        const CColLine& line = pColData->m_pLineArray[i];
        pPoints[i].GetPosition() = pVehicle->TransformIntoWorldSpace(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * pRatios[i]);
        pPoints[i].GetNormal() = pVehicle->GetUp();
    }
    pVehicle->m_nVehicleFlags.bVehicleColProcessed = true;
}

// each packet puts it a little elsewhere than it was going, the difference goes over some turns
static bool LeadVehicle(CVehicle* pVehicle)
{
    STick& tick = pVehicle->m_tick;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pVehicle->pDriver);
    CRemotePlayer::SDrivenPlace place;
    // its control may have got the driver out or killed it
    if (!pRemote || !pRemote->GetDrivenPlace(place) || !CanWait(pVehicle))
        return false;
    const CVector vecBefore = pVehicle->GetPosition();
    const float fStep = CWorldTick::GetStep(pVehicle);
    const CVector vecTurn(0.0f, 0.0f, place.fTurnSpeed);
    pVehicle->SetTurnSpeed(vecTurn.x, vecTurn.y, vecTurn.z);
    pVehicle->SetMoveSpeed(place.vecSpeed);
    pVehicle->SetIsStuck(false);
    pVehicle->SetIsInSafePosition(true);
    if (IsCraft(pVehicle))
    {
        CMatrix& mat = pVehicle->GetMatrix();
        mat.GetRight() = place.mat.GetRight();
        mat.GetForward() = place.mat.GetForward();
        mat.GetUp() = place.mat.GetUp();
        Move(pVehicle, place.vecPos);
        pVehicle->m_fTrueDistanceTravelled = (pVehicle->GetPosition() - vecBefore).Magnitude();
        return true;
    }
    Turn(pVehicle, vecTurn * fStep);

    CVector vecOffset = pVehicle->GetPosition() + place.vecSpeed * fStep - place.vecPos;
    vecOffset *= vecOffset.Magnitude2D() > TICK_VEHICLE_JUMP ? 0.0f : CMaths::Pow(TICK_VEHICLE_ERROR_LEFT, fStep);
    if (tick.bRests)
        vecOffset = CVector(0.0f, 0.0f, 0.0f);
    // not in height: that was the ground's
    vecOffset.z = tick.vecOffset.z;
    tick.vecOffset = vecOffset;
    Move(pVehicle, place.vecPos + vecOffset);
    pVehicle->m_fTrueDistanceTravelled = (pVehicle->GetPosition() - vecBefore).Magnitude();
    LeadWheels(pVehicle);
    return true;
}

bool CWorldTick::IsLed(CEntity* pEntity)
{
    return pEntity->GetIsPhysical() && ((CPhysical*)pEntity)->m_tick.bLed;
}

// what its leg line does in CPed::ProcessEntityCollision. false when there's nothing to stand on or it's too high to step on
static bool PutOnGround(CPed* pPed, CVector& pos, CEntity*& pGround, float fStep)
{
    CColPoint point;
    pGround = nullptr;
    if (!CWorld::ProcessVerticalLine(pos, pos.z - 1.0f - 0.15f * fStep, point, pGround, true, true, false, true, false, false, nullptr))
        return false;
    const float z = point.GetPosition().z + 1.0f;
    const uint8 surface = point.GetSurfaceTypeB();
    if (z > pos.z + TICK_MAX_STEP_UP || !StandsStill(pGround) || g_surfaceInfos.IsSteepSlope(surface))
        return false;
    pos.z = z;
    pPed->m_LastMaterialToHaveBeenStandingOn = surface;
    pPed->m_vecGroundNormal = point.GetNormal();
    const float fChange = 0.1f * fStep;
    pPed->m_lightingFromCollision = fChange * CColTriangle::CalculateLighting(point.GetLightingB(), 0.5f) + (1.0f - fChange) * pPed->m_lightingFromCollision;
    return true;
}

// what a led ped's way came to, for the main thread to do
struct SWalk
{
    CPed* pPed;
    CVector pos;
    CEntity* pGround;
    // or its collision has to say where it goes
    bool bWalks;
};

// writes only what's the ped's own and nobody else looks at meanwhile, so it may be a job
static bool Walk(SWalk& walk, uint32 nNow)
{
    CPed* pPed = walk.pPed;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed);
    CVector vecSynced, vecSpeed;
    if (!pRemote || !pRemote->GetWalkedPlace(nNow, vecSynced, vecSpeed) || !CanWait(pPed) || !IsOnItsFeet(pPed) || fabsf(vecSpeed.z) > TICK_MAX_WALK_SPEED_Z)
        return false;

    // it goes on from where it is, a packet that has it elsewhere only bends its way there
    const float fStep = CWorldTick::GetStep(pPed);
    const CVector vecBefore = pPed->GetPosition();
    CVector vecOffset = vecBefore + vecSpeed * fStep - vecSynced;
    if ((vecOffset.Magnitude2D() > TICK_MAX_OFFSET && !pPed->m_tick.bRests) || fabsf(vecOffset.z) > TICK_MAX_OFFSET_Z)
        return false;
    // nobody sees one that rests get there
    vecOffset *= pPed->m_tick.bRests ? 0.0f : CMaths::Pow(TICK_WALK_ERROR_LEFT, fStep);
    CVector& pos = walk.pos;
    pos = CVector(vecSynced.x + vecOffset.x, vecSynced.y + vecOffset.y, vecBefore.z);

    CVector vecWay = pos - vecBefore;
    const float fWay = vecWay.Magnitude();
    if (fWay > 0.001f && !CWorld::GetIsLineOfSightClear(vecBefore, pos + vecWay * (TICK_PED_RADIUS / fWay), true, true, false, true, false, false, false))
        return false;
    if (!PutOnGround(pPed, pos, walk.pGround, fStep))
        return false;

    vecSpeed.z = 0.0f;
    pPed->SetMoveSpeed(vecSpeed);
    pPed->SetTurnSpeed(0.0f, 0.0f, 0.0f);
    pPed->m_fTrueDistanceTravelled = (pos - vecBefore).Magnitude();
    pPed->SetIsStuck(false);
    pPed->SetIsInSafePosition(true);
    pPed->SetIsStanding(true);
    pPed->SetWasStanding(true);
    pPed->m_pGroundPhysical = nullptr;
    return true;
}

static void EndWalk(const SWalk& walk)
{
    CPed* pPed = walk.pPed;
    if (!walk.bWalks)
    {
        pPed->m_tick.bLed = false;
        pPed->m_tick.fCollides = TICK_COLLIDES_TIME;
        return;
    }
    if (pPed->m_pEntityStandingOn != walk.pGround)
    {
        pPed->m_pEntityStandingOn = walk.pGround;
        REGISTER_REFERENCE(pPed->m_pEntityStandingOn, &pPed->m_pEntityStandingOn);
    }
    Move(pPed, walk.pos);
}

// first all the peds find their ways, in a world where nothing moves, then it's done in the moving list's order
void CWorldTick::Lead()
{
    ZoneScopedN("CWorldTick::Lead");
    static std::vector<SWalk> s_aWalks;
    static std::vector<CVehicle*> s_aVehicles;
    s_aWalks.clear();
    s_aVehicles.clear();
    for (CPtrNode* pNode = CWorld::ms_listMovingEntityPtrs.GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        if (!IsLed(pEntity) || Waits(pEntity))
            continue;
        if (pEntity->GetIsTypePed())
            s_aWalks.push_back({(CPed*)pEntity, CVector(0.0f, 0.0f, 0.0f), nullptr, false});
        else
            s_aVehicles.push_back((CVehicle*)pEntity);
    }

    // the same time for all, whenever each one's turn is
    const uint32 nNow = TickCount();
    for (SWalk& walk : s_aWalks)
        walk.bWalks = Walk(walk, nNow);

    for (const SWalk& walk : s_aWalks)
        EndWalk(walk);
    for (CVehicle* pVehicle : s_aVehicles)
    {
        if (!LeadVehicle(pVehicle))
            pVehicle->m_tick.bLed = false;
    }
}

bool CWorldTick::Waits(CEntity* pEntity)
{
    return pEntity->GetIsPhysical() && ((CPhysical*)pEntity)->m_tick.bWaits;
}

void CWorldTick::Forget(CPhysical* pPhysical)
{
    const uint32 nFramesSkipped = pPhysical->m_tick.nFramesSkipped;
    pPhysical->m_tick = STick();
    pPhysical->m_tick.nFramesSkipped = nFramesSkipped;
}

float CWorldTick::GetStep(const CPhysical* pPhysical)
{
    return pPhysical->m_tick.fTurnStep > 0.0f ? pPhysical->m_tick.fTurnStep : s_fFrameStep;
}

float CWorldTick::GetStepShare(const CPhysical* pPhysical)
{
    return GetStep(pPhysical) / s_fStep;
}

float CWorldTick::GetLateMs(const CPhysical* pPhysical)
{
    // one that rests is brought to the packet's time by its turn. the others go a period ahead, what's shown is that much
    // behind them
    const STick& tick = pPhysical->m_tick;
    return tick.bRests ? 0.0f : (tick.fStep - tick.fPeriod) * 1000.0f / TIMER_STEPS_PER_SECOND;
}

CWorldTickPlace::CWorldTickPlace(CPhysical* pPhysical) : m_pPhysical(pPhysical && pPhysical->m_tick.bShown && !IsUnderOurs(pPhysical) ? pPhysical : nullptr)
{
    if (!m_pPhysical)
        return;
    TakeChanges(m_pPhysical);
    SetMatrix(m_pPhysical, GetPlaces(m_pPhysical).own);
}

CWorldTickPlace::~CWorldTickPlace()
{
    // it may have been taken out of the world
    if (!m_pPhysical || !m_pPhysical->m_tick.bShown)
        return;
    STick& tick = m_pPhysical->m_tick;
    SPlaces& places = GetPlaces(m_pPhysical);
    const SPlace now = GetPlace(m_pPhysical);
    if ((now.vecPos - places.own.vecPos).MagnitudeSqr() > TICK_JUMP * TICK_JUMP)
    {
        CWorld::UpdateMoved(m_pPhysical);
        Jump(m_pPhysical);
        tick.fStep = 0.0f;
        return;
    }
    places.own = now;
    SetMatrix(m_pPhysical, places.shown);
}

CWorldTickTime::CWorldTickTime(CEntity* pEntity) : m_bSet(false)
{
    if (!pEntity->GetIsPhysical())
        return;
    const CPhysical* pPhysical = (CPhysical*)pEntity;
    const float fStep = CWorldTick::GetStep(pPhysical);
    ASSERT(!IsOurs(pPhysical) || (fStep == s_fFrameStep && CTimer::GetTimeStep() == s_fFrameStep), "our player goes by the frame's time step");
    if (fStep == s_fFrameStep)
        return;
    m_bSet = true;
    m_fStep = CTimer::ms_fTimeStep;
    m_nMs = CTimer::ms_nTimeStepMs;
    m_nTicks30 = CTimer::ms_nTicks30;
    m_nPrevious = CTimer::m_snPreviousTimeInMilliseconds;
    s_fStep = fStep;
    CTimer::SetTimeStep(fStep);
    CTimer::ms_nTimeStepMs = pPhysical->m_tick.nMs;
    CTimer::ms_nTicks30 = pPhysical->m_tick.nTicks30;
    CTimer::m_snPreviousTimeInMilliseconds = CTimer::m_snTimeInMilliseconds - pPhysical->m_tick.nMs;
}

CWorldTickTime::~CWorldTickTime()
{
    if (!m_bSet)
        return;
    s_fStep = s_fFrameStep;
    CTimer::ms_fTimeStep = m_fStep;
    CTimer::ms_nTimeStepMs = m_nMs;
    CTimer::ms_nTicks30 = m_nTicks30;
    CTimer::m_snPreviousTimeInMilliseconds = m_nPrevious;
}
