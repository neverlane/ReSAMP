#include "Ped.h"

#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Entities/AEPedAudioEntity.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Collision/TempColModels.h"
#include "../Core/General.h"
#include "../Core/KeyGen.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Floater.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Objects/ObjectData.h"
#include "../World/PathFind.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/FxManager.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/FxUtils.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/PostEffects.h"
#include "../World/Scene/RealTimeShadow.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/Weather/WindModifiers.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "Clothes/Clothes.h"
#include "Events/EventGroup.h"
#include "Events/Events.h"
#include "IK/PedIK.h"
#include "Input/Pad.h"
#include "PedIntelligence.h"
#include "PedPlacement.h"
#include "PedSpecialActions.h"
#include "Player.h"
#include "PlayerPed.h"
#include "PlayerSlots.h"
#include "Stats.h"
#include "Tasks/TaskAnims.h"
#include "Tasks/TaskAttack.h"
#include "Tasks/TaskBasic.h"
#include "Tasks/TaskCar.h"
#include "Tasks/TaskCarUtils.h"
#include "Tasks/TaskJumpFall.h"
#include "Tasks/TaskPlayer.h"
#include "Tasks/TaskSecondary.h"
#include "Tasks/TaskTypes.h"

#include <tracy/Tracy.hpp>

// tweak values, in the order the bones are scaled: the neck, the body (clavicles and spine), the upper arms
static const float fBikeNeckWobble = 0.2f;
static const float fBikeBodyWobble = 0.1f;
static const float fBikeUpperArmWobble = 0.2f;

static CVector vecVehicleSeatPosOffset(0.0f, 0.0f, -0.5f);
CVector vecTestTemp(-1.0f, -1.0f, -1.0f);

CVector aStdBonePosisions[303] = {
    CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.0f),  CVector(0.0f, 0.0f, 0.0f),  CVector(0.0f, 0.0f, 0.4f),   CVector(0.0f, 0.0f, 0.6f),   CVector(0.0f, 0.0f, 0.7f),
    CVector(0.0f, 0.0f, 0.8f),   CVector(0.0f, 0.0f, 0.8f),  CVector(0.0f, 0.0f, 0.7f),  CVector(0.1f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.4f),
    CVector(0.2f, 0.0f, 0.0f),   CVector(0.2f, 0.0f, 0.0f),  CVector(0.2f, 0.0f, 0.0f),  CVector(-0.1f, 0.0f, 0.6f),  CVector(-0.2f, 0.0f, 0.6f),  CVector(-0.2f, 0.0f, 0.4f),
    CVector(-0.2f, 0.0f, 0.0f),  CVector(-0.2f, 0.0f, 0.0f), CVector(-0.2f, 0.0f, 0.0f), CVector(-0.1f, 0.0f, -0.3f), CVector(-0.1f, 0.0f, -0.5f), CVector(-0.1f, 0.0f, -0.9f),
    CVector(-0.1f, 0.0f, -0.9f), CVector(0.1f, 0.0f, -0.3f), CVector(0.1f, 0.0f, -0.5f), CVector(0.1f, 0.0f, -0.9f),  CVector(0.1f, 0.0f, -0.9f),  CVector(0.0f, 0.0f, 0.2f),
    CVector(0.1f, 0.0f, 0.5f),   CVector(-0.1f, 0.0f, 0.5f),
};

static const float PED_SLOPE_PITCH_RATE = 0.75f;
// unread: both returning rates read PED_SLOPE_RETURN_RATE
extern const float PED_SLOPE_PITCH_RATE_SLOW;
const float PED_SLOPE_PITCH_RATE_SLOW = 0.9f;
static const float PED_SLOPE_RETURN_RATE = 0.9f;
static const float PED_HEADING_RATE_ACCEL_MIN = 0.1f;
static const float PED_HEADING_RATE_ACCEL_ADD = 0.1f;
static const float PED_MAXFALLINGSPEEDCHANGE = 0.01f;
// landing faster than these (horizontally, vertically) hurts, by the speed over the threshold times the multipliers;
// below FALL_HURT_SPEED_DIE it kills
static const float FALL_HURT_SPEED_H = 0.33f;
static const float FALL_HURT_SPEED_V = -0.25f;
static const float FALL_HURT_MULT_H = 100.0f;
static const float FALL_HURT_MULT_V = 400.0f;
static const float FALL_HURT_SPEED_DIE = -0.6f;
const float BIKE_RIDING_SKILL_LIMIT = 1000.0f;

static CColPoint aTempPedColPts[MAX_COLLISION_POINTS];

CPed::CPed(uint32 pedType) : m_nPedType(pedType), m_nMaxHealth(100.0f), m_nHealth(100.0f), m_nArmour(0.0f), m_extractedVelocity(0.0f, 0.0f), m_ik(this)
{
    SetTypePed();
    m_nPhysicalFlags.bPedPhysics = true;
    SetUsesCollisionRecords(true);

    CharCreatedBy = RANDOM_CHAR;
    m_pMyVehicle = NULL;
    m_nAttackTimer = 0;
    m_nLookTimer = 0;
    m_nTimeOfDeath = 0;
    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_fCurrentHeading = 0.0f;
    m_fHeadingChangeRate = 15.0f;
    m_fHeadingChangeRateAccel = 0.1f;
    m_fDesiredHeading = 0.0f;
    m_pGroundPhysical = NULL;
    m_vecGroundOffset = CVector(0.0f, 0.0f, 0.0f);
    m_vecGroundNormal = CVector(0.0f, 0.0f, 1.0f);
    m_nShootRate = 40;
    m_pNOCollisionVehicle = NULL;
    m_nPedState = PED_IDLE;
    m_eMoveState = PEDMOVE_STILL;
    m_eMoveStateAnim = PEDMOVE_NONE;
    m_pFire = NULL;
    FireDamageMultiplier = 1.0f;
    m_pEntLockOnTarget = NULL;
    m_pEntLookEntity = NULL;
    m_fLookHeading = 0.0f;
    m_pEntityStandingOn = NULL;
    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;
    m_fMass = 70.0f;
    m_fTurnMass = 100.0f;
    m_fAirResistance = 0.4f / m_fMass;
    m_fElasticity = 0.05f;
    m_nLimbRemoveIndex = -1;

    m_nPedFlags.bIsStanding = false;
    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bIsLooking = false;
    m_nPedFlags.bIsRestoringLook = false;
    m_nPedFlags.bIsAimingGun = false;
    m_nPedFlags.bIsRestoringGun = false;
    m_nPedFlags.bCanPointGunAtTarget = false;
    m_nPedFlags.bIsTalking = false;
    m_nPedFlags.bInVehicle = false;
    m_nPedFlags.bIsInTheAir = false;
    m_nPedFlags.bIsLanding = false;
    m_nPedFlags.bHitSomethingLastFrame = false;
    m_nPedFlags.bIsNearCar = false;
    m_nPedFlags.bRenderPedInCar = true;
    m_nPedFlags.bUpdateAnimHeading = false;
    m_nPedFlags.bRemoveHead = false;
    m_nPedFlags.bFiringWeapon = false;
    m_nPedFlags.bHasACamera = (CGeneral::GetRandomNumber() & 3) == 0;
    m_nPedFlags.bPedIsBleeding = false;
    m_nPedFlags.bStopAndShoot = false;
    m_nPedFlags.bIsPedDieAnimPlaying = false;
    m_nPedFlags.bStayInSamePlace = false;
    m_nPedFlags.bKindaStayInSamePlace = false;
    m_nPedFlags.bBeingChasedByPolice = false;
    m_nPedFlags.bNotAllowedToDuck = false;
    m_nPedFlags.bCrouchWhenShooting = false;
    m_nPedFlags.bIsDucking = false;
    m_nPedFlags.bGetUpAnimStarted = false;
    m_nPedFlags.bDoBloodyFootprints = false;
    m_nPedFlags.bDontDragMeOutCar = false;
    m_nPedFlags.bStillOnValidPoly = false;
    m_nPedFlags.bAllowMedicsToReviveMe = true;
    m_nPedFlags.bResetWalkAnims = false;
    m_nPedFlags.bOnBoat = false;
    m_nPedFlags.bBusJacked = false;
    m_nPedFlags.bFadeOut = false;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bHitSteepSlope = false;
    m_nPedFlags.bCullExtraFarAway = false;
    m_nPedFlags.bTryingToReachDryLand = false;
    m_nPedFlags.bCollidedWithMyVehicle = false;
    m_nPedFlags.bRichFromMugging = false;
    m_nPedFlags.bChrisCriminal = false;
    m_nPedFlags.bShakeFist = false;
    m_nPedFlags.bNoCriticalHits = false;
    m_nPedFlags.bHasAlreadyBeenRecorded = false;
    m_nPedFlags.bUpdateMatricesRequired = false;
    m_nPedFlags.bFleeWhenStanding = false;
    m_nPedFlags.bMiamiViceCop = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDrownsInWater = true;
    m_nPedFlags.bHeadStuckInCollision = false;
    m_nPedFlags.bDeadPedInFrontOfCar = false;
    m_nPedFlags.bStayInCarOnJack = false;
    m_nPedFlags.bDontFight = false;
    m_nPedFlags.bDoomAim = true;
    m_nPedFlags.bCanBeShotInVehicle = true;
    m_nPedFlags.bPushedAlongByCar = false;
    m_nPedFlags.bNeverEverTargetThisPed = false;
    m_nPedFlags.bThisPedIsATargetPriority = false;
    m_nPedFlags.bCrouchWhenScared = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bDontRender = false;
    m_nPedFlags.bHasBeenAddedToPopulation = false;
    m_nPedFlags.bHasJustLeftCar = false;
    m_nPedFlags.bIsInDisguise = false;
    m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
    m_nPedFlags.bHasJustSoughtCover = false;
    m_nPedFlags.bKilledByStealth = false;
    m_nPedFlags.bDoesntDropWeaponsWhenDead = false;
    m_nPedFlags.bCalledPreRender = false;
    m_nPedFlags.bBloodPuddleCreated = false;
    m_nPedFlags.bPartOfAttackWave = false;
    m_nPedFlags.bClearRadarBlipOnDeath = false;
    m_nPedFlags.bNeverLeavesGroup = false;
    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;
    m_nPedFlags.bFallenDown = false;
    m_nPedFlags.bUseAttractorInstantly = false;
    m_nPedFlags.bDontAcceptIKLookAts = false;
    m_nPedFlags.bHasAScriptBrain = false;
    m_nPedFlags.bWaitingForScriptBrainToLoad = false;
    m_nPedFlags.bHasGroupDriveTask = false;
    m_nPedFlags.bCanExitCar = true;
    m_nPedFlags.CantBeKnockedOffBike = KNOCKOFFBIKE_DEFAULT;
    m_nPedFlags.bIsCached = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bHasBulletProofVest = false;
    m_nPedFlags.bUsingMobilePhone = false;
    m_nPedFlags.bUpperBodyDamageAnimsOnly = false;
    m_nPedFlags.bStuckUnderCar = false;
    m_nPedFlags.bKeepTasksAfterCleanUp = false;
    m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
    m_nPedFlags.bForceDieInCar = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bIgnoreWeaponRange = false;
    m_nPedFlags.bDruggedUp = false;
    m_nPedFlags.bWantedByPolice = false;
    m_nPedFlags.bSignalAfterKill = true;
    m_nPedFlags.bCanClimbOntoBoat = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes = false;
    m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
    m_nPedFlags.bGetOutUpsideDownCar = true;
    m_nPedFlags.bJustGotOffTrain = false;
    m_nPedFlags.bDeathPickupsPersist = false;
    m_nPedFlags.bTestForShotInVehicle = false;

    m_PedWeaponAudioEntity.Initialise(this);
    m_PedAudioEntity.Initialise(this);

    m_nCurrentWeapon = WEAPONSLOT_TYPE_UNARMED;
    m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;

    for (int loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
    {
        m_WeaponSlots[loop].m_eWeaponType = WEAPONTYPE_UNARMED;
        m_WeaponSlots[loop].m_eState = WEAPONSTATE_READY;
        m_WeaponSlots[loop].m_nAmmoInClip = 0;
        m_WeaponSlots[loop].m_nAmmoTotal = 0;
        m_WeaponSlots[loop].m_nTimer = 0;
    }

    m_nWeaponSkill = WEAPONSKILL_STD;
    m_nExtraMeleeCombo = MCOMBO_UNARMED_1;
    m_nExtraMeleeComboFlags = 0;

    GiveWeapon(WEAPONTYPE_UNARMED, 0, true);

    SetShootingAccuracy(60);

    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;
    LastDamagedTime = 0;
    m_pAttachToEntity = NULL;
    m_nOriginalWeaponAmmo = 0;

    m_storedCollPoly.bValidPolyStored = false;

    WeaponModelInHand = -1;

    BleedingFrames = 0;

    m_pWeaponClump = NULL;
    m_pWeaponFlashFrame = NULL;
    m_pGogglesClump = NULL;
    m_pbGogglesEffect = NULL;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendOutRate = 0;
    m_nGunFlashBlendAmount2 = 0;
    m_nGunFlashBlendOutRate2 = 0;

    m_pLastEntryExit = NULL;

    LastTalkSfx = (uint32)-1;

    m_pPedIntelligence = new CPedIntelligence(this);
    m_pPlayerData = NULL;

    if (!IsPlayer())
        GetPedIntelligence()->AddTaskSecondaryFacialComplex(new CTaskComplexFacial);

    GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
    m_wobble = 0.0f;

    StreamedScriptBrainToLoad = -1;

    m_nPedFlags.bHasBeenRendered = false;
    m_nPedFlags.bIsDyingStuck = false;
}

CPed::~CPed()
{
    CWorld::Remove(this);

    CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));

    if (m_pMyVehicle)
        m_pMyVehicle->CleanUpOldReference((CEntity**)&m_pMyVehicle);
    m_pMyVehicle = NULL;

    if (m_pFire)
        m_pFire->Extinguish();

    ClearWeapons();

    m_PedSpeechAudioEntity.Terminate();
    m_PedWeaponAudioEntity.Terminate();
    m_PedAudioEntity.Terminate();

    if (m_pPedIntelligence)
        delete m_pPedIntelligence;

    if (m_pEntLookEntity)
        m_pEntLookEntity->CleanUpOldReference(&m_pEntLookEntity);
}

void* CPed::operator new(size_t nSize)
{
    return CPools::GetPedPool().New();
}

void* CPed::operator new(size_t nSize, int32 index)
{
    return CPools::GetPedPool().New(index);
}

void CPed::operator delete(void* pVoid)
{
    CPools::GetPedPool().Delete((CPed*)pVoid);
}

void CPed::operator delete(void* pVoid, int32 index)
{
    CPools::GetPedPool().Delete((CPed*)pVoid);
}

void CPed::Initialise()
{
    CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle();
}

void CPed::SetCharCreatedBy(const uint8 a)
{
    CharCreatedBy = a;
    if (CharCreatedBy == MISSION_CHAR)
    {
        GetPedIntelligence()->SetSeeingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
        GetPedIntelligence()->SetHearingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
    }
}

void CPed::SetModelIndex(uint32 index)
{
    m_nFlags.bIsVisible = true;

    CEntity::SetModelIndex(index);

    RpAnimBlendClumpInit((rw::Clump*)m_pRwObject);

    RpAnimBlendClumpFillFrameArray((rw::Clump*)m_pRwObject, m_aPedFrames);

    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    SetPedStats(pModelInfo->GetDefaultPedStats());
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;

    m_motionAnimGroup = pModelInfo->GetMotionAnimGroup();
    CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE);

    if (!CanUseTorsoWhenLooking())
        m_ik.SetFlag(PEDIK_TORSO_USED);

    RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetVelocityPtr(&m_extractedVelocity.x);

    if (pModelInfo->GetHitColModel() == NULL)
        pModelInfo->CreateHitColModelSkinned((rw::Clump*)m_pRwObject);

    UpdateRpHAnim();
}

void CPed::SetPedStats(ePedStats nIndex)
{
    m_pPedStats = CPedStats::GetPedStatInfo(nIndex);
}

void CPed::DeleteRwObject()
{
    CEntity::DeleteRwObject();
}

bool CPed::CanSeeEntity(CEntity* pEntity, float viewAngle)
{
    float fViewAngle, fHeadingAngle, AngleDiff;

    fViewAngle = DEGTORAD(CMaths::GetAngleBetweenPoints(pEntity->GetPosition().x, pEntity->GetPosition().y, GetPosition().x, GetPosition().y));
    if (fViewAngle > TWOPI)
    {
        fViewAngle -= TWOPI;
    }
    else if (fViewAngle < 0.0f)
    {
        fViewAngle += TWOPI;
    }

    fHeadingAngle = m_fCurrentHeading;
    if (fHeadingAngle > TWOPI)
    {
        fHeadingAngle -= TWOPI;
    }
    else if (fHeadingAngle < 0.0f)
    {
        fHeadingAngle += TWOPI;
    }

    AngleDiff = ABS(fViewAngle - fHeadingAngle);

    if (AngleDiff < viewAngle || AngleDiff > TWOPI - viewAngle)
        return true;
    return false;
}

bool CPed::PositionPedOutOfCollision(int nDoor, CVehicle* pVehicle, bool bUseNodes)
{
    CVehicle* pTestVehicle;

    if (pVehicle)
        pTestVehicle = pVehicle;
    else
        pTestVehicle = m_pMyVehicle;

    if (pTestVehicle == NULL)
        return false;
    if (m_nPedFlags.bDonePositionOutOfCollision)
        return true;

    bool bDone = false;
    CColModel& ColModel = pTestVehicle->GetColModel();
    CVector vecCarPosition = pTestVehicle->GetPosition();
    CVector vecOrigPedPos = GetPosition();
    CVector vecTestPedPos = vecOrigPedPos;
    CVector vecZero(0.0f, 0.0f, 0.0f);
    bool bUsesCollision = GetUsesCollision();

    CWorld::pIgnoreEntity = pTestVehicle;
    SetUsesCollision(false);
    m_nPhysicalFlags.bForceHitReturnFalse = true;
    m_vecMoveSpeed = vecZero;

    if (pTestVehicle->IsOnItsSide() && pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
    {
        vecTestPedPos = vecCarPosition;
        vecTestPedPos.z += ColModel.GetBoundBox().m_vecMax.x + 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }
    else if (nDoor != 0)
    {
        vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nDoor);
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;

        if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && (nDoor == CAR_DOOR_LF || nDoor == CAR_DOOR_LR))
        {
            int nOtherDoor = CAR_DOOR_RF;
            if (nDoor == CAR_DOOR_LR)
                nOtherDoor = CAR_DOOR_RR;

            vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nOtherDoor);
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
                bDone = true;
        }
    }

    float fCarWidth = ColModel.GetBoundBox().m_vecMin.x - 0.355f;
    float fUpDiff = CMaths::Max(ColModel.GetBoundBox().m_vecMax.z, -ColModel.GetBoundBox().m_vecMin.z);
    fCarWidth += fUpDiff * CMaths::Abs(pTestVehicle->GetMatrix().GetRight().z);

    if (nDoor == CAR_DOOR_RF || nDoor == CAR_DOOR_RR)
        fCarWidth = ColModel.GetBoundBox().m_vecMax.x + 0.355f;

    if (!bDone)
    {
        float fCurrentSide = DotProduct(vecOrigPedPos - vecCarPosition, pTestVehicle->GetMatrix().GetRight());
        vecTestPedPos = vecOrigPedPos + (fCarWidth - fCurrentSide) * pTestVehicle->GetMatrix().GetRight();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        float fStartY = ColModel.GetBoundBox().m_vecMin.y;
        float fAddY = (ColModel.GetBoundBox().m_vecMax.y - fStartY) / 3.0f;
        for (int i = 0; i < 4; i++)
        {
            vecTestPedPos = vecCarPosition + fCarWidth * pTestVehicle->GetMatrix().GetRight() + (fStartY + i * fAddY) * pTestVehicle->GetMatrix().GetForward();
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            {
                bDone = true;
                break;
            }
        }
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition + (ColModel.GetBoundBox().m_vecMin.y - 0.355f) * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition + (ColModel.GetBoundBox().m_vecMax.y + 0.355f) * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() + ColModel.GetBoundBox().m_vecMin.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() + ColModel.GetBoundBox().m_vecMax.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        vecTestPedPos = vecCarPosition + ColModel.GetBoundBox().m_vecMax.z * pTestVehicle->GetMatrix().GetUp();
        vecTestPedPos.z += 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    CWorld::pIgnoreEntity = NULL;
    SetUsesCollision(bUsesCollision);
    m_nPhysicalFlags.bForceHitReturnFalse = false;

    if (bDone)
    {
        m_nPedFlags.bDonePositionOutOfCollision = true;
        m_vecMoveSpeed = vecZero;
        m_vecTurnSpeed = vecZero;

        if (pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || bUseNodes)
        {
            pTestVehicle->m_vecMoveSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed.z -= 0.05f;
        }
        return true;
    }
    else if (bUseNodes)
    {
        CNodeAddress ResultPedNode = ThePaths.FindNodeClosestToCoors(vecCarPosition, PFGRAPH_PEDS, PF_HUGE_DIST, false, false, false, false, false);
        CNodeAddress ResultCarNode = ThePaths.FindNodeClosestToCoors(vecCarPosition, 0 /* car nodes */, PF_HUGE_DIST, false, false, false, false, false);
        bool bNearestCoors = false;

        if (!ResultPedNode.IsEmpty())
        {
            bNearestCoors = true;
            vecTestPedPos = ThePaths.FindNodePointer(ResultPedNode)->GetCoors();
        }

        if (!ResultCarNode.IsEmpty())
        {
            bNearestCoors = true;
            if (bUseNodes && !ResultCarNode.IsEmpty() &&
                (ThePaths.FindNodePointer(ResultCarNode)->GetCoors() - vecCarPosition).Magnitude2D() < (vecTestPedPos - vecCarPosition).Magnitude2D())
            {
                vecTestPedPos = ThePaths.FindNodePointer(ResultCarNode)->GetCoors();
            }
        }

        if (bNearestCoors)
        {
            CPedPlacement::FindZCoorForPed(&vecTestPedPos);
            SetPosition(vecTestPedPos);
            SetHeading(pTestVehicle->GetHeading());

            m_nPedFlags.bDonePositionOutOfCollision = true;
            m_vecMoveSpeed = vecZero;
            m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed.z += 0.02f;
            return true;
        }
    }

    return false;
}

void CPed::SetMoveState(eMoveState MoveState)
{
    m_eMoveState = MoveState;
}

void CPed::SetMoveAnim()
{
    CAnimBlendAssociation* pAnim = NULL;

    if (m_nPedState == PED_DIE || m_nPedState == PED_DEAD)
        return;

    if (m_nPedFlags.bIsDucking || m_pAttachToEntity)
        return;

    if (m_eMoveStateAnim == m_eMoveState)
    {
        if (m_eMoveState >= PEDMOVE_WALK && (m_ik.GetSlopeAngle() > 0.01f || m_ik.GetSlopeAngle() < -0.01f))
        {
            AnimationId nAnim = ANIM_STD_WALK;
            if (m_eMoveState == PEDMOVE_RUN)
                nAnim = ANIM_STD_RUN;
            else if (m_eMoveState == PEDMOVE_SPRINT)
                nAnim = ANIM_STD_RUNFAST;

            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, nAnim);
            if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
                SetMoveAnimSpeed(pAnim);
        }
        return;
    }

    if (m_eMoveState == PEDMOVE_NONE)
    {
        m_eMoveStateAnim = PEDMOVE_NONE;
        return;
    }

    AssocGroupId MotionAnimGroup = m_motionAnimGroup;

    m_eMoveStateAnim = m_eMoveState;

    if (m_eMoveState == PEDMOVE_WALK || m_eMoveState == PEDMOVE_RUN || m_eMoveState == PEDMOVE_SPRINT)
    {
        CAnimBlendAssociation* pTempAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pRwObject, ABA_FLAG_ISPARTIAL);
        while (pTempAnim)
        {
            if (!pTempAnim->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE) && !pTempAnim->IsFlagSet(ABA_FLAG_USER3))
            {
                pTempAnim->SetBlendDelta(-2.0f);
                pTempAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            pTempAnim = RpAnimBlendGetNextAssociation(pTempAnim, ABA_FLAG_ISPARTIAL);
        }

        ClearAimFlag();
        ClearLookFlag();
    }

    switch (m_eMoveState)
    {
        case PEDMOVE_STILL:
            pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, MotionAnimGroup, ANIM_STD_IDLE, 4.0f);
            break;
        case PEDMOVE_TURN_L:
            pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_L, 16.0f);
            break;
        case PEDMOVE_TURN_R:
            pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_R, 16.0f);
            break;
        case PEDMOVE_WALK:
            pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, MotionAnimGroup, ANIM_STD_WALK, 1.0f);
            break;
        case PEDMOVE_RUN:
            if (m_nPedState == PED_FLEE_ENTITY)
                pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 3.0f);
            else
                pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 1.0f);
            break;
        case PEDMOVE_SPRINT:
            pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, MotionAnimGroup, ANIM_STD_RUNFAST, 1.0f);
            break;
        default:
            break;
    }

    if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
        SetMoveAnimSpeed(pAnim);
}

void CPed::SetMoveAnimSpeed(CAnimBlendAssociation* pAnim)
{
    pAnim->SetSpeed(1.0f + CLAMP(m_ik.GetSlopeAngle(), -0.3f, 0.3f));
}

void CPed::StopNonPartialAnims()
{
    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

void CPed::RestartNonPartialAnims()
{
    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

bool CPed::CanUseTorsoWhenLooking()
{
    if (m_nPedState == PED_DRIVING || m_nPedState == PED_DRAGGED_FROM_CAR || m_nPedFlags.bIsDucking)
        return false;
    return true;
}

void CPed::SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride)
{
    if (m_nLookTimer < CTimer::GetTimeInMilliseconds() || bOverride)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        m_fLookHeading = fLookHeading;
        CLEAR_REFERENCE(m_pEntLookEntity);
        m_pEntLookEntity = NULL;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::SetLookFlag(CEntity* pLookEntity, bool bIsPersistant, bool bOverride)
{
    if (m_nLookTimer < CTimer::GetTimeInMilliseconds() || bOverride)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        CLEAR_REFERENCE(m_pEntLookEntity);
        m_pEntLookEntity = pLookEntity;
        REGISTER_REFERENCE(m_pEntLookEntity, &m_pEntLookEntity);
        m_fLookHeading = 999999.0f;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::ClearLookFlag()
{
    if (m_nPedFlags.bIsLooking)
    {
        m_nPedFlags.bIsLooking = false;
        m_nPedFlags.bIsRestoringLook = true;
        m_nPedFlags.bShakeFist = false;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);

        if (IsPlayer())
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + 2000;
        else
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + 4000;

        if (m_nPedState == PED_LOOK_HEADING || m_nPedState == PED_LOOK_ENTITY)
            ClearLook();
    }
}

void CPed::ClearAimFlag()
{
    if (m_nPedFlags.bIsAimingGun)
    {
        m_nPedFlags.bIsAimingGun = false;
        m_nPedFlags.bIsRestoringGun = true;
        m_ik.ClearFlag(PEDIK_USE_ARM);
        m_nLookTimer = 0;
    }

    if (GetPlayerData())
        GetPlayerData()->m_fLookPitch = 0.0f;
}

bool CPed::CanWeRunAndFireWithWeapon()
{
    if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        return true;

    return false;
}

void CPed::CalculateNewVelocity()
{
    if (IsPedInControl())
    {
        float fBestHeading, fHeadingDiff;
        float fMaxHeadingChange;

        fBestHeading = m_fDesiredHeading;

        fMaxHeadingChange = DEGTORAD(m_fHeadingChangeRate) * CTimer::GetTimeStep();
        m_fCurrentHeading = CMaths::LimitRadianAngle(m_fCurrentHeading);
        fBestHeading = CMaths::LimitRadianAngle(fBestHeading);

        if (m_fCurrentHeading + PI < fBestHeading)
            fBestHeading -= TWOPI;
        else if (m_fCurrentHeading - PI > fBestHeading)
            fBestHeading += TWOPI;

        fHeadingDiff = fBestHeading - m_fCurrentHeading;

        if (IsPlayer())
            m_fHeadingChangeRateAccel = 1.0f;
        else if (fHeadingDiff >= 0.0f && m_fHeadingChangeRateAccel < 0.0f)
            m_fHeadingChangeRateAccel = PED_HEADING_RATE_ACCEL_MIN;
        else if (fHeadingDiff < 0.0f && m_fHeadingChangeRateAccel > 0.0f)
            m_fHeadingChangeRateAccel = -PED_HEADING_RATE_ACCEL_MIN;

        bool bTurningAFAP = false;
        if (fHeadingDiff > fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel))
        {
            m_fCurrentHeading += fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel += CTimer::GetTimeStep() * PED_HEADING_RATE_ACCEL_ADD;
            if (m_fHeadingChangeRateAccel > 1.0f)
                m_fHeadingChangeRateAccel = 1.0f;
            bTurningAFAP = true;
        }
        else if (fHeadingDiff < -1.0f * (fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel)))
        {
            m_fCurrentHeading -= fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel -= CTimer::GetTimeStep() * PED_HEADING_RATE_ACCEL_ADD;
            if (m_fHeadingChangeRateAccel < -1.0f)
                m_fHeadingChangeRateAccel = -1.0f;
            bTurningAFAP = true;
        }
        else if (!IsPlayer() && CMaths::Abs(fHeadingDiff) > PED_HEADING_RATE_ACCEL_MIN * fMaxHeadingChange)
        {
            m_fCurrentHeading += fHeadingDiff * 0.5f;
            m_fHeadingChangeRateAccel *= 0.5f;
        }
        else
        {
            m_fCurrentHeading += fHeadingDiff;
            m_fHeadingChangeRateAccel = CMaths::Max(PED_HEADING_RATE_ACCEL_MIN, CMaths::Abs(fHeadingDiff) / fMaxHeadingChange);
        }

        if (!IsPlayer() && (GetMoveState() == PEDMOVE_STILL || GetMoveState() == PEDMOVE_NONE) && bTurningAFAP && GetPedIntelligence()->GetTaskUseGun() == NULL &&
            GetPedIntelligence()->GetTaskFighting() == NULL)
        {
            if (fHeadingDiff > 0.0f)
                SetMoveState(PEDMOVE_TURN_L);
            else
                SetMoveState(PEDMOVE_TURN_R);
        }
        else if (GetMoveState() == PEDMOVE_TURN_L || GetMoveState() == PEDMOVE_TURN_R)
        {
            SetMoveState(PEDMOVE_STILL);
        }

        m_ik.SetBodyRollAngle(0.0f);
    }

    float fGroundNormalFwd = DotProduct(m_vecGroundNormal, GetMatrix().GetForward());
    float fGroundNormalRight = DotProduct(m_vecGroundNormal, GetMatrix().GetRight());

    if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH))
    {
        float fRate = 0.0f;

        if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown ||
            (m_eMoveState >= PEDMOVE_WALK && !g_surfaceInfos.IsStairs(m_LastMaterialToHaveBeenStandingOn) && !m_nPedFlags.bPedHitWallLastFrame))
        {
            if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown)
                m_ik.SetSlopeRollAngle(CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalRight))));
            else
                m_ik.SetSlopeRollAngle(0.0f);

            {
                float fAngle = CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
                const float fPitchRate = CMaths::Pow(PED_SLOPE_PITCH_RATE, CTimer::GetTimeStepRatio30());
                m_ik.SetSlopeAngle(fAngle * (1.0f - fPitchRate) + fPitchRate * m_ik.GetSlopeAngle());
            }
        }
        else
        {
            if (m_ik.GetSlopeAngle() != 0.0 || m_ik.GetSlopeRollAngle() != 0.0f)
                fRate = CMaths::Pow(PED_SLOPE_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_ik.GetSlopeAngle()) > 0.01f)
                m_ik.SetSlopeAngle(m_ik.GetSlopeAngle() * fRate);
            else
                m_ik.SetSlopeAngle(0.0f);

            if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
                m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
            else
                m_ik.SetSlopeRollAngle(0.0f);
        }
    }
    else if (GetMoveState() >= PEDMOVE_WALK && !IsPlayer())
    {
        if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
        {
            float fRate = CMaths::Pow(PED_SLOPE_RETURN_RATE, CTimer::GetTimeStep());
            m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
        }
        m_ik.SetSlopeRollAngle(0.0f);
    }

    fGroundNormalFwd = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalFwd * fGroundNormalFwd));
    fGroundNormalRight = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalRight * fGroundNormalRight));

    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_vecCurrentVelocity += fGroundNormalFwd * m_extractedVelocity.y * GetMatrix().GetForward();
    m_vecCurrentVelocity += fGroundNormalRight * m_extractedVelocity.x * GetMatrix().GetRight();

    if (CTimer::GetTimeStep() < 0.01f)
        m_vecCurrentVelocity *= 0.01f;
    else
        m_vecCurrentVelocity /= CTimer::GetTimeStep();
}

void CPed::UpdatePosition()
{
    CVector2D vecChange;

    if (!GetIsStanding())
    {
        if (GetPedIntelligence()->GetTaskSwim() || GetPedIntelligence()->GetTaskJetPack() ||
            (GetPedIntelligence()->GetTaskPrimary() && GetPedIntelligence()->GetTaskPrimary()->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE))
        {
            SetHeading(m_fCurrentHeading);
        }
        return;
    }

    if (m_pAttachToEntity)
        return;

    SetHeading(m_fCurrentHeading);

    if (m_pGroundPhysical)
    {
        CVector vecGroundVelocity;

        if (!IsPlayer() && m_pGroundPhysical->GetIsTypeVehicle() && ((CVehicle*)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            CVector vecBoatOffset = GetPosition();
            vecBoatOffset.z += -1.0f;
            vecBoatOffset -= m_pGroundPhysical->GetPosition();

            vecGroundVelocity = CrossProduct(m_pGroundPhysical->m_vecTurnSpeed, vecBoatOffset) + m_pGroundPhysical->m_vecMoveSpeed;
            vecGroundVelocity += m_pGroundPhysical->m_vecTurnSpeed.MagnitudeSqr() * -1.0f * vecBoatOffset * CTimer::GetTimeStep();

            m_vecMoveSpeed.z = vecGroundVelocity.z;
        }
        else
        {
            vecGroundVelocity = m_pGroundPhysical->GetSpeed(m_vecGroundOffset);
        }

        vecChange.x = m_vecCurrentVelocity.x + vecGroundVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = m_vecCurrentVelocity.y + vecGroundVelocity.y - m_vecMoveSpeed.y;

        m_fCurrentHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
        m_fDesiredHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
    }
    else if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn) && (m_vecGroundNormal.x != 0.0f || m_vecGroundNormal.y != 0.0f))
    {
        CVector2D vecPush(m_vecGroundNormal.x, m_vecGroundNormal.y);
        vecPush.Normalise();

        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;
        m_vecMoveSpeed.z = -0.001f;

        vecChange.x = vecPush.x * 0.02f + m_vecCurrentVelocity.x;
        vecChange.y = vecPush.y * 0.02f + m_vecCurrentVelocity.y;

        float fStopMove = DotProduct(vecChange, vecPush);
        if (fStopMove < 0.0f)
        {
            vecChange.x -= fStopMove * vecPush.x;
            vecChange.y -= fStopMove * vecPush.y;
        }
    }
    else
    {
        vecChange.x = m_vecCurrentVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = m_vecCurrentVelocity.y - m_vecMoveSpeed.y;
    }

    float fChangeMagnitude;
    float fMaxChangeMagnitude;

    // no speed-change limit from the ground physical: a ped stays put on a moving vehicle
    if (m_nPedFlags.bFallenDown)
    {
        fChangeMagnitude = vecChange.Magnitude();
        fMaxChangeMagnitude = PED_MAXFALLINGSPEEDCHANGE * CTimer::GetTimeStep();

        if (fChangeMagnitude > fMaxChangeMagnitude)
            vecChange *= fMaxChangeMagnitude / fChangeMagnitude;
    }

    m_vecMoveSpeed.x += vecChange.x;
    m_vecMoveSpeed.y += vecChange.y;
}

void CPed::CalculateNewOrientation()
{
    if (!IsPedInControl())
        return;

    SetOrientation(0.0f, 0.0f, m_fCurrentHeading);
}

void CPed::ClearAll()
{
    if (!IsPedInControl() && m_nPedState != PED_DEAD)
        return;

    SetPedState(PED_NONE);
    m_eMoveState = PEDMOVE_NONE;
    m_nPedFlags.bRenderPedInCar = true;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_pNOCollisionVehicle = NULL;
}

void CPed::ProcessBuoyancy()
{
    float fBuoyancyConstant = 1.1f;
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    if (m_nPedFlags.bInVehicle)
        return;

    if (m_nPedState == PED_DEAD || m_nPedState == PED_DIE)
        fBuoyancyConstant = 1.8f;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fMass * PHYSICAL_GRAVITY * fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        if (GetIsStanding() && m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle() && ((CVehicle*)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
            !((CVehicle*)m_pEntityStandingOn)->m_nPhysicalFlags.bRenderScorched)
        {
            m_nPhysicalFlags.bIsInWater = false;
            if (GetPedIntelligence()->GetTaskSwim())
                ((CTaskSimpleSwim*)GetPedIntelligence()->GetTaskActiveSimplest())->AddToStopTimer(CTimer::GetTimeStep());
            return;
        }

        if (GetPlayerData())
        {
            CVector vecStart = GetPosition();
            float fEndZ = vecStart.z - 3.0f;
            CColPoint colPt;
            CEntity* pEntity;

            if (CWorld::ProcessVerticalLine(vecStart, fEndZ, colPt, pEntity, false, true, false, false, false, false, NULL))
            {
                if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && !((CVehicle*)pEntity)->m_nPhysicalFlags.bRenderScorched &&
                    pEntity->GetMatrix().GetUp().z > 0.0f)
                {
                    m_nPhysicalFlags.bIsInWater = false;
                    return;
                }
            }
        }

        if (!m_nPhysicalFlags.bForceFullWaterCheck && m_vecMoveSpeed.z < -0.01f)
        {
            float waterLevel;
            CVector splashPos = GetPosition() + m_vecMoveSpeed * CTimer::GetTimeStep() * 4.0f;

            if (CWaterLevel::GetWaterLevel(splashPos.x, splashPos.y, splashPos.z, &waterLevel, true, NULL))
            {
                splashPos.z = waterLevel;
                g_fx.TriggerWaterSplash(splashPos);

                AudioEngine.ReportWaterSplash(this, -100.0f, true);
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        ApplyMoveForce(BuoyancyForce);

        float fPow = 0.0f;
        if (BuoyancyForce.z / m_fMass > PHYSICAL_GRAVITY * CTimer::GetTimeStep() || mod_Buoyancy.GetWaterLevel() > GetPosition().z + 0.6f)
        {
            bool bIsSwimming = false;

            if (IsPlayer())
            {
                if (GetPedIntelligence()->GetTaskSwim())
                {
                    ((CTaskSimpleSwim*)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(0.0f);
                    bIsSwimming = true;
                }
                else if (GetPedIntelligence()->GetTaskActiveSimplest() && GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
                {
                    bIsSwimming = true;
                }
                else
                {
                    CEventInWater event(BuoyancyForce.z / (m_fMass * PHYSICAL_GRAVITY * CTimer::GetTimeStep()));
                    GetPedIntelligence()->AddEvent(event, false);
                }

                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;
            }
            else
            {
                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;

                CEventInWater event(0.75f);
                GetPedIntelligence()->AddEvent(event, false);
            }

            if (!bIsSwimming)
            {
                fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
                m_vecMoveSpeed.x *= fPow;
                m_vecMoveSpeed.y *= fPow;
                if (m_vecMoveSpeed.z < 0.0f)
                    m_vecMoveSpeed.z *= fPow;
            }
        }
        else if (GetIsStanding() && GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim*)GetPedIntelligence()->GetTaskActiveSimplest())->AddToStopTimer(CTimer::GetTimeStep());
        else if (GetPlayerData())
        {
            CVector vecMouthPos(0.0f, 0.0f, 0.1f);
            GetTransformedBonePosition(vecMouthPos, BONETAG_HEAD, false);
            if (vecMouthPos.z < mod_Buoyancy.GetWaterLevel())
                ((CPlayerPed*)this)->HandlePlayerBreath(true, 1.0f);
        }
    }
    else
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
        if (GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim*)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(1000.0f);
    }
}

void CPed::ProcessControl()
{
    ZoneScopedN("CPed::ProcessControl");
    m_PedAudioEntity.Service();

    if (IsPlayer())
    {
        CWeapon* pWeapon = GetWeapon();
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV)
        {
            if (!m_nPedFlags.bDontRender && m_nFlags.bIsVisible && (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()) && m_pWeaponClump)
            {
                if (pWeapon->m_pWeaponFxSys == NULL)
                {
                    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)GetRwObject());
                    int32 boneId = pHierarchy->getIndex(BONETAG_R_HAND);
                    rw::Matrix* pPedHandMat = &pHierarchy->matrices[boneId];

                    CVector offsetPos(0.0f, 0.0f, 0.0f);

                    pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                    if (pWeapon->m_pWeaponFxSys)
                    {
                        pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                        pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                        pWeapon->m_pWeaponFxSys->Play();
                    }
                }
            }
            else if (pWeapon->m_pWeaponFxSys)
            {
                g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
                pWeapon->m_pWeaponFxSys = NULL;
            }
        }
    }

    if (m_nPedFlags.bPartOfAttackWave && (CGame::currArea != AREA_MAIN_MAP || FindPlayerCoors().z > WORLD_INTERIOR_MIN_Z))
        return;

    if (((GetTickFrame() + RandomSeed) % 32) == 0)
        PruneReferences();

    int32 alpha = CVisibilityPlugins::GetClumpAlpha((rw::Clump*)GetRwObject());

    if (m_nPedFlags.bFadeOut)
    {
        alpha -= 8;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += 16;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((rw::Clump*)GetRwObject(), alpha);

    if (m_nPedFlags.bKnockedOffBike)
    {
        if ((GetIsStanding() || m_nPedFlags.bIsDrowning) && !m_pGroundPhysical && !m_nPedFlags.bHeadStuckInCollision && m_fHitHeadHeight == PED_NO_HIT_HEAD_HEIGHT &&
            m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
        {
            if (m_pMyVehicle)
            {
                if (!CCollision::ProcessColModels(GetMatrix(), CModelInfo::GetColModel(GetModelIndex()), m_pMyVehicle->GetMatrix(),
                                                  CModelInfo::GetColModel(m_pMyVehicle->GetModelIndex()), aTempPedColPts, NULL, NULL, false))
                {
                    m_nPedFlags.bKnockedOffBike = false;
                    m_pNOCollisionVehicle = NULL;
                }
            }
            else
                m_nPedFlags.bKnockedOffBike = false;
        }
    }

    if (m_nPedFlags.bHeadStuckInCollision && m_nPedFlags.bCheckColAboveHead && m_fHitHeadHeight > GetPosition().z + 1.5f)
        m_nPedFlags.bHeadStuckInCollision = false;

    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bFiringWeapon = false;
    m_nPhysicalFlags.bIsInWater = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bTestForShotInVehicle = false;

    // a ped getting in or out of a vehicle has no collision, shots still hit it while it's out of the seat
    if (CTask* pTask = GetPedIntelligence()->GetTaskActiveSimplest())
    {
        switch (pTask->GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
            case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_GET_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_QUICK_BE_DRAGGED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT:
                m_nPedFlags.bTestForShotInVehicle = true;
                break;
            default:
                break;
        }
    }

    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;

    if (m_nGunFlashBlendAmount > 0)
    {
        if ((uint32)m_nGunFlashBlendAmount > m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount -= m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount = 0;
    }

    if (m_nGunFlashBlendAmount2 > 0)
    {
        if ((uint32)m_nGunFlashBlendAmount2 > m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount2 -= m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount2 = 0;
    }

    if (!GetIsStanding())
        m_nPedFlags.bHeadStuckInCollision = false;

    ProcessBuoyancy();

    if (GetPlayerData())
    {
        if (m_nPhysicalFlags.bIsInWater && GetPlayerData()->m_waterCoverPerc > 50)
        {
            GetPlayerData()->m_wetness = MIN(100, GetPlayerData()->m_wetness + (int32)CTimer::GetTicks30());
        }
        else
        {
            GetPlayerData()->m_wetness = MAX(0, GetPlayerData()->m_wetness - (int32)CTimer::GetTicks30());
        }
    }

    if (GetIsStanding() && !CWorld::bForceProcessControl && m_pGroundPhysical)
    {
        if (m_pGroundPhysical->GetIsInSafePosition() || (m_pGroundPhysical->GetIsTypeVehicle() && ((CVehicle*)m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            SetWasPostponed(true);
            return;
        }
    }

    GetPedIntelligence()->ProcessFirst();

    if (!GetIsStanding() && m_vecMoveSpeed.z > 0.25)
    {
        if (GetPlayerData())
            m_vecMoveSpeed.z = 0.25f;
        else
            m_vecMoveSpeed = m_vecMoveSpeed * CMaths::Pow(0.95f, CTimer::GetTimeStep());
    }

    if (!IsPlayer() && GetIsStanding() && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f && m_vecMoveSpeed.z == 0.0f &&
        (GetMoveState() == PEDMOVE_STILL || GetMoveState() == PEDMOVE_NONE) && m_extractedVelocity.x == 0.0f && m_extractedVelocity.y == 0.0f && GetPedState() != PED_JUMP &&
        !m_nPedFlags.bIsInTheAir && m_pGroundPhysical == NULL)
    {
        CPhysical::SkipPhysics();
    }
    else
        CPhysical::ProcessControl();

    RequestDelayedWeapon();

    PlayFootSteps();

    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bFallenDown = false;

    GetPedIntelligence()->Process();

    if (GetPedState() != PED_DEAD)
        CalculateNewVelocity();

    // sa-mp: a remote player's heading and speed come from its sync
    if (!IsRemotePlayer())
        UpdatePosition();

    SetMoveAnim();

    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;

    if ((m_nPedFlags.bPedIsBleeding || BleedingFrames) && !m_nPedFlags.bInVehicle)
    {
        BleedingFrames -= MIN((uint32)BleedingFrames, CTimer::GetTicks30());

        if (CTimer::IsTick30Period(4) && (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < 2500.0f)
        {
            CVector vecTemp;
            float fSize = 0.15f + (CGeneral::GetRandomNumber() & 127) * 0.0015f;
            vecTemp.x = GetMatrix().tx + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.y = GetMatrix().ty + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.z = GetMatrix().tz + 1.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, fSize, 0.0f, 0.0f, -fSize, 255, 200, 0, 0, 4.0f, (CGeneral::GetRandomNumber() & 4095) + 2000,
                                         1.0f);
        }
    }

    if (m_nPedFlags.bInVehicle)
    {
        if (m_pMyVehicle == NULL)
            m_nPedFlags.bInVehicle = false;
    }

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW && GetPedState() != PED_ATTACK && !m_nPedFlags.bInVehicle && !GetPedIntelligence()->GetTaskSwim())
        m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_IDLE);

    m_PedWeaponAudioEntity.Service();
}

int32 CPed::ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints)
{
    float aLegLineRatios[2] = {1.0f, 1.0f};
    CColPoint aLegColPoints[2];
    CVector vecHitHead_LegNormal(0.0f, 0.0f, 1.0f);
    bool bProcessingBoat = false;
    bool bDoLegLine = false;
    float fGroundColLineOffset = CTimer::GetTimeStep() * -0.15f;
    float fTopOfCol = 0.94f;
    CColModel* pPedCol = &CModelInfo::GetColModel(m_nModelIndex);
    CCollisionData* pColData = pPedCol->GetCollisionData();

    float fOriginalHeading = -1001.0f;
    if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision())
    {
        const SPlayerAim aim = GetAim();
        if (IsPlayer() && aim.nMode == CCam::MODE_AIMWEAPON && GetPedIntelligence()->GetTaskUseGun() && GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
            GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            fOriginalHeading = GetHeading();
            SetHeading(CMaths::ATan2(-aim.vecFront.x, aim.vecFront.y));
        }
        pPedCol = &CTempColModels::ms_colModelPed2;
        pColData = pPedCol->GetCollisionData();
    }

    if (!GetUsesCollision() && !m_nPhysicalFlags.bForceHitReturnFalse)
        return 0;

    if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        bProcessingBoat = true;

    // without the lines the bounds are the model's, with them they grow to hold them
    CColModelView pedView(*pPedCol);
    CColLine aLegLines[2] = {pColData->m_pLineArray[0], pColData->m_pLineArray[1]};

    if (!m_nPhysicalFlags.bSkipLineCol && !m_nPhysicalFlags.bHalfSpeedCollision && !m_nPhysicalFlags.bForceHitReturnFalse && !m_pAttachToEntity && !pEntity->GetIsTypePed())
    {
        if (!GetCollisionProcessed())
            SetCollisionProcessed(true);

        aLegLines[0].m_vecStart.z = 0.0f;
        aLegLines[0].m_vecEnd.z = -1.0f;
        bDoLegLine = true;

        if (GetWasStanding())
            aLegLines[0].m_vecEnd.z += fGroundColLineOffset;

        fTopOfCol = pColData->m_pSphereArray[2].m_vecCentre.z + pColData->m_pSphereArray[2].m_fRadius;
        if (m_nPedFlags.bCheckColAboveHead)
        {
            float fDistGroundToCol = 1.0f + (pColData->m_pSphereArray[0].m_vecCentre.z - pColData->m_pSphereArray[0].m_fRadius);

            aLegLines[1].m_vecStart.z = fTopOfCol;
            aLegLines[1].m_vecStart.z -= fDistGroundToCol;
            aLegLines[1].m_vecEnd.z = fTopOfCol;
            aLegLines[1].m_vecEnd.z += fDistGroundToCol;

            pedView.m_nNoOfLines = 2;
            pedView.SetBoundRadius(aLegLines[1].m_vecEnd.z);
            pedView.SetBoundBoxMaxZ(aLegLines[1].m_vecEnd.z);
        }
        else
        {
            pedView.m_nNoOfLines = 1;
            pedView.SetBoundRadius(CMaths::Abs(aLegLines[0].m_vecEnd.z));
        }
        pedView.SetBoundBoxMinZ(aLegLines[0].m_vecEnd.z);
        pedView.m_pLineArray = aLegLines;
    }

    bool bGetAllCollisions = false;
    if (GetIsStuck() && (pEntity->GetIsTypeBuilding() || ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMass))
        bGetAllCollisions = true;

    int32 nNoOfCollisions =
        CCollision::ProcessColModels(GetMatrix(), pedView, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints, aLegColPoints, aLegLineRatios, bGetAllCollisions);
    float fOldZPos = GetMatrix().GetTranslate().z;

    if (bDoLegLine)
    {
        if (aLegLineRatios[0] < 1.0f)
        {
            if (!GetIsStanding() || GetMatrix().GetTranslate().z < aLegColPoints[0].GetPosition().z + 1.0f ||
                (bProcessingBoat && GetMatrix().GetTranslate().z < aLegColPoints[0].GetPosition().z + 3.0f))
            {
                bool bDownwardCollision = false;
                for (int c = 0; c < nNoOfCollisions; c++)
                {
                    if (aColPoints[c].GetNormal().z < -0.867f)
                        bDownwardCollision = true;
                }

                if (IsPlayer())
                {
                    static const float PLAYER_LIGHTING_CHANGE_RATE = 0.1f;
                    float fChangeRate = PLAYER_LIGHTING_CHANGE_RATE * CTimer::GetTimeStep();
                    m_lightingFromCollision = fChangeRate * CColTriangle::CalculateLighting(aLegColPoints[0].GetLightingB(), 0.5f) + (1.0f - fChangeRate) * m_lightingFromCollision;
                }
                else
                    m_lightingFromCollision = CColTriangle::CalculateLighting(aLegColPoints[0].GetLightingB(), 0.5f);

                if (!GetIsStanding() && (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject()))
                {
                    m_pGroundPhysical = (CPhysical*)pEntity;
                    REGISTER_REFERENCE(m_pGroundPhysical, (CEntity**)&m_pGroundPhysical);
                    m_vecGroundOffset = aLegColPoints[0].GetPosition() - pEntity->GetPosition();
                    m_pEntityStandingOn = pEntity;
                    REGISTER_REFERENCE(m_pEntityStandingOn, &m_pEntityStandingOn);

                    if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                        m_nPedFlags.bOnBoat = true;
                    else
                        m_nPedFlags.bOnBoat = false;

                    if (pEntity->GetIsTypeVehicle())
                        m_lightingFromCollision = m_pGroundPhysical->m_lightingFromCollision;
                }
                else
                {
                    // optimisation: registered only when it changes, it's only ever set here and registered with it, so the
                    // reference is there already. the ground's reference list grows with every ped standing on it and the
                    // register searches it, a crowd on one ground model paid that search for each ped every pass
                    if (m_pEntityStandingOn != pEntity)
                    {
                        m_pEntityStandingOn = pEntity;
                        REGISTER_REFERENCE(m_pEntityStandingOn, &m_pEntityStandingOn);
                    }
                    m_nPedFlags.bTryingToReachDryLand = false;
                    m_nPedFlags.bOnBoat = false;
                }

                if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
                {
                    if (aLegColPoints[1].GetPosition().z < m_fHitHeadHeight && (!pEntity->GetIsPhysical() || ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                        m_fHitHeadHeight = aLegColPoints[1].GetPosition().z;
                }

                if ((!m_nPedFlags.bHeadStuckInCollision || aLegColPoints[0].GetPosition().z + 1.0f < GetMatrix().GetTranslate().z ||
                     (pEntity->GetIsTypeBuilding() && DotProduct(aLegColPoints[0].GetNormal(), m_vecMoveSpeed) > 0.0f)) &&
                    !bDownwardCollision)
                {
                    if (m_fHitHeadHeight < PED_NO_HIT_HEAD_HEIGHT)
                    {
                        if (aLegColPoints[0].m_vecPosition.z + fTopOfCol + 1.0f > m_fHitHeadHeight)
                        {
                            vecHitHead_LegNormal = aLegColPoints[0].GetNormal();
                            GetMatrix().GetTranslate().z = CMaths::Min(m_fHitHeadHeight - fTopOfCol, aLegColPoints[0].m_vecPosition.z + 1.0f);
                        }
                        else
                            GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                    }
                    else
                    {
                        GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                        if (m_nPedFlags.bHeadStuckInCollision)
                            m_nPedFlags.bHeadStuckInCollision = false;
                    }
                }
                else
                {
                    if (m_nPedFlags.bHeadStuckInCollision)
                    {
                        if (!pEntity->GetIsTypeVehicle())
                            vecHitHead_LegNormal = aLegColPoints[0].GetNormal();
                    }
                }

                m_LastMaterialToHaveBeenStandingOn = aLegColPoints[0].GetSurfaceTypeB();
                m_vecGroundNormal = aLegColPoints[0].GetNormal();

                if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn))
                    m_nPedFlags.bHitSteepSlope = true;
            }

            float fHitGround = 0.0f, fHurtSpdHorz = FALL_HURT_SPEED_H, fHurtSpdVert = FALL_HURT_SPEED_V;
            if (GetPedState() == PED_IDLE)
            {
                fHurtSpdHorz = FALL_HURT_SPEED_H * 2.0f;
                fHurtSpdVert = FALL_HURT_SPEED_V * 1.5f;
            }

            CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_FALL);
            // the task lands the ped 0.3 m above the ground, at 30 fps a falling one is past that within a frame
            if (!pAnim)
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_FALL_COLLAPSE);

            CVector vecLandSpeed = m_vecMoveSpeed;
            if (pEntity->GetIsPhysical())
                vecLandSpeed -= ((CPhysical*)pEntity)->m_vecMoveSpeed;

            if (!GetWasStanding() && ((fHitGround = vecLandSpeed.Magnitude2D()) > fHurtSpdHorz && !m_nPedFlags.bPushedAlongByCar || vecLandSpeed.z < fHurtSpdVert) &&
                m_pNOCollisionVehicle != pEntity && m_pMyVehicle != pEntity)
            {
                float fHorzThreshHold = 0.25f;
                float fVertThreshHold = FALL_HURT_SPEED_V;
                if (g_surfaceInfos.IsSoftLanding(aLegColPoints[0].GetSurfaceTypeB()))
                {
                    fHorzThreshHold = 0.375f;
                    fVertThreshHold *= 1.5f;
                }

                float fHitGroundHorz = FALL_HURT_MULT_H * CMaths::Max(0.0f, fHitGround - fHorzThreshHold);
                fHitGround = fHitGroundHorz + FALL_HURT_MULT_V * CMaths::Max(0.0f, fVertThreshHold - vecLandSpeed.z);

                if (vecLandSpeed.z < FALL_HURT_SPEED_DIE)
                    fHitGround = 500.0f;

                uint8 dir = 2;
                if (vecLandSpeed.x > 0.01f || vecLandSpeed.x < -0.01f || vecLandSpeed.y > 0.01f || vecLandSpeed.y < -0.01f)
                    dir = GetLocalDirection(-1.0f * vecLandSpeed);

                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, dir, false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, fHitGround, WEAPONTYPE_FALL, PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }
            else if (!GetWasStanding() && pAnim && vecLandSpeed.z < -0.016f * TIMER_STEP_AT_30FPS && m_pMyVehicle != pEntity)
            {
                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, 2, false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, 15.0f, WEAPONTYPE_FALL, PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }

            m_vecMoveSpeed.z = 0.0f;
            SetIsStanding(true);

            if (GetMatrix().GetTranslate().z > fOldZPos + 0.1f && IsPlayer())
                nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), *pPedCol, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints, NULL, NULL, false);
        }
        else
        {
            if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
            {
                if (aLegColPoints[1].GetPosition().z < m_fHitHeadHeight && (!pEntity->GetIsPhysical() || ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                {
                    m_fHitHeadHeight = aLegColPoints[1].GetPosition().z;

                    if (GetIsStanding() && m_fHitHeadHeight < GetPosition().z + fTopOfCol)
                        GetMatrix().tz = m_fHitHeadHeight - fTopOfCol;
                }
            }
            m_nPedFlags.bOnBoat = false;
        }
    }

    for (int i = 0; i < nNoOfCollisions; i++)
    {
        if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision() && aColPoints[i].GetPieceTypeA() > PED_COL_SPHERE_HEAD)
        {
            bool bUseBlockedPoints = true;
            bool bUseUpperPoints = true;
            bool bUseLowerPoints = true;
            if (pEntity->GetIsTypePed())
            {
                bUseLowerPoints = false;
                if (((CPed*)pEntity)->m_nPedFlags.bFallenDown)
                    bUseBlockedPoints = false;
                else if (((CPed*)pEntity)->m_nPedFlags.bIsDucking)
                    bUseUpperPoints = false;
            }

            if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_R && bUseBlockedPoints && bUseUpperPoints)
                m_nPedFlags.bRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_L && bUseBlockedPoints && bUseUpperPoints)
                m_nPedFlags.bLeftArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_LEG_R && bUseBlockedPoints)
                m_nPedFlags.bDuckRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_MIDSECTION && bUseLowerPoints)
                m_nPedFlags.bMidriffBlockedForJump = true;

            if (i < nNoOfCollisions - 1)
            {
                for (int j = i; j < nNoOfCollisions - 1; j++)
                    aColPoints[j] = aColPoints[j + 1];
                i--;
            }
            nNoOfCollisions--;
        }
        else if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN && ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMass)
        {
            if (aColPoints[i].GetNormal().z < 0.0f)
            {
                aColPoints[i].GetNormal().z = 0.0f;
                aColPoints[i].GetNormal().Normalise();
            }
        }
    }

    if (fOriginalHeading > -1000.0)
        SetHeading(fOriginalHeading);

    if ((pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()) && GetWasStanding())
    {
        for (int32 i = 0; i < nNoOfCollisions; i++)
        {
            CVector vecNormal = aColPoints[i].GetNormal();
            float mag2d = 0.0f;
            if (vecNormal.z < -0.99f && aColPoints[i].GetPieceTypeA() == PED_COL_SPHERE_HEAD && IsPlayer())
            {
                mag2d = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
                if (mag2d < 0.001f)
                    mag2d = 0.001f;
                vecNormal.x = -m_vecMoveSpeed.x / mag2d;
                vecNormal.y = -m_vecMoveSpeed.y / mag2d;

                GetMatrix().GetTranslate().z -= 0.05f;
                m_nPedFlags.bHeadStuckInCollision = true;
                m_nPedFlags.bHitSteepSlope = true;
            }
            else
            {
                mag2d = CMaths::Sqrt(vecNormal.x * vecNormal.x + vecNormal.y * vecNormal.y);
                if (mag2d != 0.0f)
                {
                    vecNormal.x /= mag2d;
                    vecNormal.y /= mag2d;
                }
            }

            vecNormal.Normalise();
            aColPoints[i].SetNormal(vecNormal);

            if (g_surfaceInfos.IsSteepSlope(aColPoints[i].GetSurfaceTypeB()))
                m_nPedFlags.bHitSteepSlope = true;
        }
    }

    if (vecHitHead_LegNormal.z < 1.0f)
    {
        aColPoints[nNoOfCollisions].GetNormal().x = vecHitHead_LegNormal.x;
        aColPoints[nNoOfCollisions].GetNormal().y = vecHitHead_LegNormal.y;
        aColPoints[nNoOfCollisions].GetNormal().z = 0.0f;
        aColPoints[nNoOfCollisions].GetNormal().Normalise();

        aColPoints[nNoOfCollisions].m_vecPosition = GetPosition() - 0.35f * aColPoints[nNoOfCollisions].GetNormal();
        nNoOfCollisions++;
        m_nPedFlags.bHitSteepSlope = true;
    }

    if (nNoOfCollisions > 0 || aLegLineRatios[0] < 1.0f)
    {
        AddCollisionRecord(pEntity);
        if (!pEntity->GetIsTypeBuilding())
            ((CPhysical*)pEntity)->AddCollisionRecord(this);

        if (nNoOfCollisions > 0 && (pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()))
            SetHasHitWall(true);
    }

    return nNoOfCollisions;
}

static void particleProduceFootSplash(CPed* ThePed, const CVector& Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == false)
        return;

    CVector vec = Position - TheCamera.GetPosition();
    vec.z = 0.0f;
    if (vec.MagnitudeSqr() > 10.0f * 10.0f)
        return;

    const float SPLASH_RADIUS = 0.1f;

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

    for (int32 i = 0; i < ParticleCount; i++)
    {
        CVector pos = Position;
        pos.x += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);
        pos.y += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);

        rw::V3d zeroVec = {0.0f, 0.0f, 0.0f};
        CVector speed = ThePed->GetMatrix().GetForward() * 1.5f;

        g_fx.m_fxSysSplash->AddParticle((rw::V3d*)&pos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        g_fx.m_fxSysSplash->AddParticle((rw::V3d*)&pos, (rw::V3d*)&speed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
    }
}

static void particleProduceFootDust(CPed* ThePed, const CVector& Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == false)
        return;

    CVector vec = Position - TheCamera.GetPosition();
    vec.z = 0.0f;
    if (vec.MagnitudeSqr() > 10.0f * 10.0f)
        return;

    const float FOOTDUST_VAR_POS = 0.1f;
    const float FOOTDUST_VAR_SPEED = 0.15f;

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

    if (g_surfaceInfos.ProducesFootDust(ThePed->m_LastMaterialToHaveBeenStandingOn))
    {
        for (int32 i = 0; i < ParticleCount; i++)
        {
            CVector pos = Position;
            pos.x += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);
            pos.y += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);

            CVector speed;
            speed.x = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
            speed.y = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
            speed.z = 0.0f;

            g_fx.m_fxSysSmoke2->AddParticle((rw::V3d*)&pos, (rw::V3d*)&speed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void CPed::DoFootLanded(bool left, bool doWobble)
{
    if (!m_nPedFlags.bCalledPreRender || m_nFlags.bDontUpdateHierarchy)
        return;

    CVector vec;

    if (left)
        GetBonePosition((rw::V3d&)vec, BONETAG_L_FOOT, false);
    else
        GetBonePosition((rw::V3d&)vec, BONETAG_R_FOOT, false);

    {
        const CVector vecFwd = GetMatrix().GetForward();
        const CVector vecRgt = GetMatrix().GetRight();
        vec.z -= 0.1f;
        vec += 0.2f * vecFwd;

        if (m_nPedFlags.bDoBloodyFootprints)
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f, vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 200, 0, 0, 4.0f, 3000,
                                         1.0f);
            if (m_nTimeOfDeath > 20)
                m_nTimeOfDeath -= 20;
            else
            {
                m_nTimeOfDeath = 0;
                m_nPedFlags.bDoBloodyFootprints = false;
            }
        }

        if (g_surfaceInfos.LeavesFootsteps(m_LastMaterialToHaveBeenStandingOn) && (TheCamera.GetPosition() - GetPosition()).Magnitude2D() < 10.0f)
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowPedTex, &vec, vecFwd.x * -0.26f, vecFwd.y * -0.26f, vecRgt.x * -0.1f, vecRgt.y * -0.1f, 120, 250, 250, 50, 4.0f,
                                         IsPlayer() ? 5000 : 2000, 1.0f);
        }

        if (CWeather::Rain > 0.1f && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() && CGame::currArea == AREA_MAIN_MAP)
        {
            particleProduceFootSplash(this, vec, 0.15f, 4);
        }

        particleProduceFootDust(this, vec, 0.0f, 4);
    }

    if (doWobble)
    {
        m_wobble = TWOPI;
        m_wobbleSpeed = 0.4f + 20.0f * (m_vecCurrentVelocity.x * m_vecCurrentVelocity.x + m_vecCurrentVelocity.y * m_vecCurrentVelocity.y);
    }

    if (m_nPhysicalFlags.bIsInWater)
    {
        CVector pedPos = GetPosition();
        float waterHeight;
        // the height was used unset where no water was found
        if (CWaterLevel::GetWaterLevel(pedPos.x, pedPos.y, pedPos.z + 1.5f, &waterHeight, true, NULL) && pedPos.z - 0.4f > waterHeight)
        {
            CVector ripplePos = pedPos + m_vecMoveSpeed * CTimer::GetTimeStep() * 2.0f;
            ripplePos.z = waterHeight;
            g_fx.TriggerFootSplash(ripplePos);

            m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW, 0, 0);
        }
    }
    else if (g_surfaceInfos.IsShallowWater(m_LastMaterialToHaveBeenStandingOn))
    {
        CVector footPos = vec;
        static const float yOffset = -0.2f;
        static const float zOffset = 0.3f;
        footPos.z += zOffset;
        footPos += GetForward() * yOffset;
        g_fx.TriggerFootSplash(footPos);

        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW, 0, 0);
    }
}

void CPed::PlayFootSteps()
{
    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pRwObject);
    CAnimBlendAssociation* pWalk = NULL;
    float partialBlend = 0.0f;
    float walkcycleBlend = 0.0f;

    bool doWobble = false;
    int32 animId = pAnim->GetAnimId();
    if (animId == ANIM_STD_WALK || animId == ANIM_STD_RUN || animId == ANIM_STD_RUNFAST)
        doWobble = true;

    bool bThisPedIsSkater = (m_pPedStats == CPedStats::GetPedStatInfo(PEDSTAT_SKATER));

    // counted down in 30 fps frames, so the trail lasts as at 30 fps
    if (m_nPedFlags.bDoBloodyFootprints && m_nTimeOfDeath > 0 && m_nTimeOfDeath < 300)
    {
        m_nTimeOfDeath -= MIN(m_nTimeOfDeath, CTimer::GetTicks30());
        if (m_nTimeOfDeath == 0)
            m_nPedFlags.bDoBloodyFootprints = false;
    }

    if (!m_nPedFlags.bIsStanding)
        return;

    while (pAnim)
    {
        // the user flags: USER1 marks a walk cycle, USER3 an animation not counted as a partial
        if (pAnim->IsFlagSet(ABA_FLAG_USER1))
        {
            pWalk = pAnim;
            walkcycleBlend += pAnim->GetBlendAmount();
        }
        else if (!pAnim->IsFlagSet(ABA_FLAG_USER3) && pAnim->GetAnimId() != ANIM_MELEE_IDLE && (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) || !m_nPedFlags.bIsDucking))
        {
            partialBlend += pAnim->GetBlendAmount();
        }

        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }

    if (pWalk != NULL && walkcycleBlend > 0.5f && partialBlend < 1.0f)
    {
        float leftFootLanded = pWalk->GetTotalTime() * (1.0f / 15.0f);
        float rightFootLanded = pWalk->GetTotalTime() * 0.5f + leftFootLanded;

        if (m_nPedFlags.bIsDucking)
        {
            leftFootLanded += 0.2f;
            rightFootLanded += 0.2f;
        }

        if (bThisPedIsSkater)
        {
            CVector vec;
            float leftFootDown;

            if (pWalk->GetAnimId() == ANIM_STD_WALK)
                leftFootDown = 8.0f / 15.0f;
            else
                leftFootDown = 5.0f / 15.0f;

            float fVolume;
            switch (g_surfaceInfos.GetAdhesionGroup(m_LastMaterialToHaveBeenStandingOn))
            {
                case ADHESION_GROUP_LOOSE:
                    if (CGeneral::GetRandomNumber() & 127)
                        m_extractedVelocity *= 0.5f;
                    fVolume = 0.5f;
                    break;
                case ADHESION_GROUP_SAND:
                    fVolume = 0.0f;
                    if (CGeneral::GetRandomNumber() & 63)
                        m_extractedVelocity *= 0.2f;
                    break;
                case ADHESION_GROUP_WET:
                    fVolume = 0.0f;
                    m_extractedVelocity *= 0.3f;
                    break;
                default:
                    fVolume = 1.0f;
                    break;
            }

            if (fVolume > 0.0f)
            {
                if (pWalk->GetCurrentTime() > 0.0f && pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= 0.0f)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_LEFT, 20.0f * CMaths::Log10(fVolume), fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
                else if (fVolume > 0.2f && pWalk->GetCurrentTime() > leftFootDown && pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= leftFootDown)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_RIGHT, 20.0f * CMaths::Log10(fVolume), fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
            }
        }
        else
        {
            if (pWalk->GetCurrentTime() >= leftFootLanded && pWalk->GetCurrentTime() - pWalk->GetTimeStep() < leftFootLanded)
            {
                float fVolumeOffsetdB = 0.0f, fRelativeFrequency;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                        case PEDMOVE_RUN:
                            fVolumeOffsetdB = -6.0f;
                            fRelativeFrequency = 1.1f;
                            break;
                        case PEDMOVE_SPRINT:
                            fRelativeFrequency = 1.2f;
                            break;
                        default:
                            fVolumeOffsetdB = -12.0f;
                            fRelativeFrequency = 0.9f;
                            break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, fVolumeOffsetdB, fRelativeFrequency, NULL, 0, 0, 0);

                DoFootLanded(true, doWobble);
            }
            else if (pWalk->GetCurrentTime() >= rightFootLanded && pWalk->GetCurrentTime() - pWalk->GetTimeStep() < rightFootLanded)
            {
                float fVolumeOffsetdB = 0.0f, fRelativeFrequency;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                        case PEDMOVE_RUN:
                            fVolumeOffsetdB = -6.0f;
                            fRelativeFrequency = 1.1f;
                            break;
                        case PEDMOVE_SPRINT:
                            fRelativeFrequency = 1.2f;
                            break;
                        default:
                            fVolumeOffsetdB = -12.0f;
                            fRelativeFrequency = 0.9f;
                            break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_RIGHT, fVolumeOffsetdB, fRelativeFrequency, NULL, 0, 0, 0);

                DoFootLanded(false, doWobble);
            }
        }
    }

    if (m_nPedFlags.bIsLanding)
    {
        CTask* taskPtr;
        taskPtr = GetPedIntelligence()->GetTaskActiveSimplest();
        if (taskPtr->GetTaskType() == CTaskTypes::TASK_SIMPLE_LAND)
        {
            if (((CTaskSimpleLand*)taskPtr)->RightFootLanded())
                DoFootLanded(false, true);
            else if (((CTaskSimpleLand*)taskPtr)->LeftFootLanded())
                DoFootLanded(true, true);
        }
    }
}

int32 CPed::GetLocalDirection(const CVector2D& dir)
{
    float theta = CMaths::ATan2(-dir.x, dir.y);

    float angle = theta - m_fCurrentHeading;

    angle += PI / 4.0f;

    while (angle < 0.0f)
        angle += TWOPI;

    int32 quadrant = angle / HALFPI;

    while (quadrant > 3)
        quadrant -= 4;

    return quadrant;
}

bool CPed::IsPedInControl()
{
    if (m_nPedFlags.bIsInTheAir || m_nPedFlags.bIsLanding)
        return false;

    if (!IsAlive())
        return false;

    return true;
}

bool CPed::IsPedShootable()
{
    if (m_nPedState <= PED_STATES_CAN_SHOOT)
        return true;
    return false;
}

bool CPed::CanStrafeOrMouseControl()
{
    if (m_nPedState == PED_IDLE || m_nPedState == PED_FLEE_ENTITY || m_nPedState == PED_FLEE_POSITION || m_nPedState == PED_NONE || m_nPedState == PED_AIMGUN ||
        m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT || m_nPedState == PED_JUMP || m_nPedState == PED_ANSWER_MOBILE)
        return true;
    return false;
}

bool CPed::CanBeDeleted()
{
    if (m_nPedFlags.bInVehicle)
        return false;

    switch (CharCreatedBy)
    {
        case RANDOM_CHAR:
            return true;
        case MISSION_CHAR:
            return false;
    }
    return true;
}

bool CPed::CanBeDeletedEvenInVehicle()
{
    switch (CharCreatedBy)
    {
        case RANDOM_CHAR:
            return true;
        case MISSION_CHAR:
            return false;
        default:
            return true;
    }
}

void CPed::AddWeaponModel(int32 weaponId)
{
    if (weaponId == -1)
        return;

    if (GetWeapon()->m_bDontPlaceInHand)
        return;

    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pWeaponClump)
        RemoveWeaponModel(-1);

    m_pWeaponClump = (rw::Clump*)pModelInfo->CreateInstance();

    if (m_pWeaponClump)
        m_pWeaponFlashFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "gunflash");
    else
        m_pWeaponFlashFrame = NULL;

    pModelInfo->AddRef();

    WeaponModelInHand = weaponId;

    if (IsPlayer())
    {
        CWeapon* pWeapon = GetWeapon();
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV && weaponId == MODEL_MOLOTOV)
        {
            if (pWeapon->m_pWeaponFxSys == NULL)
            {
                rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)GetRwObject());
                int32 boneId = pHierarchy->getIndex(BONETAG_R_HAND);
                rw::Matrix* pPedHandMat = &pHierarchy->matrices[boneId];

                CVector offsetPos(0.0f, 0.0f, 0.0f);

                pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                if (pWeapon->m_pWeaponFxSys)
                {
                    pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                    pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                    pWeapon->m_pWeaponFxSys->Play();
                }
            }
        }
    }
}

void CPed::RemoveWeaponModel(int32 weaponId)
{
    if (IsPlayer())
    {
        CWeapon* pWeapon = GetWeapon();
        if (pWeapon->m_pWeaponFxSys)
        {
            g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
            pWeapon->m_pWeaponFxSys = NULL;
        }
    }

    if (m_pWeaponClump)
    {
        if (weaponId == -1 || CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump) == CModelInfo::GetModelInfo(weaponId))
        {
            CClumpModelInfo* pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump);
            pModelInfo->RemoveRef();

            if (IsClumpSkinned(m_pWeaponClump))
                FORLIST(lnk, m_pWeaponClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;

            m_pWeaponClump->destroy();
            m_pWeaponClump = NULL;
            m_pWeaponFlashFrame = NULL;
        }
    }

    WeaponModelInHand = -1;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendAmount2 = 0;
}

void CPed::AddGogglesModel(int32 weaponId, bool* pbEffectFlag)
{
    if (weaponId == -1)
        return;

    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pGogglesClump)
        RemoveGogglesModel();

    m_pGogglesClump = (rw::Clump*)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    m_pbGogglesEffect = pbEffectFlag;
    if (pbEffectFlag)
        *pbEffectFlag = true;
}

void CPed::RemoveGogglesModel()
{
    if (m_pGogglesClump)
    {
        CClumpModelInfo* pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pGogglesClump);
        pModelInfo->RemoveRef();

        if (IsClumpSkinned(m_pGogglesClump))
            FORLIST(lnk, m_pGogglesClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;

        m_pGogglesClump->destroy();
        m_pGogglesClump = NULL;

        if (m_pbGogglesEffect)
        {
            *m_pbGogglesEffect = false;
            m_pbGogglesEffect = NULL;
        }
    }
}

void CPed::PutOnGoggles()
{
    CWeapon* pWeapon;
    CWeaponInfo* pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, WEAPONSKILL_STD);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon && (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED || pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION))
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), WEAPONSKILL_STD)->GetModelId();

        // only the local player's goggles change the screen, not every ped's
        bool* pbEffect = nullptr;
        if (this == FindPlayerPed())
            pbEffect = pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED ? &CPostEffects::m_bInfraredVision : &CPostEffects::m_bNightVision;
        AddGogglesModel(modelId, pbEffect);

        pWeapon->m_bDontPlaceInHand = true;

        if (pWeapon == GetWeapon())
            RemoveWeaponModel(modelId);
    }
}

void CPed::TakeOffGoggles()
{
    CWeapon* pWeapon;
    CWeaponInfo* pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, WEAPONSKILL_STD);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon && (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED || pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION))
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), WEAPONSKILL_STD)->GetModelId();

        RemoveGogglesModel();

        pWeapon->m_bDontPlaceInHand = false;

        if (pWeapon == GetWeapon())
            AddWeaponModel(modelId);
    }
}

void CPed::RequestDelayedWeapon()
{
    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
        return;

    int32 id = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, WEAPONSKILL_STD)->GetModelId();
    int32 id2 = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, WEAPONSKILL_STD)->GetModelId2();

    if (id != -1)
        CStreaming::RequestModel(id, STRFLAG_FORCE_LOAD);
    if (id2 != -1)
        CStreaming::RequestModel(id2, STRFLAG_FORCE_LOAD);

    if ((id == -1 || CStreaming::HasModelLoaded(id)) && (id2 == -1 || CStreaming::HasModelLoaded(id2)))
    {
        GiveWeapon(m_eDelayedWeapon, m_delayedAmmo, true);
        m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

void CPed::GiveDelayedWeapon(eWeaponType weaponType, uint32 ammo)
{
    if (!IsPlayer())
    {
        CTaskSimpleHoldEntity* pTask = GetPedIntelligence()->GetTaskHold(false);

        if (pTask && pTask->GetEntityBeingHeld() && pTask->GetBoneId() == PED_HANDR)
        {
            DropEntityThatThisPedIsHolding(true);
        }
    }

    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eDelayedWeapon = weaponType;
        m_delayedAmmo = ammo;
        RequestDelayedWeapon();
    }
}

// the ammo is signed (sa-mp's GivePlayerWeapon passes a negative amount to take ammo away) and the sum is
// kept in 0..WEAPON_MAX_AMMO; the original only capped the top, so a negative or wrapped total jammed the weapon
static int32 AddAmmoClamped(int32 total, uint32 ammoQuantity)
{
    int64 sum = (int64)total + (int32)ammoQuantity;
    return (int32)CLAMP(sum, (int64)0, (int64)WEAPON_MAX_AMMO);
}

int32 CPed::GiveWeapon(eWeaponType weaponType, uint32 ammoQuantity, bool GenerateOldWeaponPickup)
{
    int32 nSlot = GetWeaponSlot(weaponType);

    if (nSlot < 0 || nSlot >= NUM_WEAPON_SLOTS)
        return -1;

    if (m_WeaponSlots[nSlot].m_eWeaponType == weaponType)
    {
        // a gift (flowers, a cane...) the ped already holds isn't topped up
        if (nSlot == WEAPONSLOT_TYPE_GIFT)
            return WEAPONSLOT_TYPE_GIFT;

        m_WeaponSlots[nSlot].m_nAmmoTotal = AddAmmoClamped(m_WeaponSlots[nSlot].m_nAmmoTotal, ammoQuantity);
        m_WeaponSlots[nSlot].Reload(this);

        if (m_WeaponSlots[nSlot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[nSlot].m_nAmmoTotal > 0)
            m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;
    }
    else
    {
        if (m_WeaponSlots[nSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        {
            if (CWeapon::WeaponGroupSharesAmmo(nSlot))
                ammoQuantity = (uint32)AddAmmoClamped(m_WeaponSlots[nSlot].m_nAmmoTotal, ammoQuantity);

            RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(m_WeaponSlots[nSlot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId());

            if (GetWeaponSlot(weaponType) == GetWeaponSlot(WEAPONTYPE_INFRARED))
                RemoveGogglesModel();

            m_WeaponSlots[nSlot].Shutdown();
        }

        m_WeaponSlots[nSlot].Initialise(weaponType, ammoQuantity, this);

        if (nSlot == m_nCurrentWeapon && !m_nPedFlags.bInVehicle)
            AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }

    if (m_WeaponSlots[nSlot].m_eState != WEAPONSTATE_OUT_OF_AMMO)
        m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;

    return nSlot;
}

int32 CPed::GetWeaponSlot(eWeaponType weaponType)
{
    return CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
}

void CPed::SetCurrentWeapon(int weaponSlot)
{
    if (weaponSlot == -1)
        return;

    if (m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType != WEAPONTYPE_UNARMED)
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType, WEAPONSKILL_STD)->GetModelId());

    m_nCurrentWeapon = weaponSlot;

    if (GetPlayerData())
        GetPlayerData()->m_nChosenWeapon = weaponSlot;

    if (m_WeaponSlots[weaponSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
}

void CPed::SetCurrentWeapon(eWeaponType weaponType)
{
    int weaponSlot;

    weaponSlot = GetWeaponSlot(weaponType);
    SetCurrentWeapon(weaponSlot);
}

void CPed::GrantAmmo(eWeaponType weaponType, uint32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal = AddAmmoClamped(m_WeaponSlots[slot].m_nAmmoTotal, ammoQuantity);

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::SetAmmo(eWeaponType weaponType, uint32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal = ammoQuantity;
        m_WeaponSlots[slot].m_nAmmoTotal = MIN(m_WeaponSlots[slot].m_nAmmoTotal, WEAPON_MAX_AMMO);

        m_WeaponSlots[slot].m_nAmmoInClip = MIN(m_WeaponSlots[slot].m_nAmmoTotal, m_WeaponSlots[slot].m_nAmmoInClip);

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::ClearWeapon(eWeaponType weaponType)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        if (m_WeaponSlots[slot].GetWeaponType() == weaponType)
        {
            if (m_nCurrentWeapon == slot)
                SetCurrentWeapon(WEAPONTYPE_UNARMED);

            m_WeaponSlots[slot].Shutdown();

            if (weaponType == WEAPONTYPE_NIGHTVISION || weaponType == WEAPONTYPE_INFRARED)
                RemoveGogglesModel();
        }
    }
}

void CPed::ClearWeapons()
{
    int16 i;

    RemoveWeaponModel(-1);
    RemoveGogglesModel();

    for (i = 0; i < NUM_WEAPON_SLOTS; i++)
        m_WeaponSlots[i].Shutdown();

    SetCurrentWeapon(WEAPONTYPE_UNARMED);
}

// nVehicleType: 1 from the jet pack (CTaskSimpleJetPack), 0 from cars and the scripts
void CPed::RemoveWeaponWhenEnteringVehicle(int32 nVehicleType)
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = true;

    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        return;

    int32 nDoDrivebySlot = WEAPONTYPE_UNIDENTIFIED;

    // no player info test: remote players have none, and any player may do drive-bys
    if (IsPlayer())
    {
        if ((m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MICRO_UZI || m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_TEC9 ||
             (nVehicleType != 1 && m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MP5)) &&
            m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal > 0)
        {
            nDoDrivebySlot = WEAPONSLOT_TYPE_SMG;
        }
        // original bug: a sawn-off in the shotgun slot picks the handgun slot
        else if (nVehicleType == 1 && m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_eWeaponType == WEAPONTYPE_SAWNOFF_SHOTGUN && m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_nAmmoTotal > 0)
            nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
        else if (nVehicleType == 1 && m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_eWeaponType == WEAPONTYPE_PISTOL && m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_nAmmoTotal > 0)
            nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
    }

    if (nDoDrivebySlot != WEAPONTYPE_UNIDENTIFIED)
    {
        if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
            m_eStoredWeapon = GetWeapon()->GetWeaponType();

        SetCurrentWeapon(m_WeaponSlots[nDoDrivebySlot].m_eWeaponType);
    }
    else
    {
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
}

void CPed::ReplaceWeaponWhenExitingVehicle()
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = false;

    if (IsPlayer())
    {
        if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        {
            SetCurrentWeapon(m_eStoredWeapon);
            m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
        }
        else
        {
            AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
        }
    }
    else
    {
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
}

void CPed::RemoveWeaponForScriptedCutscene()
{
    m_eStoredWeapon = GetWeapon()->GetWeaponType();
    SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
}

void CPed::ReplaceWeaponForScriptedCutscene()
{
    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
    {
        SetCurrentWeapon(m_eStoredWeapon);
        m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

bool CPed::DoGunFlash(int32 nDuration, bool bLHand)
{
    if (!m_pWeaponClump || !m_pWeaponFlashFrame)
        return false;

    if (bLHand)
    {
        m_nGunFlashBlendAmount2 = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate2 = m_sGunFlashBlendStart / nDuration;
    }
    else
    {
        m_nGunFlashBlendAmount = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate = m_sGunFlashBlendStart / nDuration;
    }

    {
        float fAngle = CGeneral::GetRandomNumberInRange(-360.0f, 360.0f);
        rw::Matrix* pFlashMatrix = (&m_pWeaponFlashFrame->matrix);

        pFlashMatrix->rotate(&CPedIK::XaxisIK, fAngle, rw::COMBINEPRECONCAT);
    }

    return true;
}

void CPed::SetGunFlashAlpha(bool bLHand)
{
    int16 nBlend = bLHand ? m_nGunFlashBlendAmount2 : m_nGunFlashBlendAmount;

    if (m_pWeaponFlashFrame && (m_nGunFlashBlendAmount >= 0 || m_nGunFlashBlendAmount2 >= 0))
    {
        rw::Atomic* pFlashAtomic = (rw::Atomic*)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            static const int32 FLASH_BLEND_MULT = 350;
            int32 nAlpha = CMaths::Min(255.0f, nBlend * FLASH_BLEND_MULT / m_sGunFlashBlendStart);

            if (nBlend <= 0)
                nAlpha = 0;

            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, nAlpha);

            pFlashAtomic->setFlags(rw::Atomic::RENDER);
        }

        if (!bLHand && m_nGunFlashBlendAmount == 0)
            m_nGunFlashBlendAmount = -1;
        else if (bLHand && m_nGunFlashBlendAmount2 == 0)
            m_nGunFlashBlendAmount2 = -1;
    }
}

void CPed::ResetGunFlashAlpha()
{
    if (m_pWeaponFlashFrame)
    {
        rw::Atomic* pFlashAtomic = (rw::Atomic*)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            pFlashAtomic->setFlags(0);
            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, 0);
        }
    }
}

int8 CPed::GetWeaponSkill()
{
    return GetWeaponSkill(GetWeapon()->GetWeaponType());
}

int8 CPed::GetWeaponSkill(eWeaponType weaponType)
{
    if (weaponType >= WEAPONTYPE_PISTOL && weaponType <= WEAPONTYPE_TEC9)
    {
        if (IsPlayer())
        {
            int32 nWeaponStatIndex = CWeaponInfo::GetSkillStatIndex(weaponType);
            float fStat;
            // sa-mp: a remote player's are full till the server sends them
            if (!GetPedWeaponSkillStat(this, nWeaponStatIndex, &fStat))
                fStat = IsRemotePlayer() ? 999.0f : CStats::GetStatValue(nWeaponStatIndex);

            if (fStat >= CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_PRO))
                return WEAPONSKILL_PRO;
            else if (fStat >= CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_STD))
                return WEAPONSKILL_STD;
            else
                return WEAPONSKILL_POOR;
        }
        else if (weaponType == WEAPONTYPE_PISTOL && m_nPedType == PEDTYPE_COP)
        {
            return WEAPONSKILL_SPECIAL;
        }
        else
        {
            return m_nWeaponSkill;
        }
    }

    return WEAPONSKILL_STD;
}

float CPed::GetBikeRidingSkill()
{
    float fBikeSkill = 0.0f;
    if (GetPlayerData())
        fBikeSkill = CMaths::Min(1.0f, CStats::GetStatValue(BIKE_SKILL) / BIKE_RIDING_SKILL_LIMIT);
    else
        fBikeSkill = 1.0f;
    return fBikeSkill;
}

void CPed::ShoulderBoneRotation(rw::Clump* pClump)
{
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    rw::Matrix* pMatrix;
    int32 nBone;
    const int32 rotationOrder = 21;
    // halves the shoulders' x rotation while set
    static const bool bPlayerShoulderRotation = true;
    float rx, ry, rz;
    rw::Matrix* pMatrix2;

    nBone = pHierarchy->getIndex(BONETAG_L_BREAST);
    pMatrix = &pHierarchy->matrices[nBone];
    nBone = pHierarchy->getIndex(BONETAG_L_UPPERARM);
    pMatrix2 = &pHierarchy->matrices[nBone];
    *pMatrix = *pMatrix2;

    CMatrix mat(pMatrix, false);

    nBone = pHierarchy->getIndex(BONETAG_L_CLAVICLE);
    pMatrix = &pHierarchy->matrices[nBone];
    CMatrix pedMat(pMatrix, false);
    CMatrix invPedMat(Invert(pedMat));

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    if (bPlayerShoulderRotation)
        rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();

    nBone = pHierarchy->getIndex(BONETAG_R_BREAST);
    pMatrix = &pHierarchy->matrices[nBone];
    nBone = pHierarchy->getIndex(BONETAG_R_UPPERARM);
    pMatrix2 = &pHierarchy->matrices[nBone];
    *pMatrix = *pMatrix2;

    mat.Attach(pMatrix, false);

    nBone = pHierarchy->getIndex(BONETAG_R_CLAVICLE);
    pMatrix = &pHierarchy->matrices[nBone];
    pedMat.Attach(pMatrix, false);
    invPedMat = Invert(pedMat);

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    if (bPlayerShoulderRotation)
        rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();
}

void CPed::PreRender()
{
    ZoneScopedN("CPed::PreRender");
    if (!DoesRenderAndPreRenderThroughVehicle())
        PreRenderAfterTest();
}

void CPed::PreRenderAfterTest()
{
    ZoneScopedN("CPed::PreRenderAfterTest");
    // it came on the screen since its pose was made, with a part of the bones
    if (!m_nFlags.bOffscreen && m_pRwObject && IsClumpSkinned((rw::Clump*)m_pRwObject))
        RpAnimBlendClumpUpdateAnimations((rw::Clump*)m_pRwObject);
    if (GetPedIntelligence()->GetTaskSwim())
    {
        GetPedIntelligence()->GetTaskSwim()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (GetPedIntelligence()->GetTaskJetPack())
    {
        GetPedIntelligence()->GetTaskJetPack()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }

    if (GetPedIntelligence()->GetTaskInAir())
    {
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH) || (!IsPlayer() && m_ik.GetSlopeAngle() != 0.0f))
    {
        m_ik.PitchForSlope();
    }

    m_nPedFlags.bCalledPreRender = true;

    UpdateRpHAnim();

    if (!CTimer::bSkipProcessThisFrame)
    {
        if (m_pWeaponClump && GetPlayerData() && GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
        {
            rw::Frame* pBarrelFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "minigun2");
            if (pBarrelFrame)
            {
                float fAddAngle = RADTODEG(CTimer::GetTimeStep() * GetPlayerData()->m_fGunSpinSpeed);
                pBarrelFrame->matrix.rotate(&CPedIK::XaxisIK, fAddAngle, rw::COMBINEPRECONCAT);
            }
        }
    }

    // ray traced shadows replace the real-time and blob ones
    if (m_nFlags.bIsVisible && CTimeCycle::GetShadowStrength() != 0 && !AreRtShadowsEnabled())
    {
        bool enteringCar = false;
        bool leavingCar = false;
        CTaskComplexEnterCarAsDriver* pTaskEnterCar = NULL;

        if (m_nPedFlags.bInVehicle)
        {
            if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
                leavingCar = true;
            else if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR))
                leavingCar = true;
        }
        else
        {
            pTaskEnterCar = (CTaskComplexEnterCarAsDriver*)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pTaskEnterCar)
                enteringCar = true;
        }

        bool shouldUseRealTimeShadow = g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH || (g_fx.GetFxQuality() == FX_QUALITY_HIGH && this == FindPlayerPed());
        bool realTimeShadowFailed = false;

        if (shouldUseRealTimeShadow)
        {
            CVector shadowPos;
            GetBonePosition(shadowPos, BONETAG_ROOT, false);

            float distSqr = (shadowPos.x - TheCamera.GetPosition().x) * (shadowPos.x - TheCamera.GetPosition().x) +
                            (shadowPos.y - TheCamera.GetPosition().y) * (shadowPos.y - TheCamera.GetPosition().y);

            if (distSqr <= MAX_DISTANCE_PED_SHADOWS_SQR)
            {
                bool shadowAllowed = true;

                if (!m_nPhysicalFlags.bIsInWater)
                {
                    if (m_nPedFlags.bInVehicle)
                    {
                        shadowAllowed = false;
                        if (m_pMyVehicle && (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX || m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                             m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
                            shadowAllowed = true;
                    }

                    if (enteringCar)
                    {
                        shadowAllowed = false;
                        CVehicle* pTargetVehicle = pTaskEnterCar->GetTargetVehicle();
                        if (pTargetVehicle && (pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BMX || pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                               pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
                            shadowAllowed = true;
                    }

                    CVector vecTorsoPos;
                    GetBonePosition(vecTorsoPos, BONETAG_SPINE1, false);
                    if (!IsAlive() || vecTorsoPos.z < GetPosition().z - 0.2f)
                    {
                        if (m_nPedFlags.bIsDucking)
                            shadowAllowed = true;
                        else
                            shadowAllowed = false;
                    }

                    if (shadowAllowed)
                    {
                        g_realTimeShadowMan.DoShadowThisFrame(this);
                        if (m_pRealTimeShadow == NULL)
                            realTimeShadowFailed = true;
                    }
                }
            }
        }

        if (!shouldUseRealTimeShadow || realTimeShadowFailed)
        {
            if (!m_nPedFlags.bInVehicle || leavingCar)
            {
                CShadows::StoreShadowForPedObject(this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue], CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue], CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
            }
        }
    }

    // MODEL_NULL (peds.ide's `null`): the player's (CJ's) skinned model
    if (GetModelIndex() == MODEL_NULL)
    {
        ShoulderBoneRotation((rw::Clump*)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);
    rw::Matrix* pMatrix;
    int32 nBone;

    bool bWindyDay = false, bOnBike = false;
    float fWindMod = 1.0f;
    if (IsPlayer() && CWindModifiers::FindWindModifier(GetPosition(), &fWindMod, &fWindMod) && !CCullZones::PlayerNoRain())
        bWindyDay = true;

    if (m_nPedState == PED_DRIVING && m_pMyVehicle &&
        (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         // silentpatch: on the quad as well
         (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && (m_pMyVehicle->IsOpenTopCar() || m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))))
        bOnBike = true;

    // a vest or bare torso doesn't flap in the wind
    if (GetPlayerData() && (GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("vest") ||
                            GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("torso")))
    {
        bOnBike = false;
        bWindyDay = false;
    }

    if (bWindyDay || bOnBike)
    {
        float fForwardSpeed = 0.0f;
        if (bOnBike)
            fForwardSpeed = DotProduct(m_pMyVehicle->m_vecMoveSpeed, m_pMyVehicle->GetMatrix().GetForward());

        if (bWindyDay && CMaths::Abs(fWindMod - 1.0f) > fForwardSpeed)
            fForwardSpeed = CMaths::Abs(fWindMod - 1.0f);

        rw::V3d vecScale;
        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);

        nBone = pHierarchy->getIndex(BONETAG_NECK);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        nBone = pHierarchy->getIndex(BONETAG_L_CLAVICLE);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_CLAVICLE);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);

        if (bOnBike || !GetPedIntelligence()->GetTaskJetPack())
        {
            nBone = pHierarchy->getIndex(BONETAG_SPINE1);
            pMatrix = &pHierarchy->matrices[nBone];
            pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);
        }

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        nBone = pHierarchy->getIndex(BONETAG_L_UPPERARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_UPPERARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);
    }

    // 2: the head (m_nLimbRemoveIndex)
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == 2)
    {
        nBone = pHierarchy->getIndex(BONETAG_HEAD);
        pMatrix = &pHierarchy->matrices[nBone];
        {
            CVector vZero(0.0f, 0.0f, 0.0f);
            pMatrix->scale(&vZero, rw::COMBINEPRECONCAT);
            // fix: a skin can miss these three
            for (int32 nFaceBone : {BONETAG_JAW, BONETAG_L_BROW, BONETAG_R_BROW})
            {
                nBone = pHierarchy->getIndex(nFaceBone);
                if (nBone >= 0)
                    pHierarchy->matrices[nBone].scale(&vZero, rw::COMBINEPRECONCAT);
            }
        }
    }

    rw::V3d axis = {0.0f, 0.0f, 1.0f};
    float angleWobble;
    // nothing writes it
    static const float wobbleDepth = 5.0f;

    if (m_wobble > 0.0f)
    {
        angleWobble = CMaths::Sin(m_wobble) * -wobbleDepth;
        m_wobble -= m_wobbleSpeed * CTimer::GetTimeStep();

        if (!IsPlayer())
        {
            nBone = pHierarchy->getIndex(BONETAG_L_BREAST);
            pMatrix = &pHierarchy->matrices[nBone];
            pMatrix->rotate(&axis, angleWobble, rw::COMBINEPRECONCAT);

            nBone = pHierarchy->getIndex(BONETAG_R_BREAST);
            pMatrix = &pHierarchy->matrices[nBone];
            pMatrix->rotate(&axis, angleWobble, rw::COMBINEPRECONCAT);
        }

        nBone = pHierarchy->getIndex(BONETAG_BELLY);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, angleWobble, rw::COMBINEPRECONCAT);
    }

    if (CWeather::Earthquake > 0.0f)
    {
        float EQuake = CGeneral::GetRandomNumberInRange(-CWeather::Earthquake, CWeather::Earthquake);
        EQuake *= 0.0025f;

        nBone = pHierarchy->getIndex(BONETAG_L_CALF);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_CALF);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_L_FOREARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_FOREARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_L_UPPERARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_UPPERARM);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_L_FOOT);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_FOOT);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_L_HAND);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_R_HAND);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);

        nBone = pHierarchy->getIndex(BONETAG_HEAD);
        pMatrix = &pHierarchy->matrices[nBone];
        pMatrix->rotate(&axis, EQuake, rw::COMBINEPOSTCONCAT);
    }

    // bleed from the neck four ticks in eight once the head is off
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == 2 && GetPedState() != PED_DEAD && !m_nPedFlags.bIsDyingStuck && CTimer::GetTicks30() && (CTimer::m_FrameCounter30 & 7) > 3)
    {
        nBone = pHierarchy->getIndex(BONETAG_HEAD);
        pMatrix = &pHierarchy->matrices[nBone];

        CVector pos(pMatrix->pos);
        CVector vel = 0.6f * GetMatrix().GetUp();

        g_fx.AddBlood(pos, vel, 16, m_lightingFromCollision);
    }

    if (CTimer::GetTicks30() && CWeather::Rain > 0.3f && TheCamera.SoundDistUp > 15.0f && !m_nPedFlags.bInVehicle && CGame::currArea == AREA_MAIN_MAP && GetPosition().z < 900.0f &&
        !CCullZones::CamNoRain())
    {
        const float CAM_DISTANCE_NOT_VISIBLE = 25.0f;

        float fCamDistance = (TheCamera.GetPosition() - GetPosition()).Magnitude();

        if (fCamDistance < CAM_DISTANCE_NOT_VISIBLE)
        {
            CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((rw::Clump*)m_pRwObject);
            CColModel* pColModel = pModelInfo->GetHitColModel();

            bool bDisplaySplashes = TRUE;

            CVector playerSpeed = FindPlayerSpeed();

            if ((ABS(playerSpeed.x) > 0.05f) || (ABS(playerSpeed.y) > 0.05f))
                bDisplaySplashes = FALSE;
            else if (m_nPedState == PED_FALL || m_nPedState == PED_DIE || m_nPedState == PED_DEAD || m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT)
                bDisplaySplashes = FALSE;
            else if (!IsPedHeadAbovePos(0.3f))
                bDisplaySplashes = FALSE;
            else if (RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_IDLE_TIRED))
                bDisplaySplashes = FALSE;

            CCollisionData* pColData = pColModel->GetCollisionData();
            int32 numSpheres = pColData->m_nNoOfSpheres;

            if (bDisplaySplashes)
            {
                CVector pos;
                CVector vel;

                for (int32 i = 0; i < numSpheres; i++)
                {
                    CColSphere* sphere = &pColData->m_pSphereArray[i];

                    switch (sphere->m_data.m_nPieceType)
                    {
                        case PED_SPHERE_UPPERARM_L:
                        case PED_SPHERE_UPPERARM_R:
                        case PED_SPHERE_HEAD:
                        {
                            const float SPREAD_RADIUS = 0.08f;

                            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.01f, 0.0f, 0.03f);

                            pos = sphere->m_vecCentre;
                            pos.x += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                            pos.y += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                            pos.z += sphere->m_fRadius * 0.75f;

                            vel = playerSpeed * 50.0f;

                            g_fx.m_fxSysSplash->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                            break;
                        }
                    }
                }
            }
        }
    }

    if (CTimer::GetTicks30() && GetPlayerData() && GetPlayerData()->m_wetness > 0 && GetPlayerData()->m_waterCoverPerc < 30)
    {
        FxPrtMult_c fxMultsDrip(1.0f, 1.0f, 1.0f, 0.2f, 0.15f, 0.0f, 0.1f);

        CVector pos = GetPosition();
        pos.x += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.y += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.z += CGeneral::GetRandomNumberInRange(-0.8f, 0.2f);

        CVector vel(0.0f, 0.0f, 0.0f);

        fxMultsDrip.m_alpha *= GetPlayerData()->m_wetness / 100.0f;

        g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsDrip, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
    }

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
        m_lightingFromCollision = m_pMyVehicle->m_lightingFromCollision;
}

void CPed::Render()
{
    uint32 alphaTestRef = 1;
    if (IsPlayer())
    {
        alphaTestRef = rw::GetRenderState(rw::ALPHATESTREF);
        rw::SetRenderState(rw::ALPHATESTREF, 1);
    }

    if (m_nPedFlags.bDontRender)
        return;

    if (!m_nFlags.bIsVisible && (!CMirrors::bRenderingReflection || CMirrors::TypeOfMirror == CMirrors::MIRTYPE_FLOOR))
        return;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle && !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) &&
        !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP))
    {
        if (!m_nPedFlags.bRenderPedInCar)
            return;

        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && !IsPlayer())
        {
            float distToCameraSqr = (TheCamera.GetPosition() - GetPosition()).MagnitudeSqr();
            if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (distToCameraSqr > (40.0f * TheCamera.LODDistMultiplier) * (40.0f * TheCamera.LODDistMultiplier))
                    return;
            }
            else if (distToCameraSqr > (25.0f * TheCamera.LODDistMultiplier) * (25.0f * TheCamera.LODDistMultiplier))
            {
                return;
            }
        }
    }

    if (CPostEffects::IsVisionFXActive())
    {
        CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects(this);
        CPostEffects::NightVisionSetLights();
        CEntity::Render();
        CPostEffects::InfraredVisionRestoreLightsForHeatObjects();
    }
    else
    {
        CEntity::Render();
    }

    bool bRenderWeapon = true;
    if (GetPlayerData())
    {
        if (GetPlayerData()->m_bRenderWeapon == false)
            bRenderWeapon = false;
    }

    if (m_pWeaponClump && bRenderWeapon && (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()))
    {
        CVisibilityPlugins::AddWeaponPedForPC(this);

        if (m_nGunFlashBlendAmount > 0 || m_nGunFlashBlendAmount2 > 0)
            ResetGunFlashAlpha();
    }

    if (PlaceGoggles())
        m_pGogglesClump->render();

    if (GetPedIntelligence()->GetTaskJetPack())
        GetPedIntelligence()->GetTaskJetPack()->RenderJetPack(this);

    m_nPedFlags.bHasBeenRendered = true;

    if (IsPlayer())
        rw::SetRenderState(rw::ALPHATESTREF, alphaTestRef);
}

// the goggles on the ped's head, null when it has none
rw::Clump* CPed::PlaceGoggles()
{
    if (!m_pGogglesClump)
        return NULL;
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);
    rw::Matrix* pNodeMatrix = &pHierarchy->matrices[pHierarchy->getIndex(BONETAG_HEAD)];
    rw::Frame* pGogglesFrame = m_pGogglesClump->getFrame();
    rw::Matrix* pGogglesMatrix = &pGogglesFrame->matrix;
    *pGogglesMatrix = *pNodeMatrix;
    CVector vec(0.0f, 0.084f, 0.0f);
    rw::V3d::transformPoints((rw::V3d*)&vec, (rw::V3d*)&vec, 1, pNodeMatrix);
    pGogglesMatrix->pos = *(rw::V3d*)&vec;
    pGogglesFrame->updateObjects();
    return m_pGogglesClump;
}

// the weapon in the ped's right hand, or the second pistol in the left one, null when it has none
rw::Clump* CPed::PlaceWeapon(bool bLeftHand)
{
    if (!m_pWeaponClump)
        return NULL;
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);
    if (!pHierarchy)
        return NULL;
    bool bParachute = GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE;
    int32 index = pHierarchy->getIndex(bLeftHand ? BONETAG_L_HAND : bParachute ? BONETAG_SPINE1 : BONETAG_R_HAND);
    if (index < 0)
        return NULL;
    rw::Frame* pWeaponFrame = m_pWeaponClump->getFrame();
    rw::Matrix* pWeaponMatrix = &pWeaponFrame->matrix;
    *pWeaponMatrix = pHierarchy->matrices[index];
    if (bLeftHand)
    {
        static const rw::V3d axis = {1.0f, 0.0f, 0.0f};
        static const rw::V3d trans = {0.04f, -0.05f, 0.0f};
        pWeaponMatrix->rotate(&axis, 180.0f, rw::COMBINEPRECONCAT);
        pWeaponMatrix->translate(&trans, rw::COMBINEPRECONCAT);
    }
    else if (bParachute)
    {
        static const rw::V3d parachuteOffset = {0.1f, -0.15f, 0.0f};
        pWeaponMatrix->translate(&parachuteOffset, rw::COMBINEPRECONCAT);
        pWeaponMatrix->rotate(&CPedIK::YaxisIK, 90.0f, rw::COMBINEPRECONCAT);
    }
    pWeaponFrame->updateObjects();
    return m_pWeaponClump;
}

void CPed::SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol)
{
    if (pPhysical->GetIsTypeVehicle() && m_nPedFlags.bKnockedOffBike && m_pMyVehicle == pPhysical)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        if (!m_nPedFlags.bKnockedUpIntoAir || m_nPedFlags.bKnockedOffBike)
            m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pAttachToEntity && pPhysical->m_pAttachToEntity)
    {
        bSkipTestEntirely = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
    {
        if (pPhysical->m_nPhysicalFlags.bInfiniteMass || pPhysical->m_nPhysicalFlags.bDoorHitEndStop)
            bForceBuildingCol = true;
        else if (bDoingShift)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bHangingPhysics || pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject* pObject = (CObject*)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        else if (pObject->GetModelIndex() == MODEL_GRENADE && pObject->GetMatrix().GetTranslate().z < GetMatrix().GetTranslate().z)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        else if ((pObject->m_pObjectInfo->m_fUprootLimit > 0.0f || pPhysical->m_nPhysicalFlags.bInfiniteMass) && CMaths::Abs(pPhysical->m_vecMoveSpeed.x) < 0.001f &&
                 CMaths::Abs(pPhysical->m_vecMoveSpeed.y) < 0.001f && CMaths::Abs(pPhysical->m_vecMoveSpeed.z) < 0.001f)
        {
            bForceBuildingCol = true;
        }
        else if (pPhysical->GetIsStuck())
        {
            bForceBuildingCol = true;
        }
    }
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCTIGER || pPhysical->GetModelIndex() == MODEL_RCCAM)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }

    if (IsPlayer() && GetPedIntelligence()->GetTaskClimb())
        m_nPhysicalFlags.bSkipLineCol = true;
}

uint8 CPed::SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;

    // a remote player steps like any other ped, the local player's extra sub steps are there to stop our own
    // ped tunnelling through walls, a remote one is put back by its sync anyway and paid them every collision pass
    bool bPlayerSteps = GetPlayerData() && !IsRemotePlayer();

    if (m_pAttachToEntity == NULL && (bPlayerSteps || m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep() >= 0.3f * 0.3f))
    {
        float fStepDist = m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep();

        if (bPlayerSteps)
        {
            if (m_pGroundPhysical)
                nNumChecks = MAX(4.0f, CMaths::Ceil(2.0f * fStepDist / 0.3f));
            else
                nNumChecks = MAX(2.0f, CMaths::Ceil(fStepDist / 0.3f));
        }
        else
            nNumChecks = (uint8)CMaths::Ceil(1.5f * fStepDist / 0.3f);

        if (!GetPlayerData())
            m_fElasticity *= 2.0f;
    }

    return nNumChecks;
}

void CPed::SetLookTimer(uint32 nTime)
{
    if (CTimer::GetTimeInMilliseconds() > m_nLookTimer)
        m_nLookTimer = CTimer::GetTimeInMilliseconds() + nTime;
}

void CPed::ClearLook()
{
    ClearLookFlag();
}

void CPed::Teleport(CVector NewCoors, bool bClearOrientation)
{
    if (IsPlayer())
    {
        GetPedIntelligence()->FlushImmediately(true);
    }
    else
    {
        if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
            GetPedIntelligence()->FlushImmediately(true);
    }

    CWorld::Remove(this);
    SetPosition(NewCoors);
    SetIsStanding(false);
    CLEAR_REFERENCE(m_pDamageEntity);
    m_pDamageEntity = NULL;
    CWorld::Add(this);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);
}

bool CPed::IsPlayer() const
{
    if (GetPedType() == PEDTYPE_PLAYER1)
        return true;
    return false;
}

// ours, made in CWorld::Players' slots below the remote players'. known from the ped's constructor on
bool CPed::IsLocalPlayer() const
{
    return IsPlayer() && m_pPlayerData < &CWorld::Players[FIRST_REMOTE_PLAYER_SLOT].PlayerPedData;
}

// sa-mp: a player ped placed by another client's sync
bool CPed::IsRemotePlayer() const
{
    return IsPlayer() && !IsLocalPlayer();
}

SPlayerAim CPed::GetAim() const
{
    return IsRemotePlayer() ? ((CRemotePlayerPed*)this)->m_aim : SPlayerAim::FromCamera();
}

void CPed::SetWeaponCamMode(int16 nMode)
{
    if (IsRemotePlayer())
        ((CRemotePlayerPed*)this)->m_aim.nWeaponMode = nMode;
    else
        TheCamera.SetNewPlayerWeaponMode(nMode, 0, 0);
}

void CPed::ClearWeaponCamMode()
{
    if (IsRemotePlayer())
        ((CRemotePlayerPed*)this)->m_aim.nWeaponMode = CCam::MODE_NONE;
    else
        TheCamera.ClearPlayerWeaponMode();
}

bool IsPedPointerValid(CPed* pPed)
{
    if (!IsPedPointerValid_NotInWorld(pPed))
        return false;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return IsEntityPointerValid(pPed->m_pMyVehicle);

    return pPed->m_listEntryInfo.GetHeadPtr() || pPed == FindPlayerPed();
}

bool IsPedPointerValid_NotInWorld(CPed* pPed)
{
    return CPools::GetPedPool().IsValidPtr(pPed);
}

bool CPed::IsPointerValid()
{
    int32 Index;

    // GetIndex gives the handle (slot << 8 | reference)
    Index = CPools::GetPedPool().GetIndex(this) >> POOL_INDEX_SHIFT;

    if (Index < 0 || Index >= NUM_PEDS)
        return false;

    if (m_listEntryInfo.GetHeadPtr() == NULL && this != FindPlayerPed())
        return false;

    return true;
}

void CPed::SetPedPositionInCar()
{
    CVector vecLocalSeatPosition;
    CVector vecFinalPosition;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_pMyVehicle->GetModelIndex());

    CMatrix Matrix(m_pMyVehicle->GetMatrix());
    CMatrix Matrix2;

    if (this == m_pMyVehicle->pDriver)
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT && m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;

        if (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
            vecLocalSeatPosition.z -= CMaths::Abs(((CBmx*)m_pMyVehicle)->m_fControlJump) * 0.001f;
    }
    else if (this == m_pMyVehicle->pPassengers[0])
    {
        if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }
    else if (this == m_pMyVehicle->pPassengers[1])
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else if (this == m_pMyVehicle->pPassengers[2])
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
    }
    else
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }

    if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)m_pMyVehicle)->CalculateLeanMatrix();
        Matrix = ((CBike*)m_pMyVehicle)->m_LeanMatrix;
    }
    else if (m_pMyVehicle->GetModelIndex() == MODEL_COMBINE)
    {
        float fChassisZPos = 0.0f;
        if (((CAutomobile*)m_pMyVehicle)->m_aCarNodes[1])
        {
            Matrix2.Attach((&(((CAutomobile*)m_pMyVehicle)->m_aCarNodes[1])->matrix), false);
            fChassisZPos = Matrix2.GetTranslate().z;
            Matrix2.Detach();
        }

        Matrix2.SetTranslate(0.0f, 0.0f, -fChassisZPos);
        Matrix2.RotateY(((CAutomobile*)m_pMyVehicle)->GunOrientation);
        Matrix2.Translate(0.0f, 0.0f, fChassisZPos);
        Matrix *= Matrix2;
    }

    vecFinalPosition = Multiply3x3(Matrix, vecLocalSeatPosition);
    Matrix.GetTranslate().x += vecFinalPosition.x;
    Matrix.GetTranslate().y += vecFinalPosition.y;
    Matrix.GetTranslate().z += vecFinalPosition.z;
    Matrix2.SetUnity();

    // the van's rear passengers sit sideways, facing out to either side
    if (m_pMyVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_VAN)
    {
        if (this == m_pMyVehicle->pPassengers[1])
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() - HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(-HALFPI);
            Matrix2.Translate(0.0f, 0.6f, 0.0f);
            Matrix *= Matrix2;
        }
        else if (this == m_pMyVehicle->pPassengers[2])
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() + HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(HALFPI);
            Matrix *= Matrix2;
        }
        else
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading();
        }
    }
    else
    {
        m_fCurrentHeading = m_pMyVehicle->GetHeading();
    }

    m_fDesiredHeading = m_fCurrentHeading;
    SetMatrix(Matrix);
}

void CPed::RestoreHeadingRate()
{
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;
}

void CPed::RestoreHeadingRateCB(CAnimBlendAssociation* pAnim, void* pData)
{
    ((CPed*)pData)->m_fHeadingChangeRate = ((CPed*)pData)->m_pPedStats->m_fMaxHeadingChange;
}

void CPed::FlagToDestroyWhenNextProcessed()
{
    m_nFlags.bRemoveFromWorld = true;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
    {
        if (m_pMyVehicle->pDriver == this)
        {
            if (m_pMyVehicle->pDriver)
                CLEAN_UP_REFERENCE(m_pMyVehicle->pDriver, (CEntity**)&m_pMyVehicle->pDriver);
            m_pMyVehicle->pDriver = NULL;

            if (IsPlayer() && m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                m_pMyVehicle->SetStatus(STATUS_ABANDONED);
        }
        else
        {
            m_pMyVehicle->RemovePassenger(this);
        }

        m_nPedFlags.bInVehicle = false;

        if (IsVehiclePointerValid(m_pMyVehicle))
        {
            CLEAR_REFERENCE(m_pMyVehicle);
        }
        m_pMyVehicle = NULL;

        SetPedState(PED_DEAD);
    }
}

void CPed::SetRadioStation()
{
    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsPlayer() && m_pMyVehicle && m_pMyVehicle->pDriver == this)
    {
        if (CGeneral::GetRandomTrueFalse())
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetFirstRadioStation();
        else
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetSecondRadioStation();
    }
}

CEntity* CPed::AttachPedToEntity(CEntity* pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, eWeaponType nWeaponType)
{
    if (!pEnt)
        return NULL;

    if (m_nPedFlags.bInVehicle)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGISTER_REFERENCE(m_pAttachToEntity, &m_pAttachToEntity);

    m_vecAttachOffset = vecPos;
    m_nAttachLookDirn = nHeading;
    m_fAttachHeadingLimit = fHeadingLimit;

    if (IsPlayer())
        m_nFlags.bUsesCollision = false;
    else if (pEnt->GetIsTypeVehicle())
        m_pNOCollisionVehicle = pEnt;

    if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eStoredWeapon = GetWeapon()->GetWeaponType();
        m_nOriginalWeaponAmmo = GetWeapon()->GetWeaponAmmoTotal();
    }

    if (IsPlayer())
    {
        if (nWeaponType != WEAPONTYPE_UNARMED)
            GiveWeapon(nWeaponType, 30000, true);
        GetPlayerData()->m_nChosenWeapon = nWeaponType;
        ((CPlayerPed*)this)->MakeChangesForNewWeapon(nWeaponType);

        if (nWeaponType == WEAPONTYPE_CAMERA)
        {
            SetWeaponCamMode(CCam::MODE_CAMERA);
        }
        else if (pEnt->GetModelIndex() == MODEL_POOLCUE && !CWeaponInfo::GetWeaponInfo(nWeaponType, WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
        {
            SetWeaponCamMode(CCam::MODE_AIMWEAPON_ATTACHED);
            GetPlayerData()->m_bFreeAiming = true;
        }
        else
        {
            SetWeaponCamMode(CCam::MODE_HELICANNON_1STPERSON);
        }

        SetPedState(PED_SNIPER_MODE);
    }
    else
    {
        GiveWeapon(nWeaponType, 30000, true);
        SetCurrentWeapon(nWeaponType);
    }

    PositionAttachedPed();

    return pEnt;
}

void CPed::DettachPedFromEntity()
{
    CEntity* pTempEnt = m_pAttachToEntity;
    m_pAttachToEntity = NULL;

    if (GetPedState() == PED_DIE)
    {
        m_pNOCollisionVehicle = pTempEnt;
        ApplyMoveForce(-4.0f * pTempEnt->GetMatrix().GetForward() + CVector(0.0f, 0.0f, 4.0f));
        SetIsStanding(false);
    }
    else if (GetPedState() == PED_DEAD)
    {
        return;
    }
    else
    {
        CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);

        m_nFlags.bUsesCollision = true;

        if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        {
            GetWeapon()->SetWeaponAmmoInClip(0);
            GetWeapon()->SetWeaponAmmoTotal(0);
            SetCurrentWeapon(m_eStoredWeapon);
            GetWeapon()->SetWeaponAmmoTotal(m_nOriginalWeaponAmmo);
            m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
        }

        if (IsPlayer())
            ((CPlayerPed*)this)->ClearWeaponTarget();
    }
}

void CPed::PositionAttachedPed()
{
    if (!m_pAttachToEntity)
        return;

    CMatrix newMatrix, Matrix2;
    CVector vecAttachOffset;

    if (m_pAttachToEntity->GetModelIndex() == MODEL_FIRELA && ((CAutomobile*)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_B] && m_vecAttachOffset.z < -900.0f)
    {
        newMatrix.Attach((((CAutomobile*)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_B])->getLTM(), false);
        newMatrix.Detach();
        vecAttachOffset = m_vecAttachOffset;
        vecAttachOffset.z += 1000.0f;
    }
    else
    {
        newMatrix = m_pAttachToEntity->GetMatrix();
        vecAttachOffset = m_vecAttachOffset;
    }

    CVector vecFinalPosition = Multiply3x3(newMatrix, vecAttachOffset) + newMatrix.GetTranslate();
    newMatrix.tx = vecFinalPosition.x;
    newMatrix.ty = vecFinalPosition.y;
    newMatrix.tz = vecFinalPosition.z;

    float fEntHeading = CMaths::ATan2(-newMatrix.GetForward().x, newMatrix.GetForward().y);

    if (!IsPlayer())
    {
        float fAttachedHeading = fEntHeading;
        switch (m_nAttachLookDirn)
        {
            case 0:
                break;
            case 1:
                fAttachedHeading += HALFPI;
                break;
            case 2:
                fAttachedHeading += PI;
                break;
            case 3:
                fAttachedHeading -= HALFPI;
                break;
        }

        fAttachedHeading = CMaths::LimitRadianAngle(fAttachedHeading);
        m_fCurrentHeading = CMaths::LimitRadianAngle(m_fCurrentHeading);

        float fHeadingDiff = m_fCurrentHeading - fAttachedHeading;

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (fHeadingDiff > m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading + m_fAttachHeadingLimit;
        else if (fHeadingDiff < -m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading - m_fAttachHeadingLimit;

        m_fCurrentHeading = CMaths::LimitRadianAngle(m_fCurrentHeading);
    }

    Matrix2.SetRotateZ(m_fCurrentHeading - fEntHeading);
    newMatrix *= Matrix2;

    SetMatrix(newMatrix);

    if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
    {
        m_vecMoveSpeed = ((CPhysical*)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecTurnSpeed = ((CPhysical*)m_pAttachToEntity)->m_vecTurnSpeed;
    }

    m_pGroundPhysical = NULL;
    SetIsStanding(true);
}

bool CPed::IsAlive() const
{
    return m_nPedState != PED_DIE && m_nPedState != PED_DEAD;
}

// fix: a skin can miss a bone, the jaw most likely. The head stands in for it, and the root for that
static int32 GetBoneIndex(rw::HAnimHierarchy* pHierarchy, uint32 boneTag)
{
    int32 bone = pHierarchy->getIndex(boneTag);
    if (bone < 0)
        bone = pHierarchy->getIndex(BONETAG_HEAD);
    return MAX(bone, 0);
}

void CPed::GetBonePosition(rw::V3d& posn, uint32 boneTag, bool bCalledFromCamera)
{
    rw::HAnimHierarchy* pHierarchy;
    int32 bone;
    rw::Matrix* pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector*)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);
    if (pHierarchy == NULL)
    {
        *(CVector*)&posn = GetPosition();
        return;
    }

    bone = GetBoneIndex(pHierarchy, boneTag);

    pMatrix = &pHierarchy->matrices[bone];

    posn = *(&pMatrix->pos);
}

void CPed::GetTransformedBonePosition(rw::V3d& posn, uint32 boneTag, bool bCalledFromCamera)
{
    rw::HAnimHierarchy* pHierarchy;
    int32 bone;
    rw::Matrix* pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector*)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);

    bone = GetBoneIndex(pHierarchy, boneTag);

    pMatrix = &pHierarchy->matrices[bone];

    rw::V3d::transformPoints(&posn, &posn, 1, pMatrix);
}

CTaskSimpleHoldEntity* CPed::GetHoldingTask()
{
    CTaskSimpleHoldEntity* pTask = (CTaskSimpleHoldEntity*)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
    if (pTask == NULL)
    {
        pTask = (CTaskSimpleHoldEntity*)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY);
        if (pTask == NULL)
            pTask = (CTaskSimpleHoldEntity*)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY);
    }
    return pTask;
}

CEntity* CPed::GetEntityThatThisPedIsHolding()
{
    CTask* pTask = GetHoldingTask();
    CEntity* pEntityBeingHeld = NULL;

    if (pTask)
    {
        pEntityBeingHeld = ((CTaskSimpleHoldEntity*)pTask)->GetEntityBeingHeld();
    }
    else
    {
        pTask = GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY);
        if (pTask)
            pEntityBeingHeld = ((CTaskComplexGoPickUpEntity*)pTask)->GetEntityBeingHeld();
    }

    return pEntityBeingHeld;
}

void CPed::DropEntityThatThisPedIsHolding(bool deleteObj)
{
    CTaskSimpleHoldEntity* pTaskHold = GetHoldingTask();
    CEntity* pEntityBeingHeld;

    if (pTaskHold)
    {
        pEntityBeingHeld = pTaskHold->GetEntityBeingHeld();
        pTaskHold->DropEntity(this, true);

        if (pEntityBeingHeld && deleteObj)
        {
            if (!(pEntityBeingHeld->GetIsTypeObject() && ((CObject*)pEntityBeingHeld)->ObjectCreatedBy == MISSION_OBJECT))
            {
                pEntityBeingHeld->DeleteRwObject();
                CWorld::Remove(pEntityBeingHeld);
                delete pEntityBeingHeld;
            }
        }
    }
}

void CPed::SetPedState(const ePedState pedState)
{
    if (pedState == PED_DEAD || pedState == PED_DIE)
    {
        if (m_nPedFlags.bClearRadarBlipOnDeath)
            CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));
    }

    m_nPedState = pedState;
}

int16 CPed::Say(uint16 Phrase, uint32 StartTimeDelay, float Probability, bool bOverideSilence, bool bForceAudible, bool bFrontEnd)
{
    if (Phrase != 0)
        return m_PedSpeechAudioEntity.AddSayEvent(AUDIO_EVENT_SPEECH_PED, Phrase, StartTimeDelay, Probability, bForceAudible, bFrontEnd);

    return -1;
}

bool CPed::OurPedCanSeeThisEntity(CEntity* pEntity, bool bForTargetingPurposes)
{
    float fDotProduct;
    CVector2D vec2DTargetEntity;
    CVector vecMyPos, vecTargetPos;

    vec2DTargetEntity.x = pEntity->GetPosition().x - GetPosition().x;
    vec2DTargetEntity.y = pEntity->GetPosition().y - GetPosition().y;

    fDotProduct = vec2DTargetEntity.x * m_pMat->GetForward().x + vec2DTargetEntity.y * m_pMat->GetForward().y;

    if (bForTargetingPurposes || (fDotProduct >= 0.0f) && vec2DTargetEntity.Magnitude() < 40.0f)
    {
        CColPoint colPoint;
        CEntity* pHitEntity;

        vecMyPos = GetPosition();
        vecMyPos.z += 1.0f;

        vecTargetPos = pEntity->GetPosition();
        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            vecTargetPos.z += 1.0f;
        }

        if (bForTargetingPurposes)
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, true, false, false, false, true))
                return false;
        }
        else
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, false, false, false, false, false))
                return false;
        }

        return true;
    }

    return false;
}

CEntity* CPed::AttachPedToBike(CEntity* pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, float fVerticalLimit, eWeaponType nWeaponType)
{
    if (!AttachPedToEntity(pEnt, vecPos, nHeading, fHeadingLimit, nWeaponType))
        return NULL;

    m_fAttachVerticalLimit = fVerticalLimit;

    return pEnt;
}
