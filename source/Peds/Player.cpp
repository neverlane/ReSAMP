#include "Player.h"

#include "../App/Skeleton.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/MenuSystem.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/LocalPlayer.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/Renderer.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/ProjectileInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Clock.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "Clothes/Clothes.h"
#include "Events/Events.h"
#include "Input/Pad.h"
#include "PedGeometryAnalyser.h"
#include "PedIntelligence.h"
#include "PlayerPed.h"
#include "Stats.h"
#include "Tasks/TaskCar.h"
#include "Tasks/TaskCarUtils.h"
#include "Tasks/TaskJumpFall.h"
#include "Tasks/TaskPlayer.h"
#include "Tasks/TaskSecondary.h"
#include "Tasks/TaskTypes.h"
#include "Wanted.h"

#include <tracy/Tracy.hpp>

#include <string.h>

static CVector NullVec(0.0f, 0.0f, 0.0f);

// how high above the ground a flying vehicle must be for the player to need a parachute
static const float PLAYER_GET_PARACHUTE_HEIGHT = 50.0f;

CPlayerInfo::CPlayerInfo()
{
    m_bParachuteReferenced = false;
    m_nRequireParachuteTimer = 0;
}

void CPlayerInfo::Clear()
{
    pPed = NULL;

    Score = DisplayScore = 0;
    PlayerState = PLAYERSTATE_PLAYING;

    m_bTryingToExitCar = false;
    vehicle_time_counter = CTimer::GetTimeInMilliseconds();

    LastTimeEnergyLost = 0;
    LastTimeArmourLost = 0;
    LastTimeBigGunFired = 0;
    TimesUpsideDownInARow = 0;
    nCarTwoWheelCounter = 0;
    fCarTwoWheelDist = 0.0f;
    nCarLess3WheelCounter = 0;
    nBikeRearWheelCounter = 0;
    fBikeRearWheelDist = 0.0f;
    nBikeFrontWheelCounter = 0;
    fBikeFrontWheelDist = 0.0f;
    nTempBufferCounter = 0;
    nBestCarTwoWheelsTimeMs = 0;
    fBestCarTwoWheelsDistM = 0.0f;
    nBestBikeWheelieTimeMs = 0;
    fBestBikeWheelieDistM = 0.0f;
    nBestBikeStoppieTimeMs = 0;
    fBestBikeStoppieDistM = 0.0f;

    DoesNotGetTired = false;
    FastReload = false;
    FireProof = false;
    MaxHealth = MaxArmour = 100;
    bCanDoDriveBy = true;

    m_nRequireParachuteTimer = 0;
    if (m_bParachuteReferenced)
        StreamParachuteWeapon(false);
}

// checks for a door to get in by here, before working out the distance
void CPlayerInfo::SetLastTargetVehicle(CVehicle* pTargetVehicle)
{
    if (pLastTargetVehicle)
        CLEAN_UP_REFERENCE(pLastTargetVehicle, (CEntity**)&pLastTargetVehicle);
    pLastTargetVehicle = pTargetVehicle;
    if (pTargetVehicle)
        REGISTER_REFERENCE(pTargetVehicle, (CEntity**)&pLastTargetVehicle);
}

// no GetNearestCarDoor check here: FindClosestCarSectorList has made it
void CPlayerInfo::EvaluateCarPosition(CEntity* pEntity, CPed* pPed, float Distance, float* pCloseness, CVehicle** ppClosestVehicle)
{
    float PedOrientation, CarOrientation, AngleDiff, Closeness;

    PedOrientation = CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    CarOrientation = CGeneral::GetATanOfXY(pEntity->GetPosition().x - pPed->GetPosition().x, pEntity->GetPosition().y - pPed->GetPosition().y);
    AngleDiff = PedOrientation - CarOrientation;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    AngleDiff = ABS(AngleDiff);

    Closeness = (10.0f - Distance) * (1.0f - AngleDiff / TWOPI);

    if (Closeness >= *pCloseness)
    {
        *pCloseness = Closeness;
        *ppClosestVehicle = (CVehicle*)pEntity;
    }
}

void CPlayerInfo::FindClosestCarSectorList(CPtrList& list, CPed* pPed, float MinX, float MinY, float MaxX, float MaxY, float* pCloseness, CVehicle** ppClosestVehicle)
{
    float Distance;
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() && pEntity->GetIsTypeVehicle())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetStatus() != STATUS_WRECKED && pEntity->GetStatus() != STATUS_TRAIN_MOVING)
            {
                if (pEntity->GetMatrix().GetUp().z > 0.3f || (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                {
                    CVector vecBoundCentre = pEntity->GetBoundCentre();

                    vecBoundCentre = pEntity->GetPosition();
                    vecBoundCentre.z = vecBoundCentre.z - ((CVehicle*)pEntity)->GetHeightAboveRoad() + 1.0f;

                    CVector vDiff;
                    vDiff.FromSubtract(pPed->GetPosition(), vecBoundCentre);

                    float fHeightDiff = DotProduct(vDiff, CVector(0.0f, 0.0f, 1.0f));

                    bool bIgnoreHeightCheck = false;
                    if (pEntity->GetModelIndex() == MODEL_AT400)
                    {
                        int iDoor = 0;
                        CVector vDoorPos;
                        if (CCarEnterExit::GetNearestCarDoor(*pPed, *(CVehicle*)pEntity, vDoorPos, iDoor))
                        {
                            fHeightDiff = CMaths::Abs(pPed->GetPosition().z - vDoorPos.z);
                            if (fHeightDiff < 1.0f)
                                bIgnoreHeightCheck = true;
                        }
                    }

                    if (bIgnoreHeightCheck || CMaths::Abs(fHeightDiff) < 2.0f ||
                        (((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && vecBoundCentre.z < pPed->GetPosition().z &&
                         vecBoundCentre.z > pPed->GetPosition().z - 4.0f) ||
                        (((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && pPed->m_pEntityStandingOn == pEntity))
                    {
                        if (((CVehicle*)pEntity)->m_nVehicleFlags.bConsideredByPlayer)
                        {
                            int iDoor = 0;
                            CVector vDoorPos;
                            if (CCarEnterExit::GetNearestCarDoor(*pPed, *(CVehicle*)pEntity, vDoorPos, iDoor))
                            {
                                CVector vDiff;
                                vDiff.FromSubtract(pPed->GetPosition(), pEntity->GetPosition());
                                vDiff.z = 0.0f;
                                Distance = vDiff.Magnitude();

                                if (Distance > 10.0f && CPedGeometryAnalyser::LiesInsideBoundingBox(*pPed, pPed->GetPosition(), *pEntity))
                                    Distance = 10.0f;

                                if (Distance <= 10.0f)
                                {
                                    EvaluateCarPosition(pEntity, pPed, Distance, pCloseness, ppClosestVehicle);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

CVector CPlayerInfo::GetSpeed()
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return pPed->m_pMyVehicle->GetMoveSpeed();
    return pPed->GetMoveSpeed();
}

CVector CPlayerInfo::GetPos()
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return pPed->m_pMyVehicle->GetPosition();
    return pPed->GetPosition();
}

CVector FindPlayerCoors(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (!CWorld::Players[Player].pPed)
        return CVector(0.0f, 0.0f, 0.0f);

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle->GetPosition();
    return CWorld::Players[Player].pPed->GetPosition();
}

const CVector& FindPlayerSpeed(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle->GetMoveSpeed();
    return CWorld::Players[Player].pPed->GetMoveSpeed();
}

CVehicle* FindPlayerVehicle(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CWorld::Players[Player].pPed)
    {
        if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle)
        {
            return CWorld::Players[Player].pPed->m_pMyVehicle;
        }
    }
    return NULL;
}

CEntity* FindPlayerEntity(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle;
    return CWorld::Players[Player].pPed;
}

CTrain* FindPlayerTrain(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (FindPlayerVehicle(Player) && FindPlayerVehicle(Player)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return (CTrain*)FindPlayerVehicle(Player);
    return NULL;
}

CPlayerPed* FindPlayerPed(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;
    return CWorld::Players[Player].pPed;
}

CWanted* FindPlayerWanted(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;
    return CWorld::Players[Player].PlayerPedData.m_Wanted;
}

const CVector& FindPlayerCentreOfWorld(int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (FindPlayerVehicle())
        return FindPlayerVehicle()->GetPosition();
    return CWorld::Players[Player].pPed->GetPosition();
}

const CVector& FindPlayerCentreOfWorld_NoSniperShift(int32 Player)
{
    if (FindPlayerVehicle(Player))
        return FindPlayerVehicle(Player)->GetPosition();
    if (CWorld::Players[Player].pPed)
        return CWorld::Players[Player].pPed->GetPosition();
    return NullVec;
}

CVector FindPlayerCentreOfWorldForMap(int32 Player)
{
    CVector playerPosn = FindPlayerCentreOfWorld(Player);
    CEntryExitManager::GetPositionRelativeToOutsideWorld(playerPosn);
    return playerPosn;
}

float FindPlayerHeading(int32 Player)
{
    if (FindPlayerVehicle(Player))
        return FindPlayerVehicle(Player)->GetHeading();
    return CWorld::Players[Player].pPed->GetHeading();
}

float FindPlayerHeight()
{
    return CWorld::Players[CWorld::PlayerInFocus].pPed->GetPosition().z;
}

bool CPlayerInfo::IsRestartingAfterDeath()
{
    return PlayerState == PLAYERSTATE_HASDIED;
}

// turns replays off while the player is safe
void CPlayerInfo::MakePlayerSafe(bool bSafeState, float ExtinguishRange)
{
    CPad* pPad = pPed->GetPadFromPlayer();

    if (bSafeState)
    {
        // sa-mp: no police to call off, remote cop cars keep their synced speed
        pPad->DisableControlsScript();

        pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
        pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
        pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;
        pPed->SetPlayerCanBeDamaged(false);

        pPed->ClearAdrenaline();
        if (PlayerPedData.m_fSprintEnergy < 0.0f)
            PlayerPedData.m_fSprintEnergy = 0.0f;

        pPed->GetPedIntelligence()->ClearTasks(true, false);

        gFireManager.ExtinguishPoint(GetPos(), ExtinguishRange);
        CExplosion::RemoveAllExplosionsInArea(GetPos(), 4000.0f);
        CProjectileInfo::RemoveAllProjectiles();
        CWorld::SetAllCarsCanBeDamaged(false);
        CWorld::ExtinguishAllCarFiresInArea(GetPos(), ExtinguishRange);
        pPed->ClearWeaponTarget();
    }
    else
    {
        pPad->EnableControlsScript();

        pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
        pPed->m_nPhysicalFlags.bNotDamagedByBullets = false;
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = false;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = false;
        pPed->m_nPhysicalFlags.bNotDamagedByCollisions = false;
        pPed->m_nPhysicalFlags.bNotDamagedByMelee = false;
        pPed->SetPlayerCanBeDamaged(true);

        CWorld::SetAllCarsCanBeDamaged(true);
    }
}

void CPlayerInfo::StreamParachuteWeapon(bool bAllowParachute)
{
    if (bAllowParachute)
    {
        if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle &&
            (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI))
        {
            if (m_nRequireParachuteTimer > CTimer::GetTimeElapsedInMilliseconds())
                m_nRequireParachuteTimer -= CTimer::GetTimeElapsedInMilliseconds();
            else if (pPed->m_pMyVehicle->GetPosition().z - TheCamera.CalculateGroundHeight(0) > PLAYER_GET_PARACHUTE_HEIGHT)
                m_nRequireParachuteTimer = 5000;
            else
                m_nRequireParachuteTimer = 0;
        }

        if (m_nRequireParachuteTimer > 0)
        {
            CStreaming::RequestModel(MODEL_GUN_PARA, STRFLAG_MISSION_REQUIRED);
            m_bParachuteReferenced = true;
            return;
        }
    }

    if (m_bParachuteReferenced)
    {
        CStreaming::SetModelIsDeletable(MODEL_GUN_PARA);
        m_bParachuteReferenced = false;
        m_nRequireParachuteTimer = 0;
    }
}

void CPlayerInfo::GivePlayerParachute()
{
    if (m_nRequireParachuteTimer > 0 && CStreaming::HasModelLoaded(MODEL_GUN_PARA))
    {
        pPed->GiveWeapon(WEAPONTYPE_PARACHUTE, 1, true);
        pPed->m_eStoredWeapon = WEAPONTYPE_PARACHUTE;
    }
}

CPlayerPedData::CPlayerPedData()
{
    m_Wanted = NULL;
    m_pClothes = NULL;
    m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    SetInitialState();
    m_FireHSMissilePressedTime = 0;
    m_LastHSMissileTarget = NULL;
    m_LastHSMissileLOSTime = 0;
    m_bLastHSMissileLOS = true;
}

CPlayerPedData::~CPlayerPedData()
{
    if (m_Wanted)
    {
        delete m_Wanted;
        m_Wanted = NULL;
    }
    if (m_pClothes)
    {
        delete m_pClothes;
        m_pClothes = NULL;
    }
}

void CPlayerPedData::SetInitialState()
{
    m_vecFightMovement = CVector2D(0.0f, 0.0f);
    m_moveBlendRatio = 0.0f;
    m_nChosenWeapon = 0;
    m_nStandStillTimer = 0;
    m_bStoppedMoving = false;
    m_bAdrenaline = false;
    m_nCarDangerCounter = 0;
    m_bHaveTargetSelected = false;
    m_nHitAnimDelayTimer = 0;
    m_fAttackButtonCounter = 0.0f;
    m_bFreeAiming = false;
    m_AdrenalineEndTime = 0;
    m_nDrunkenness = 0;
    m_bFadeDrunkenness = false;
    m_fFPSMoveHeading = 0.0f;
    m_fLookPitch = 0.0f;
    m_fGunSpinSpeed = 0.0f;
    m_LastTimeFiring = 0;
    m_nTargetBone = 0;
    m_vecTargetBoneOffset = CVector(0.0f, 0.0f, 0.0f);
    m_bPlayerSprintDisabled = false;
    m_bDontAllowWeaponChange = false;
    m_bInVehicleDontAllowWeaponChange = false;
    m_bForceInteriorLighting = false;
    bCanBeDamaged = true;
    m_bRenderWeapon = true;
    m_wetness = 0;
    m_fSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
    m_fSprintControlCounter = 0.0f;
    m_fBreath = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
    m_bRequireHandleBreath = false;
    m_FireHSMissilePressedTime = 0;
    m_LastHSMissileTarget = NULL;
    m_LastHSMissileLOSTime = 0;
    m_bLastHSMissileLOS = true;
    m_fDrownDamageCarry = 0.0f;
}

void CPlayerPedData::AllocateData()
{
    if (!m_Wanted)
        m_Wanted = new CWanted();
    m_Wanted->Initialise();

    if (!m_pClothes)
        m_pClothes = new CPedClothesDesc;
    m_pClothes->Initialise();
}

void CPlayerPedData::DeAllocateData()
{
    if (m_Wanted)
        delete m_Wanted;
    m_Wanted = NULL;
    if (m_pClothes)
        delete m_pClothes;
    m_pClothes = NULL;
}

// does nothing while a replay plays back. The whole exit, pick-up and enter-vehicle block waits for the exit button,
// which is read before m_bTryingToExitCar is cleared. A wheelie or stoppie counts when either back (or front) wheel is
// down, and swimming when walk left/right or accelerate is held
void CPlayerInfo::Process(int32 PlayerNumber)
{
    ZoneScopedN("CPlayerInfo::Process");
    CPad* pPad;
    float MinX, MinY, MaxX, MaxY;
    int32 nLeft, nTop, nRight, nBottom;
    int32 LoopX, LoopY;

    pPad = CPad::GetPad(PlayerNumber);

    // two-wheel, wheelie and stoppie records: a suspension ratio at BILLS_EXTENSION_LIMIT is a wheel off the ground
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            CAutomobile* pCar = (CAutomobile*)pPed->m_pMyVehicle;

            if (pCar->nNoOfContactWheels < 3)
                nCarLess3WheelCounter += CTimer::GetTimeElapsedInMilliseconds();
            else
                nCarLess3WheelCounter = 0;

            if (pCar->m_aRatioHistory[2] == BILLS_EXTENSION_LIMIT && pCar->m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT)
            {
                if (pCar->m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT && pCar->m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT && pCar->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nCarTwoWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fCarTwoWheelDist += pCar->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.5f);
                }
                else if (nCarTwoWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                    {
                        nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                        fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                    }
                    nCarTwoWheelCounter = 0;
                    fCarTwoWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (pCar->m_aRatioHistory[0] == BILLS_EXTENSION_LIMIT && pCar->m_aRatioHistory[1] == BILLS_EXTENSION_LIMIT)
            {
                if (pCar->m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT && pCar->m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT && pCar->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nCarTwoWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fCarTwoWheelDist += pCar->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.5f);
                }
                else if (nCarTwoWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                    {
                        nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                        fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                    }
                    nCarTwoWheelCounter = 0;
                    fCarTwoWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (nCarTwoWheelCounter > 0)
            {
                if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                {
                    nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                    fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                }
                nCarTwoWheelCounter = 0;
                fCarTwoWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }

            nBikeRearWheelCounter = 0;
            nBikeFrontWheelCounter = 0;
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CBike* pBike = (CBike*)pPed->m_pMyVehicle;

            if (pBike->m_aRatioHistory[0] == BILLS_EXTENSION_LIMIT && pBike->m_aRatioHistory[1] == BILLS_EXTENSION_LIMIT && nBikeFrontWheelCounter == 0)
            {
                // wheelie
                if ((pBike->m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT || pBike->m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT) && pBike->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nBikeRearWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fBikeRearWheelDist += pBike->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.2f);
                }
                else if (nBikeRearWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nBikeRearWheelCounter >= PLAYER_WHEELIE_MIN_RECORD_TIME)
                    {
                        nBestBikeWheelieTimeMs = nBikeRearWheelCounter;
                        fBestBikeWheelieDistM = fBikeRearWheelDist;
                    }
                    nBikeRearWheelCounter = 0;
                    fBikeRearWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (nBikeRearWheelCounter > 0)
            {
                if (nBikeRearWheelCounter >= PLAYER_WHEELIE_MIN_RECORD_TIME)
                {
                    nBestBikeWheelieTimeMs = nBikeRearWheelCounter;
                    fBestBikeWheelieDistM = fBikeRearWheelDist;
                }
                nBikeRearWheelCounter = 0;
                fBikeRearWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }
            else if (pBike->m_aRatioHistory[2] == BILLS_EXTENSION_LIMIT && pBike->m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT)
            {
                // stoppie
                if ((pBike->m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT || pBike->m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT) && pBike->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nBikeFrontWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fBikeFrontWheelDist += pBike->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.2f);
                }
                else if (nBikeFrontWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nBikeFrontWheelCounter >= PLAYER_STOPPIE_MIN_RECORD_TIME)
                    {
                        nBestBikeStoppieTimeMs = nBikeFrontWheelCounter;
                        fBestBikeStoppieDistM = fBikeFrontWheelDist;
                    }
                    nBikeFrontWheelCounter = 0;
                    fBikeFrontWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else
            {
                if (nBikeFrontWheelCounter >= PLAYER_STOPPIE_MIN_RECORD_TIME)
                {
                    nBestBikeStoppieTimeMs = nBikeFrontWheelCounter;
                    fBestBikeStoppieDistM = fBikeFrontWheelDist;
                }
                nBikeFrontWheelCounter = 0;
                fBikeFrontWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }

            nCarTwoWheelCounter = 0;
            nCarLess3WheelCounter = 0;
        }
        else
        {
            nCarTwoWheelCounter = 0;
            nCarLess3WheelCounter = 0;
            nBikeRearWheelCounter = 0;
            nBikeFrontWheelCounter = 0;
            nTempBufferCounter = 0;
        }
    }
    else
    {
        nCarTwoWheelCounter = 0;
        nCarLess3WheelCounter = 0;
        nBikeRearWheelCounter = 0;
        nBikeFrontWheelCounter = 0;
        nTempBufferCounter = 0;
    }

    // the displayed score catches up with the real one
    // one step per 30 Hz tick, to roll at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30() && DisplayScore != Score; tick++)
    {
        int32 Diff, AbsDiff, Change;
        Diff = Score - DisplayScore;
        AbsDiff = Diff < 0 ? -Diff : Diff;
        if (AbsDiff > 100000)
            Change = 12345;
        else if (AbsDiff > 10000)
            Change = 1234;
        else if (AbsDiff > 1000)
            Change = 123;
        else if (AbsDiff > 50)
            Change = 42;
        else
            Change = 1;
        if (Diff < 0)
            DisplayScore -= Change;
        else
            DisplayScore += Change;
    }

    pPed->m_nMaxHealth = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH);
    MaxHealth = pPed->m_nMaxHealth;

    if (pPed->m_nPedFlags.bInVehicle && CStats::GetStatValue(FLYING_SKILL) >= 400.0f)
        StreamParachuteWeapon(true);
    else if (m_bParachuteReferenced)
        StreamParachuteWeapon(false);

    if (!pPad->GetTarget() && pPed->m_nPedFlags.bCanExitCar && !pPed->m_nPedFlags.bUsingMobilePhone &&
        (pPad->ExitVehicleJustDown() || (m_bTryingToExitCar && pPad->GetExitVehicle() && pPed->m_nPedFlags.bInVehicle)))
    {
        m_bTryingToExitCar = false;

        if (pPed->m_nPedFlags.bInVehicle)
        {
            // leave the vehicle
            if (pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED && pPed->m_pMyVehicle->GetStatus() != STATUS_TRAIN_MOVING &&
                pPed->m_pMyVehicle->m_eDoorLockState != CARLOCK_LOCKED_PLAYER_INSIDE)
            {
                CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                if (!pTaskActive || pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                {
                    // sa-mp: exit notification
                    if (NetLocalPlayer() && NetLocalPlayer()->OnExitVehicle(pPed->m_pMyVehicle))
                    {
                        // warped out of a train, no leave task
                    }
                    else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false), false);
                        pPed->m_nPedFlags.bTryingToReachDryLand = true;
                    }
                    else if (pPed->m_pMyVehicle->CanPedStepOutCar(false) || pPed->m_pMyVehicle->CanPedJumpOutCar(pPed))
                    {
                        pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false), false);
                        m_bTryingToExitCar = true;
                        GivePlayerParachute();
                    }
                    else if (pPed->m_pMyVehicle->GetStatus() == STATUS_PLAYER)
                        m_bTryingToExitCar = true;
                }
                else
                    m_bTryingToExitCar = true;
            }
        }
        else if (!pPed->m_pAttachToEntity)
        {
            // get into a vehicle: no stealing objects, and holding something doesn't block it
            CTask* pTask = pPed->GetPedIntelligence()->GetTaskManager().GetSimplestActiveTask();

            if (pTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CLIMB && !pPed->GetPedIntelligence()->GetTaskFighting())
            {
                {
                    CVehicle* pTargetVehicle = NULL;
                    float CarCloseness = 0.0f;

                    MinX = pPed->GetPosition().x - 10.0f;
                    MaxX = pPed->GetPosition().x + 10.0f;
                    MinY = pPed->GetPosition().y - 10.0f;
                    MaxY = pPed->GetPosition().y + 10.0f;

                    nLeft = SECTOR_FROM_COORD(MinX);
                    nBottom = SECTOR_FROM_COORD(MinY);
                    nRight = SECTOR_FROM_COORD(MaxX);
                    nTop = SECTOR_FROM_COORD(MaxY);

                    CWorld::AdvanceCurrentScanCode();

                    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
                    {
                        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
                        {
                            FindClosestCarSectorList(CWorld::GetRepeatSector(LoopX, LoopY).GetOverlapVehiclePtrList(), pPed, MinX, MinY, MaxX, MaxY, &CarCloseness,
                                                     &pTargetVehicle);
                        }
                    }

                    if (pTargetVehicle && pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_TRAILER && pTargetVehicle->m_pTowingVehicle)
                        pTargetVehicle = pTargetVehicle->m_pTowingVehicle;

                    // sa-mp: server may refuse the entry (locked etc.)
                    if (pTargetVehicle && pTargetVehicle->CanBeDriven() && (!NetLocalPlayer() || NetLocalPlayer()->OnEnterVehicle(pTargetVehicle, false)))
                    {
                        if (pPed->GetPedIntelligence()->GetTaskJetPack())
                            pPed->GetPedIntelligence()->GetTaskJetPack()->DropJetPack(pPed);

                        if (pTargetVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
                        {
                            CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                            if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_WATER && pPed->GetPedIntelligence()->GetTaskSwim())
                            {
                                if (pTargetVehicle->GetModelIndex() == MODEL_SKIMMER || pTargetVehicle->GetModelIndex() == MODEL_VORTEX ||
                                    pTargetVehicle->GetModelIndex() == MODEL_SEASPAR || pTargetVehicle->GetModelIndex() == MODEL_LEVIATHN)
                                {
                                    int iDoor = 0;
                                    CVector vDoorPos;
                                    if (CCarEnterExit::GetNearestCarDoor(*pPed, *pTargetVehicle, vDoorPos, iDoor))
                                    {
                                        pPed->GetPedIntelligence()->GetTaskSwim()->SetPlayerSwimToTarget(vDoorPos, 5000);
                                        pTaskActive = NULL;
                                    }
                                }
                            }

                            if (!pTaskActive || pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                            {
                                pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexEnterCarAsDriver(pTargetVehicle), false);
                            }
                        }
                        else if (!pTargetVehicle->pDriver)
                        {
                            CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                            if (!pTaskActive || pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                                pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexEnterCarAsDriver(pTargetVehicle), false);
                        }
                    }
                }
            }
        }
    }
    else
        m_bTryingToExitCar = false;

    // cars stuck upside down catch fire
    // every 32 ticks of 30 Hz, to catch fire at any frame rate as at 30 fps
    if (CTimer::IsTick30Period(32))
    {
        if (FindPlayerVehicle() && pPed->m_nPedFlags.bInVehicle && FindPlayerVehicle()->GetMatrix().GetUp().z < 0.0f && FindPlayerVehicle()->m_vecMoveSpeed.Magnitude() < 0.05f &&
            (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR || FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT) &&
            !FindPlayerVehicle()->m_nPhysicalFlags.bIsInWater)
        {
            if (FindPlayerVehicle()->GetMatrix().GetUp().z < -0.5f)
                TimesUpsideDownInARow += 2;
            else
                TimesUpsideDownInARow++;
        }
        else
            TimesUpsideDownInARow = 0;

        if (TimesUpsideDownInARow > PLAYER_MAX_UPSIDE_DOWN_CHECKS)
        {
            if (FindPlayerVehicle()->m_nVehicleFlags.bCanBeDamaged)
            {
                FindPlayerVehicle()->m_nHealth = MIN(VEHICLE_HEALTH_ON_FIRE - 1.0f, FindPlayerVehicle()->m_nHealth);
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile*)FindPlayerVehicle())->Damage.SetEngineStatus(DT_ENGINE_ON_FIRE);
                    ((CAutomobile*)FindPlayerVehicle())->pEntityThatSetUsOnFire = NULL;
                }
            }
        }
    }

    Score = MIN(Score, PLAYER_MAX_SCORE);
    DisplayScore = MIN(DisplayScore, PLAYER_MAX_SCORE);
}
