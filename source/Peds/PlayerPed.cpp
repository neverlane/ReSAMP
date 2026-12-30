#include "PlayerPed.h"

#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/RemotePlayer.h"
#include "../Renderer/Draw.h"
#include "../Renderer/MBlur.h"
#include "../Renderer/Sprite.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponEffects.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/World.h"
#include "Clothes/Clothes.h"
#include "Events/EventTypes.h"
#include "Events/Events.h"
#include "Input/Pad.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PedParachute.h"
#include "PlayerSlots.h"
#include "Stats.h"
#include "Tasks/Task.h"
#include "Tasks/TaskAttack.h"
#include "Tasks/TaskBasic.h"
#include "Tasks/TaskPlayer.h"
#include "Tasks/TaskSecondary.h"
#include "Tasks/TaskTypes.h"

#include <tracy/Tracy.hpp>

bool CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText;

static const float PLAYER_SPRINT_THRESHOLD = 5.0f;

struct SprintControlData
{
    float fTapAdd;
    float fHoldSub;
    float fReleaseSub;
    float fThreshhold;
    float fMaxLimit;
    float fEnergyRateStd;
    float fEnergyRateBashing;
    float fResultMult;
};

SprintControlData PLAYER_SPRINT_SET[4] = {
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 1.0f, 0.5f, 0.3f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 0.0f, 0.4f, 1.0f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 1.0f, 0.3f, 0.3f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 0.0f, 0.0f, 1.0f},
};

static const float CHAINGUN_SPINUP_RATE = 0.025f;
static const float CHAINGUN_SPINDOWN_RATE = 0.003f;
static const float CHAINGUN_SPIN_MAXSPEED = 0.45f;

CPlayerPed::CPlayerPed(int32 nPlayerInfoIndex) : CPed(PEDTYPE_PLAYER1)
{
    m_pPlayerData = &CWorld::Players[nPlayerInfoIndex].PlayerPedData;

    m_pPlayerData->AllocateData();

    SetModelIndex(0);
    SetInitialState();

    SetWeaponLockOnTarget(NULL);

    SetPedState(PED_IDLE);

    m_nMaxHealth = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH);
    m_nHealth = m_nMaxHealth;
    m_nExtraMeleeCombo = 15;
    m_nExtraMeleeComboFlags = 15;

    m_pMouseLockOnRecruitPed = NULL;
    m_iMouseLockOnRecruitTimer = 0;

    m_PedSpeechAudioEntity.Initialise(this);
}

CPlayerPed::~CPlayerPed()
{
    CPedParachute::Remove(this);
    if (GetPlayerData()->m_MeleeWeaponAnimReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferenced)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    }
    if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    }
}

CLocalPlayerPed::CLocalPlayerPed(int32 nPlayerInfoIndex) : CPlayerPed(nPlayerInfoIndex) {}

CRemotePlayerPed::CRemotePlayerPed(int32 nPlayerInfoIndex) : CPlayerPed(nPlayerInfoIndex), m_bTired(false) {}

SPlayerAim::SPlayerAim() :
    vecSource(0.0f, 0.0f, 0.0f), vecFront(0.0f, 1.0f, 0.0f), vecUp(0.0f, 0.0f, 1.0f), nMode(CCam::MODE_FOLLOWPED), nWeaponMode(CCam::MODE_NONE), nLookDirection(LOOKING_FORWARD),
    fOrientation(0.0f), fFOV(70.0f), fAspectRatio(4.0f / 3.0f)
{}

SPlayerAim SPlayerAim::FromCamera()
{
    const CCam& cam = TheCamera.Cams[TheCamera.ActiveCam];
    SPlayerAim aim;
    aim.vecSource = cam.Source;
    aim.vecFront = cam.Front;
    aim.vecUp = cam.Up;
    aim.nMode = cam.Mode;
    aim.nWeaponMode = TheCamera.PlayerWeaponMode.Mode;
    aim.nLookDirection = TheCamera.GetLookDirection();
    aim.fOrientation = TheCamera.Orientation;
    aim.fFOV = cam.FOV;
    aim.fAspectRatio = CDraw::GetAspectRatio();
    return aim;
}

bool SPlayerAim::IsMouse3rdPerson() const
{
    return CCamera::m_bUseMouse3rdPerson && nMode == CCam::MODE_FOLLOWPED;
}

bool SPlayerAim::Is1stPersonWeapon() const
{
    return nWeaponMode == CCam::MODE_SNIPER || nWeaponMode == CCam::MODE_M16_1STPERSON || nWeaponMode == CCam::MODE_ROCKETLAUNCHER || nWeaponMode == CCam::MODE_ROCKETLAUNCHER_HS ||
           nWeaponMode == CCam::MODE_HELICANNON_1STPERSON || nWeaponMode == CCam::MODE_CAMERA || nWeaponMode == CCam::MODE_AIMWEAPON_ATTACHED;
}

void CPlayerPed::SetupPlayerPed(int32 nPlayerNum)
{
    if (nPlayerNum >= FIRST_REMOTE_PLAYER_SLOT)
        CWorld::Players[nPlayerNum].pPed = new CRemotePlayerPed(nPlayerNum);
    else
        CWorld::Players[nPlayerNum].pPed = new CLocalPlayerPed(nPlayerNum);

    CWorld::Players[nPlayerNum].pPed->SetOrientation(0.0f, 0.0f, 0.0f);

    CWorld::Add(CWorld::Players[nPlayerNum].pPed);
    CWorld::Players[nPlayerNum].pPed->SetShootingAccuracy(100);
    CWorld::Players[nPlayerNum].PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
}

void CPlayerPed::RemovePlayerPed(int32 nPlayerNum)
{
    CPed* pPed = CWorld::Players[nPlayerNum].pPed;

    if (pPed == NULL)
        return;

    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
    {
        pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
        pPed->m_pMyVehicle->SetGasPedal(0.0f);
        pPed->m_pMyVehicle->SetBrakePedal(0.1f);
    }

    CWorld::Remove(CWorld::Players[nPlayerNum].pPed);
    delete CWorld::Players[nPlayerNum].pPed;
    CWorld::Players[nPlayerNum].pPed = NULL;
}

void CPlayerPed::DeactivatePlayerPed(int32 nPlayerNum)
{
    CWorld::Remove(CWorld::Players[nPlayerNum].pPed);
}

void CPlayerPed::ReactivatePlayerPed(int32 nPlayerNum)
{
    CWorld::Add(CWorld::Players[nPlayerNum].pPed);
}

void CPlayerPed::SetInitialState()
{
    // another player that spawns doesn't change our screen and time
    if (IsLocalPlayer())
    {
        CMBlur::ClearDrunkBlur();
        CTimer::SetTimeScale(1.0f);
    }

    SetUsesCollision(true);
    m_nPhysicalFlags.bDoGravity = true;

    ClearAimFlag();
    ClearLookFlag();

    m_nPedFlags.bRenderPedInCar = true;

    if (m_pFire)
        m_pFire->Extinguish();

    SetPedState(PED_IDLE);
    SetMoveState(PEDMOVE_STILL);

    m_nPedFlags.bIsDucking = false;
    m_nPedFlags.bDontRender = false;
    m_nPedFlags.bCanExitCar = true;

    GetPedIntelligence()->FlushIntelligence();

    RpAnimBlendClumpRemoveAllAssociations((rw::Clump*)m_pRwObject);

    GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);

    m_motionAnimGroup = ANIM_PLAYER_PED;
    m_nPedFlags.bIsPedDieAnimPlaying = false;
    if (GetPlayerData())
        GetPlayerData()->m_bAdrenaline = false;
    SetRealMoveAnim();
    m_pPedStats->m_nTemper = 50;

    if (m_pAttachToEntity && !m_nFlags.bUsesCollision)
        m_nFlags.bUsesCollision = true;
    m_pAttachToEntity = NULL;

    m_pPedIntelligence->AddTaskSecondaryFacialComplex(new CTaskComplexFacial());

    if (GetPlayerData())
        GetPlayerData()->SetInitialState();
}

CPad* CPlayerPed::GetPadFromPlayer()
{
    if (!IsPlayer())
        return NULL;
    return IsLocalPlayer() ? CPad::GetPad(0) : &((CRemotePlayerPed*)this)->m_Pad;
}

bool CPlayerPed::CanPlayerStartMission()
{
    if (CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
    {
        if (IsPedInControl() || GetPedState() == PED_DRIVING)
        {
            if (GetPedIntelligence()->GetNonTempTaskEventResponse() == NULL &&
                (GetPedIntelligence()->GetTaskPrimary() == NULL || GetPedIntelligence()->GetTaskPrimary()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE) &&
                GetPedIntelligence()->GetTaskSecondaryAttack() == NULL && IsAlive())
            {
                if (GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND))
                    return false;
                return true;
            }
        }
    }
    return false;
}

void CLocalPlayerPed::ProcessControl()
{
    ZoneScopedN("CLocalPlayerPed::ProcessControl");
    // sa-mp's ped process hook: cuffed / carry block buttons of our pad
    if (pNetGame)
        BlockInput(GetPadFromPlayer()->NewState);
    // native PLAYER_PARACHUTE, ahead of the physics as the script ran
    if (GetPadFromPlayer())
        CPedParachute::Update(this, GetPadFromPlayer());

    if (GetPlayerData()->m_nCarDangerCounter > 0)
        GetPlayerData()->m_nCarDangerCounter--;

    if (GetPlayerData()->m_nCarDangerCounter == 0)

        if (GetPlayerData()->m_bFadeDrunkenness)
        {
            if (GetPlayerData()->m_nDrunkenness - 1 <= 0)
            {
                GetPlayerData()->m_nDrunkenness = 0;
                CMBlur::ClearDrunkBlur();
                GetPlayerData()->m_bFadeDrunkenness = false;
            }
            else
                GetPlayerData()->m_nDrunkenness -= 1;
        }

    if (GetPlayerData()->m_nDrunkenness)
        CMBlur::SetDrunkBlur(GetPlayerData()->m_nDrunkenness / 255.0f);

    if (GetPlayerData()->m_bRequireHandleBreath)
        HandlePlayerBreath(false, 1.0f);
    GetPlayerData()->m_bRequireHandleBreath = true;

    CPed::ProcessControl();

    m_nPedFlags.bCheckColAboveHead = true;

    if (GetWasPostponed())
        return;

    CPad* pPad = GetPadFromPlayer();

    PruneReferences();

    ProcessMinigun(pPad);

    if (GetWeaponLockOnTarget())
    {
        Clear3rdPersonMouseTarget();

        CVector vecDrawTargetPos(0.0f, 0.0f, 0.0f);
        float targetHealth = 1.0f;
        if (GetWeaponLockOnTarget()->GetIsTypePed())
        {
            CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
            CPed* pTargetPed = (CPed*)GetWeaponLockOnTarget();

            targetHealth = pTargetPed->m_nHealth / pTargetPed->m_nMaxHealth;
            float fTargetHeadRange = pWeaponInfo->GetTargetHeadRange();

            if (pTargetPed->IsAlive() && CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_INSTANT_HIT &&
                (pTargetPed->GetPosition() - GetPosition()).MagnitudeSqr() < fTargetHeadRange * fTargetHeadRange)
            {
                GetPlayerData()->m_nTargetBone = BONETAG_HEAD;
                GetPlayerData()->m_vecTargetBoneOffset.x = 0.05f;
            }
            else
            {
                GetPlayerData()->m_nTargetBone = BONETAG_SPINE1;
                GetPlayerData()->m_vecTargetBoneOffset.x = 0.2f;
            }

            vecDrawTargetPos = GetPlayerData()->m_vecTargetBoneOffset;
            pTargetPed->GetTransformedBonePosition(vecDrawTargetPos, GetPlayerData()->m_nTargetBone, false);

            if (targetHealth > 0.0f && !pTargetPed->m_nPedFlags.bInVehicle && pTargetPed->GetMoveState() != PEDMOVE_STILL)
                vecDrawTargetPos += pTargetPed->m_vecMoveSpeed * CTimer::GetTimeStep();
            else if (pTargetPed->m_nPedFlags.bInVehicle && pTargetPed->m_pMyVehicle)
                vecDrawTargetPos += (pTargetPed->m_pMyVehicle->m_vecMoveSpeed + pTargetPed->m_pMyVehicle->m_vecTurnSpeed) * CTimer::GetTimeStep();
        }
        else if (GetWeaponLockOnTarget()->GetIsTypeVehicle())
        {
            CVehicle* pTargetVehicle = (CVehicle*)GetWeaponLockOnTarget();
            targetHealth = pTargetVehicle->m_nHealth / 1000.0f;
            vecDrawTargetPos = pTargetVehicle->GetPosition() + (pTargetVehicle->m_vecMoveSpeed + pTargetVehicle->m_vecTurnSpeed) * CTimer::GetTimeStep();
        }
        else if (GetWeaponLockOnTarget()->GetIsTypeObject())
        {
            CObject* pTargetObj = (CObject*)GetWeaponLockOnTarget();
            targetHealth = pTargetObj->m_fHealth / 1000.0f;
            vecDrawTargetPos = pTargetObj->GetPosition() + pTargetObj->m_vecMoveSpeed * CTimer::GetTimeStep();
        }
        else
        {
            vecDrawTargetPos = GetWeaponLockOnTarget()->GetPosition();
        }

        uint8 Red, Green, Blue;
        if (targetHealth > 0.0f)
        {
            if (targetHealth > 1.0f)
                targetHealth = 1.0f;
            Red = targetHealth * 0.0f + (1.0f - targetHealth) * 255.0f;
            Green = targetHealth * 255.0f + (1.0f - targetHealth) * 0.0f;
            Blue = targetHealth * 0.0f + (1.0f - targetHealth) * 0.0f;
        }
        else
            Red = Green = Blue = 0;

        const float dist = 1.0f - (vecDrawTargetPos - GetPosition()).Magnitude() / 50.0f;

        CWeaponEffects::MarkTarget(GetPedType(), vecDrawTargetPos, Red, Green, Blue, 255, dist, 0);
    }

    float fRecoverRate = 1.0f;
    switch (GetMoveState())
    {
        default:
            if (GetMoveState() == PEDMOVE_RUN || GetMoveState() == PEDMOVE_SPRINT)
            {
                if (GetMoveState() == PEDMOVE_RUN)
                    HandleSprintEnergy(false, 0.3f);
            }
            else
                HandleSprintEnergy(false, fRecoverRate);
            break;
        case PEDMOVE_NONE:
            if (m_nPedFlags.bInVehicle && m_pMyVehicle && m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_BMX)
                HandleSprintEnergy(false, fRecoverRate);
            break;
    }

    GetWeapon()->Update(this);

    if (GetPedState() == PED_DEAD)
    {
        ClearWeaponTarget();
        return;
    }
    if (GetPedState() == PED_DIE)
    {
        ClearWeaponTarget();
        return;
    }

    {
        // samp: no sniper/rocket dry-fire clicks

        if (pPad && IsPedShootable() && GetPedState() != PED_ANSWER_MOBILE)
            ProcessWeaponSwitch(pPad);

        ProcessAnimGroups();

        const SPlayerAim aim = GetAim();
        if (pPad && aim.nMode == CCam::MODE_FOLLOWPED && aim.nLookDirection == LOOKING_BEHIND)
        {
            m_nLookTimer = 0;
            float fCamHeading = CMaths::ATan2(-aim.vecFront.x, aim.vecFront.y);
            fCamHeading = CMaths::LimitRadianAngle(fCamHeading);

            float fAbsDiff = CMaths::Abs(fCamHeading - m_fCurrentHeading);

            if (GetPedState() != PED_ATTACK && fAbsDiff > (PI / 6.0f) && fAbsDiff < (PI * 11.0f / 6.0f))
            {
                if (fAbsDiff > (PI * 5.0f / 6.0f) && fAbsDiff < (PI * 7.0f / 6.0f))
                {
                    float fLimitAngle1 = CMaths::LimitRadianAngle(m_fCurrentHeading - (PI * 5.0f / 6.0f));
                    float fLimitAngle2 = CMaths::LimitRadianAngle(m_fCurrentHeading + (PI * 5.0f / 6.0f));

                    if (m_fLookHeading == 999999.0f || m_nPedFlags.bIsDucking)
                        fCamHeading = fLimitAngle1;
                    else if (CMaths::Abs(fLimitAngle1 - m_fLookHeading) < CMaths::Abs(fLimitAngle2 - m_fLookHeading))
                        fCamHeading = fLimitAngle1;
                    else
                        fCamHeading = fLimitAngle2;
                }

                SetLookFlag(fCamHeading, true, false);
                SetLookTimer(5.0f * CTimer::GetTimeElapsedInMilliseconds());
            }
            else
                ClearLookFlag();
        }

        if (GetMoveState() == PEDMOVE_SPRINT && m_nPedFlags.bIsLooking)
        {
            ClearLookFlag();
            SetLookTimer(250);
        }

        CVector2D vec2DMoveSpeed = CVector2D::ConvertTo2D(m_vecMoveSpeed);
        if (CMaths::Sqrt(vec2DMoveSpeed.y * vec2DMoveSpeed.y + vec2DMoveSpeed.x * vec2DMoveSpeed.x) < 0.1f)
        {
            if (GetPlayerData()->m_nStandStillTimer == 0)
                GetPlayerData()->m_nStandStillTimer = CTimer::GetTimeInMilliseconds() + 500;
            else if (CTimer::GetTimeInMilliseconds() > (uint32)GetPlayerData()->m_nStandStillTimer)
                GetPlayerData()->m_bStoppedMoving = true;
        }
        else
        {
            GetPlayerData()->m_nStandStillTimer = 0;
            GetPlayerData()->m_bStoppedMoving = false;
        }
    }

    if (GetPlayerData()->m_bDontAllowWeaponChange && IsPlayer())
    {
        if (!pPad || !pPad->GetTarget())
            GetPlayerData()->m_bDontAllowWeaponChange = false;
    }

    if (GetPedState() != PED_SNIPER_MODE && GetWeapon()->m_eState == WEAPONSTATE_FIRING)
        GetPlayerData()->m_LastTimeFiring = CTimer::GetTimeInMilliseconds();

    if (!m_nFlags.bIsVisible)
        UpdateRpHAnim();

    ProcessWaterCover();
}

// what a remote player is told by its sync isn't worked out here: its weapon, health, breath and tiredness
void CRemotePlayerPed::ProcessControl()
{
    ZoneScopedN("CRemotePlayerPed::ProcessControl");
    if (CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(this))
        pRemote->UpdatePedControl();
    // native PLAYER_PARACHUTE, ahead of the physics as the script ran
    CPedParachute::Update(this, &m_Pad);

    CPed::ProcessControl();

    m_nPedFlags.bCheckColAboveHead = true;

    if (GetWasPostponed())
        return;

    PruneReferences();
    ProcessMinigun(&m_Pad);
    GetWeapon()->Update(this);

    if (GetPedState() == PED_DEAD || GetPedState() == PED_DIE)
        return;

    if (IsPedShootable() && GetPedState() != PED_ANSWER_MOBILE)
        ProcessChosenWeapon();
    ProcessAnimGroups();

    if (GetMoveState() == PEDMOVE_SPRINT && m_nPedFlags.bIsLooking)
    {
        ClearLookFlag();
        SetLookTimer(250);
    }

    if (!m_nFlags.bIsVisible)
        UpdateRpHAnim();

    ProcessWaterCover();
}

void CPlayerPed::ProcessMinigun(CPad* pPad)
{
    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
    {
        CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_MINIGUN, WEAPONSKILL_STD);
        CAnimBlendAssociation* pAnim;
        if (GetPedIntelligence()->GetTaskUseGun() && (pAnim = GetPedIntelligence()->GetTaskUseGun()->GetAnim()) != NULL &&
            pAnim->GetCurrentTime() - pAnim->GetTimeStep() < pWeaponInfo->GetAnimLoopEnd(false))
        {
            if (GetPlayerData()->m_fGunSpinSpeed < CHAINGUN_SPIN_MAXSPEED)
            {
                GetPlayerData()->m_fGunSpinSpeed += CTimer::GetTimeStep() * CHAINGUN_SPINUP_RATE;
                if (GetPlayerData()->m_fGunSpinSpeed > CHAINGUN_SPIN_MAXSPEED)
                    GetPlayerData()->m_fGunSpinSpeed = CHAINGUN_SPIN_MAXSPEED;
            }

            if (pPad->GetWeapon(this) && GetWeapon()->m_nAmmoTotal > 0 && pAnim->GetCurrentTime() >= pWeaponInfo->GetAnimLoopStart(false))
                m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO);
            else
                m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO);
        }
        else if (GetPlayerData()->m_fGunSpinSpeed > 0.0f)
        {
            GetPlayerData()->m_fGunSpinSpeed -= CTimer::GetTimeStep() * CHAINGUN_SPINDOWN_RATE;
            if (GetPlayerData()->m_fGunSpinSpeed < 0.0f)
                GetPlayerData()->m_fGunSpinSpeed = 0.0f;
        }
    }
}

void CPlayerPed::ProcessWaterCover()
{
    if (m_nPhysicalFlags.bIsInWater)
    {
        CVector pedPos = GetPosition();
        if (CWaterLevel::GetWaterLevel(pedPos.x, pedPos.y, pedPos.z + 1.5f, &GetPlayerData()->m_waterHeight, true, NULL))
        {
            float playerHeightMin = pedPos.z + GetColModel().GetBoundBoxMin().z;
            float playerHeightMax = pedPos.z + GetColModel().GetBoundBoxMax().z;

            if (GetPlayerData()->m_waterHeight >= playerHeightMax)
                GetPlayerData()->m_waterCoverPerc = 100;
            else if (GetPlayerData()->m_waterHeight <= playerHeightMin)
                GetPlayerData()->m_waterCoverPerc = 0;
            else
                GetPlayerData()->m_waterCoverPerc = 100 * ((GetPlayerData()->m_waterHeight - playerHeightMin) / (playerHeightMax - playerHeightMin));
        }
        else
            m_nPhysicalFlags.bIsInWater = false;
    }
    else
        GetPlayerData()->m_waterCoverPerc = 0;
}

bool CPlayerPed::IsHidden() const
{
    return !m_nPedFlags.bInVehicle && GetLightingTotal() <= 0.05f;
}

void CPlayerPed::ReApplyMoveAnims()
{
    AnimationId moveAnims[] = {ANIM_STD_WALK, ANIM_STD_RUN, ANIM_STD_RUNFAST, ANIM_STD_IDLE, ANIM_STD_STARTWALK};
    CAnimBlendAssociation* pAnim;
    CAnimBlendStaticAssociation* pNeededAnim;

    for (int32 i = 0; i < 5; i++)
    {
        pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, moveAnims[i]);
        if (pAnim)
        {
            pNeededAnim = CAnimManager::GetAnimAssociation(m_motionAnimGroup, moveAnims[i]);
            if (pAnim->GetAnimHashKey() != pNeededAnim->GetAnimHashKey())
            {
                CAnimBlendAssociation* pNewAnim = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, moveAnims[i]);
                pNewAnim->SetBlendDelta(pAnim->GetBlendDelta());
                pNewAnim->SetBlendAmount(pAnim->GetBlendAmount());
                pAnim->SetBlendDelta(-1000.0f);
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
        }
    }
}

void CPlayerPed::SetRealMoveAnim()
{
    CAnimBlendAssociation* pWalk = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation* pRun = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_RUN);
    CAnimBlendAssociation* pSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_RUNFAST);
    CAnimBlendAssociation* pStartWalk = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_STARTWALK);
    CAnimBlendAssociation* pIdle = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_IDLE);
    CAnimBlendAssociation* pRunStop1 = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_RUNSTOP1);
    CAnimBlendAssociation* pRunStop2 = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_RUNSTOP2);
    CAnimBlendAssociation* pLeft = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_TURN_L);
    CAnimBlendAssociation* pRight = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_TURN_R);

    CAnimBlendAssociation* pIdleTired = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_STD_IDLE_TIRED);

    if (m_nPedFlags.bResetWalkAnims)
    {
        if (pWalk)
            pWalk->SetCurrentTime(0.0f);
        if (pRun)
            pRun->SetCurrentTime(0.0f);
        if (pSprint)
            pSprint->SetCurrentTime(0.0f);
        m_nPedFlags.bResetWalkAnims = false;
    }

    if ((pRunStop1 && pRunStop1->IsFlagSet(ABA_FLAG_ISPLAYING)) || (pRunStop2 && pRunStop2->IsFlagSet(ABA_FLAG_ISPLAYING)))
    {
        m_eMoveState = PEDMOVE_RUN;
        if (pRunStop1 && !pRunStop1->IsFlagSet(ABA_FLAG_ISPLAYING) && pRunStop1->GetCurrentTime() < pRunStop1->GetTotalTime())
            pRunStop1->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if ((pRunStop1 && pRunStop1->GetBlendDelta() >= 0.0f) || (pRunStop2 && pRunStop2->GetBlendDelta() >= 0.0f))
    {
        if (pRunStop1)
        {
            pRunStop1->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pRunStop1->SetBlendAmount(1.0f);
            pRunStop1->SetBlendDelta(-8.0f);
        }
        else if (pRunStop2)
        {
            pRunStop2->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pRunStop2->SetBlendAmount(1.0f);
            pRunStop2->SetBlendDelta(-8.0f);
        }
        RestoreHeadingRate();

        if (pIdle == NULL)
            pIdle = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        pIdle->SetBlendAmount(0.0f);
        pIdle->SetBlendDelta(8.0f);
    }
    else if (GetPlayerData()->m_moveBlendRatio == 0.0f && pSprint == NULL)
    {
        if (GetPadFromPlayer()->GetForceCameraBehindPlayer() && GetPadFromPlayer()->AimWeaponLeftRight(NULL) && GetAim().nMode == CCam::MODE_FOLLOWPED)
        {
            static const float PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT = 1.0f;
            if (GetPadFromPlayer()->AimWeaponLeftRight(NULL) < 0.0)
            {
                if (pLeft == NULL || pLeft->GetBlendDelta() < 0.0f || (pLeft->GetBlendAmount() < 1.0f && pLeft->GetBlendDelta() <= 0.0f))
                    pLeft = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_L, 16.0f);
                pLeft->SetSpeed(fabsf(GetPadFromPlayer()->AimWeaponLeftRight(NULL)) * PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT / PAD_STICK_RANGE);
            }
            else
            {
                if (pRight == NULL || pRight->GetBlendDelta() < 0.0f || (pRight->GetBlendAmount() < 1.0f && pRight->GetBlendDelta() <= 0.0f))
                    pRight = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_R, 16.0f);
                pRight->SetSpeed(fabsf(GetPadFromPlayer()->AimWeaponLeftRight(NULL)) * PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT / PAD_STICK_RANGE);
            }

            if (pIdle && pIdle->GetBlendAmount() <= 0.01f)
                delete pIdle;
        }
        else if (pIdle == NULL)
            CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);

        if (GetPlayerData()->m_fSprintEnergy < 0.0f && !GetPedIntelligence()->GetTaskFighting() && !GetPedIntelligence()->GetTaskUseGun() &&
            !GetPedIntelligence()->GetTaskDuck(true) && !GetPedIntelligence()->GetTaskThrow() && !GetPedIntelligence()->GetTaskJetPack() &&
            !CWorld::TestSphereAgainstWorld(GetPosition(), 0.5f, NULL, true, false, false, false, false, false))
        {
            if (pIdleTired == NULL)
            {
                if (CClothes::GetDefaultPlayerMotionGroup() == ANIM_PLAYER_FAT_PED)
                    pIdleTired = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_PLAYER_FAT_TIRED_PED, ANIM_STD_IDLE_TIRED, 4.0f);
                else
                    pIdleTired = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
                pIdleTired->SetFlag(ABA_FLAG_ISPLAYING);
            }
        }
        else if (pIdleTired && pIdleTired->GetBlendAmount() > 0.0f && pIdleTired->GetBlendDelta() >= 0.0f)
        {
            pIdleTired->ClearFlag(ABA_FLAG_ISPLAYING);
            pIdleTired->SetBlendDelta(-2.0f);
        }

        m_eMoveState = PEDMOVE_STILL;
    }
    else
    {
        if (pIdle)
        {
            if (!pStartWalk)
            {
                pStartWalk = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_STARTWALK);
            }
            else
            {
                pStartWalk->SetBlendAmount(1.0f);
                pStartWalk->SetBlendDelta(0.0f);
            }
            // a group whose start is its idle (the skaters') would stand still until it ends: it's done at once
            if (pStartWalk->GetAnimHashKey() == CAnimManager::GetAnimAssociation(m_motionAnimGroup, ANIM_STD_IDLE)->GetAnimHashKey())
                pStartWalk->ClearFlag(ABA_FLAG_ISPLAYING);
            if (pWalk)
                pWalk->SetCurrentTime(0.0f);
            if (pRun)
                pRun->SetCurrentTime(0.0f);
            delete pIdle;
            if (pIdleTired)
                pIdleTired->SetBlendDelta(-4.0f);
            delete pSprint;
            pSprint = NULL;
            m_eMoveState = PEDMOVE_WALK;
        }

        if (pRunStop1)
        {
            delete pRunStop1;
            RestoreHeadingRate();
        }
        if (pRunStop2)
        {
            delete pRunStop2;
            RestoreHeadingRate();
        }
        if (pLeft)
            delete pLeft;
        if (pRight)
            delete pRight;

        if (pWalk == NULL)
        {
            pWalk = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_WALK);
            pWalk->SetBlendAmount(0.0f);
        }
        if (pRun == NULL)
        {
            pRun = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUN);
            pRun->SetBlendAmount(0.0f);
        }

        if (pStartWalk && (!pStartWalk->IsFlagSet(ABA_FLAG_ISPLAYING) || pStartWalk->GetCurrentTime() + pStartWalk->GetTimeStep() >= pStartWalk->GetTotalTime()))
        {
            delete pStartWalk;
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pStartWalk = NULL;
        }

        if (GetMoveState() == PEDMOVE_SPRINT)
        {
            if (pStartWalk)
                m_eMoveState = PEDMOVE_STILL;
        }

        if (pSprint && (GetMoveState() != PEDMOVE_SPRINT || GetPlayerData()->m_moveBlendRatio < 0.4f))
        {
            bool bRunStop = false;
            if (pSprint->GetBlendAmount() == 0.0f)
            {
                pSprint->SetBlendDelta(-1000.0f);
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            else if (pSprint->GetBlendDelta() < 0.0f && pSprint->GetBlendAmount() < 0.8f)
            {
                if (GetPlayerData()->m_moveBlendRatio < 1.0f)
                {
                    pSprint->SetBlendDelta(-8.0f);
                    pRun->SetBlendDelta(8.0f);
                }
            }
            else if (GetPlayerData()->m_moveBlendRatio < 0.4f)
            {
                if (pSprint->GetCurrentTime() / pSprint->GetTotalTime() < 0.5)
                {
                    pRunStop1 = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_RUNSTOP1);
                    pRunStop1->SetBlendAmount(1.0f);
                    pRunStop1->SetDeleteCallback(RestoreHeadingRateCB, this);
                }
                else
                {
                    pRunStop2 = CAnimManager::AddAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, ANIM_STD_RUNSTOP2);
                    pRunStop2->SetBlendAmount(1.0f);
                    pRunStop2->SetDeleteCallback(RestoreHeadingRateCB, this);
                }
                SetHeadingRate(0.0f);
                bRunStop = true;
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pSprint->SetBlendDelta(-1000.0f);
                pWalk->ClearFlag(ABA_FLAG_ISPLAYING);
                pRun->ClearFlag(ABA_FLAG_ISPLAYING);
                pWalk->SetBlendAmount(0.0f);
                pRun->SetBlendAmount(0.0f);
                pWalk->SetBlendDelta(0.0f);
                pRun->SetBlendDelta(0.0f);
            }
            else if (pSprint->GetBlendDelta() >= 0.0f)
            {
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pSprint->SetBlendDelta(-1.0f);
                pRun->SetBlendDelta(1.0f);
            }

            // walk and run take what the sprint leaves in the mix the move blend ratio gives them below once the sprint
            // is gone, rather than fading run in and snapping to that mix when the sprint is removed (walking off a
            // sprint went run then walk in one frame)
            if (!bRunStop)
            {
                const float fLeft = 1.0f - CMaths::Clamp(pSprint->GetBlendAmount(), 0.0f, 1.0f);
                pWalk->SetBlendAmount(fLeft * CMaths::Clamp(2.0f - GetPlayerData()->m_moveBlendRatio, 0.0f, 1.0f));
                pRun->SetBlendAmount(fLeft * CMaths::Clamp(GetPlayerData()->m_moveBlendRatio - 1.0f, 0.0f, 1.0f));
                pWalk->SetBlendDelta(0.0f);
                pRun->SetBlendDelta(0.0f);
            }

            if (GetPlayerData()->m_moveBlendRatio > 1.0f)
                m_eMoveState = PEDMOVE_RUN;
            else
                m_eMoveState = PEDMOVE_WALK;
        }
        else if (pStartWalk)
        {
            pWalk->ClearFlag(ABA_FLAG_ISPLAYING);
            pRun->ClearFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(0.0f);
            pRun->SetBlendAmount(0.0f);
        }
        else if (GetMoveState() == PEDMOVE_SPRINT)
        {
            if (!pSprint)
            {
                if (pRun->GetBlendAmount() < 1.0f)
                {
                    if (pWalk->GetBlendAmount() == 0.0f && pRun->GetBlendAmount() == 0.0f)
                        pWalk->SetBlendAmount(1.0f);

                    if (pRun->GetBlendDelta() <= 0.0f)
                        pRun = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUN, 4.0f);

                    GetPlayerData()->m_moveBlendRatio = 1.0f + pRun->GetBlendDelta();
                }
                else
                {
                    pSprint = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUNFAST, 2.0f);
                }
            }
            else if (pSprint->GetBlendDelta() < 0.0f)
            {
                pSprint->SetBlendDelta(2.0f);
                pRun->SetBlendDelta(-2.0f);
            }
        }
        else if (GetPlayerData()->m_moveBlendRatio < 1.0f)
        {
            pWalk->SetBlendAmount(1.0f);
            pRun->SetBlendAmount(0.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            m_eMoveState = PEDMOVE_WALK;
        }
        else if (GetPlayerData()->m_moveBlendRatio < 2.0f)
        {
            pWalk->SetBlendAmount(2.0f - GetPlayerData()->m_moveBlendRatio);
            pRun->SetBlendAmount(GetPlayerData()->m_moveBlendRatio - 1.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            m_eMoveState = PEDMOVE_RUN;
        }
        else
        {
            pWalk->SetBlendAmount(0.0f);
            pRun->SetBlendAmount(1.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            m_eMoveState = PEDMOVE_RUN;
        }
    }

    if (GetPlayerData()->m_bAdrenaline)
    {
        if (CTimer::GetTimeInMilliseconds() > GetPlayerData()->m_AdrenalineEndTime)
        {
            GetPlayerData()->m_bAdrenaline = false;
            CTimer::ms_fTimeScale = 1.0f;
            if (pStartWalk)
                pStartWalk->SetSpeed(1.0f);
            if (pWalk)
                pWalk->SetSpeed(1.0f);
            if (pRun)
                pRun->SetSpeed(1.0f);
            if (pSprint)
                pSprint->SetSpeed(1.0f);
        }
        else
        {
            CTimer::ms_fTimeScale = 1.0f / 3.0f;
            if (pStartWalk)
                pStartWalk->SetSpeed(2.0f);
            if (pWalk)
                pWalk->SetSpeed(2.0f);
            if (pRun)
                pRun->SetSpeed(2.0f);
            if (pSprint)
                pSprint->SetSpeed(2.0f);
        }
    }

    if (pSprint)
    {
        if (GetAim().nMode == CCam::MODE_FIXED)
            pSprint->SetSpeed(0.7f);
        else
            pSprint->SetSpeed(CMaths::Max(1.0f, GetButtonSprintResults(SPRINT_ON_FOOT)));
    }
}

bool CPlayerPed::DoesPlayerWantNewWeapon(eWeaponType newWeapon, bool bInCar)
{
    int32 slot = CWeaponInfo::GetWeaponInfo(newWeapon, WEAPONSKILL_STD)->m_nWeaponSlot;
    eWeaponType playersWeapon = m_WeaponSlots[slot].m_eWeaponType;

    if (playersWeapon == newWeapon || playersWeapon == WEAPONTYPE_UNARMED)
        return true;
    if (bInCar)
        return false;

    // tests the flag twice, the second time negated; dead as written
    if (GetPedIntelligence()->GetTaskJetPack() && m_nCurrentWeapon == slot &&
        CWeaponInfo::GetWeaponInfo(playersWeapon, GetWeaponSkill(playersWeapon))->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) &&
        !CWeaponInfo::GetWeaponInfo(playersWeapon, GetWeaponSkill(playersWeapon))->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        return false;

    if ((GetPedState() == PED_ATTACK || GetPedState() == PED_AIMGUN) && slot == m_nCurrentWeapon)
        return false;

    return true;
}

void CPlayerPed::ProcessWeaponSwitch(CPad* pPad)
{
    if (m_pAttachToEntity == NULL && !GetPedIntelligence()->GetTaskJetPack())
    {
        const int16 nWeaponCamMode = GetAim().nWeaponMode;
        if (GetWeaponLockOnTarget() == NULL && !GetPlayerData()->m_bFreeAiming && !GetPlayerData()->m_bDontAllowWeaponChange && !GetPlayerData()->m_bInVehicleDontAllowWeaponChange)
        {
            if (pPad->CycleWeaponRightJustDown())
            {
                if (nWeaponCamMode != CCam::MODE_M16_1STPERSON && nWeaponCamMode != CCam::MODE_M16_1STPERSON_RUNABOUT && nWeaponCamMode != CCam::MODE_SNIPER &&
                    nWeaponCamMode != CCam::MODE_SNIPER_RUNABOUT && nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER && nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT &&
                    nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER_HS && nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS && nWeaponCamMode != CCam::MODE_CAMERA)
                {
                    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon + 1;
                    while (true)
                    {
                        // past the last slot: back to the fists
                        if (GetPlayerData()->m_nChosenWeapon >= WEAPONSLOP_TYPE_DETONATOR + 1)
                        {
                            GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
                            break;
                        }

                        if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType != WEAPONTYPE_UNARMED &&
                            m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].HasWeaponAmmoToBeUsed())
                            break;

                        GetPlayerData()->m_nChosenWeapon++;
                    }
                }
            }
            else if (pPad->CycleWeaponLeftJustDown())
            {
                if (nWeaponCamMode != CCam::MODE_M16_1STPERSON && nWeaponCamMode != CCam::MODE_SNIPER && nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER &&
                    nWeaponCamMode != CCam::MODE_ROCKETLAUNCHER_HS && nWeaponCamMode != CCam::MODE_CAMERA)
                {
                    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon - 1;
                    while (true)
                    {
                        if (GetPlayerData()->m_nChosenWeapon < WEAPONSLOT_TYPE_UNARMED)
                            GetPlayerData()->m_nChosenWeapon = WEAPONSLOP_TYPE_DETONATOR;

                        if (GetPlayerData()->m_nChosenWeapon == WEAPONSLOT_TYPE_UNARMED)
                            break;

                        if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType != WEAPONTYPE_UNARMED &&
                            m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].HasWeaponAmmoToBeUsed())
                            break;

                        GetPlayerData()->m_nChosenWeapon--;
                    }
                }
            }
        }

        if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() != FIRETYPE_MELEE &&
            !(pPad->GetWeapon(this) && GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN) && GetWeapon()->m_nAmmoTotal <= 0)
        {
            if (nWeaponCamMode == CCam::MODE_M16_1STPERSON || nWeaponCamMode == CCam::MODE_SNIPER || nWeaponCamMode == CCam::MODE_ROCKETLAUNCHER ||
                nWeaponCamMode == CCam::MODE_ROCKETLAUNCHER_HS)
                return;

            // out of ammo: pick another weapon, the slots below tried first
            if (GetWeapon()->GetWeaponType() == WEAPONTYPE_DETONATOR && m_WeaponSlots[WEAPONSLOT_TYPE_THROWN].m_eWeaponType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_THROWN;
            else
                GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon - 1;

            while (true)
            {
                if (GetPlayerData()->m_nChosenWeapon < WEAPONSLOT_TYPE_UNARMED)
                {
                    GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
                    break;
                }
                if (GetPlayerData()->m_nChosenWeapon == WEAPONSLOT_TYPE_RIFLE && m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType == WEAPONTYPE_BASEBALLBAT)
                    break;
                if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_nAmmoTotal > 0 && GetPlayerData()->m_nChosenWeapon != WEAPONTYPE_MOLOTOV &&
                    GetPlayerData()->m_nChosenWeapon != WEAPONTYPE_TEARGAS && GetPlayerData()->m_nChosenWeapon != WEAPONTYPE_GRENADE)
                    break;
                GetPlayerData()->m_nChosenWeapon--;
            }
        }
    }

    ProcessChosenWeapon();
}

void CPlayerPed::ProcessChosenWeapon()
{
    if (GetPlayerData()->m_nChosenWeapon != m_nCurrentWeapon &&
        (GetPedIntelligence()->GetTaskUseGun() == NULL || (!GetPedIntelligence()->GetTaskUseGun()->GetIsFiring() && !GetPedIntelligence()->GetTaskUseGun()->GetIsReloading())))
    {
        RemoveWeaponAnims(m_nCurrentWeapon, -1000.0f);
        MakeChangesForNewWeapon(GetPlayerData()->m_nChosenWeapon);
    }
}

void CPlayerPed::MakeChangesForNewWeapon(int32 weaponSlot)
{
    if (weaponSlot != -1)
        MakeChangesForNewWeapon(m_WeaponSlots[weaponSlot].m_eWeaponType);
}

void CPlayerPed::MakeChangesForNewWeapon(eWeaponType NewWeaponType)
{
    CWeapon* pCurrWeapon = GetWeapon();
    if (pCurrWeapon)
        pCurrWeapon->StopWeaponEffect();

    if (GetPedState() == PED_SNIPER_MODE)
        ClearWeaponCamMode();

    SetCurrentWeapon(NewWeaponType);
    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon;
    GetPlayerData()->m_fAttackButtonCounter = 0.0f;

    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    GetWeapon()->m_nAmmoInClip = MIN(GetWeapon()->m_nAmmoTotal, (int32)pWeaponInfo->GetWeaponAmmo());

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        ClearWeaponTarget();

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_ONLYFREEAIM))
        GetPlayerData()->m_bFreeAiming = false;

    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_WEAPON_ATTACK);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    }

    ClearWeaponCamMode();
}

void CPlayerPed::ProcessAnimGroups()
{
    AssocGroupId nGroupChoice = ANIM_STD_PED;
    AssocGroupId requiredMotionGroup = m_motionAnimGroup;
    bool bMotionHasFatAnims = true;

    if ((!(GetPlayerData()->m_fFPSMoveHeading > -(50.0f * PI / 180.0f)) || !(GetPlayerData()->m_fFPSMoveHeading < 50.0f * PI / 180.0f)) && GetAim().IsMouse3rdPerson() &&
        CanStrafeOrMouseControl())
        nGroupChoice = requiredMotionGroup;
    else
    {
        int32 weaponType = WEAPONTYPE_UNARMED;
        if (m_pWeaponClump)
        {
            CClumpModelInfo* pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump);
            if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_WEAPON)
                weaponType = ((CWeaponModelInfo*)pModelInfo)->GetWeaponInfo();
        }

        if (weaponType == WEAPONTYPE_ROCKETLAUNCHER || weaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
        {
            requiredMotionGroup = ANIM_PLAYER_ROCKET_PED;
        }
        else if (GetPedIntelligence()->GetTaskJetPack())
        {
            requiredMotionGroup = ANIM_PLAYER_JETPACK_PED;
            bMotionHasFatAnims = false;
        }
        else if (weaponType == WEAPONTYPE_BASEBALLBAT || weaponType == WEAPONTYPE_SHOVEL || weaponType == WEAPONTYPE_POOL_CUE)
        {
            requiredMotionGroup = ANIM_PLAYER_BBBAT_PED;
        }
        else if (weaponType == WEAPONTYPE_CHAINSAW || weaponType == WEAPONTYPE_FLAMETHROWER || weaponType == WEAPONTYPE_MINIGUN)
        {
            requiredMotionGroup = ANIM_PLAYER_CHAINSAW_PED;
        }
        else if (weaponType == WEAPONTYPE_M4 || weaponType == WEAPONTYPE_AK47 || weaponType == WEAPONTYPE_SPAS12_SHOTGUN || weaponType == WEAPONTYPE_SHOTGUN ||
                 weaponType == WEAPONTYPE_SNIPERRIFLE || weaponType == WEAPONTYPE_COUNTRYRIFLE)
        {
            requiredMotionGroup = ANIM_PLAYER_2ARMED_PED;
        }
        else if (GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
        {
            requiredMotionGroup = ANIM_PLAYER_SNEAK_PED;
            bMotionHasFatAnims = false;
        }
        else
            requiredMotionGroup = ANIM_PLAYER_PED;
    }

    if (bMotionHasFatAnims)
    {
        int32 motionGroup = CClothes::GetDefaultPlayerMotionGroup();
        requiredMotionGroup = AssocGroupId(requiredMotionGroup + motionGroup - ANIM_PLAYER_PED);
    }
    // sa-mp skips this store unless the server set UsePlayerPedAnims, the ped then walks as its skin
    if (pNetGame && !pNetGame->GetSettings()->bUseCJWalk)
        requiredMotionGroup = ((CPedModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetMotionAnimGroup();
    if (m_motionAnimGroup != requiredMotionGroup)
    {
        m_motionAnimGroup = requiredMotionGroup;
        ReApplyMoveAnims();
    }

    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    bool bRemoveStdMeleeCombo = false;
    bool bRemoveExtraMeleeCombo = false;
    AssocGroupId nAnimGrp = ANIM_STD_PED;

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE && !m_nPedFlags.bInVehicle)
    {
        if (pWeaponInfo->GetMeleeCombo() != MCOMBO_UNARMED_1)
        {
            nAnimGrp = CTaskSimpleFight::m_aComboData[pWeaponInfo->GetMeleeCombo() - MCOMBO_UNARMED_1].nAnimGroup;
            if (nAnimGrp != GetPlayerData()->m_MeleeWeaponAnimReferenced)
            {
                if (GetPlayerData()->m_MeleeWeaponAnimReferenced != ANIM_STD_PED)
                    bRemoveStdMeleeCombo = true;

                CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(nAnimGrp)->GetAnimBlock();
                if (pAnimBlock == NULL)
                    pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(nAnimGrp));

                int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
                if (pAnimBlock->m_loaded != true)
                    CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
                else if (GetPlayerData()->m_MeleeWeaponAnimReferenced == ANIM_STD_PED)
                {
                    CAnimManager::AddAnimBlockRef(blockIndex);
                    GetPlayerData()->m_MeleeWeaponAnimReferenced = nAnimGrp;
                }
            }
        }
        else if (GetPlayerData()->m_MeleeWeaponAnimReferenced != ANIM_STD_PED)
            bRemoveStdMeleeCombo = true;

        if (m_nExtraMeleeCombo != MCOMBO_UNARMED_1)
        {
            nAnimGrp = CTaskSimpleFight::m_aComboData[m_nExtraMeleeCombo - MCOMBO_UNARMED_1].nAnimGroup;
            if (nAnimGrp != GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
            {
                if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra != ANIM_STD_PED)
                    bRemoveExtraMeleeCombo = true;

                CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(nAnimGrp)->GetAnimBlock();
                if (pAnimBlock == NULL)
                    pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(nAnimGrp));

                int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
                if (pAnimBlock->m_loaded != true)
                    CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
                else if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra == ANIM_STD_PED)
                {
                    CAnimManager::AddAnimBlockRef(blockIndex);
                    GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = nAnimGrp;
                }
            }
        }
        else if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra != ANIM_STD_PED)
            bRemoveExtraMeleeCombo = true;
    }
    else
    {
        bRemoveStdMeleeCombo = true;
        bRemoveExtraMeleeCombo = true;
    }

    if (bRemoveStdMeleeCombo && GetPlayerData()->m_MeleeWeaponAnimReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferenced)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        // sa-mp: fighting style changes can drop a ref twice, don't underflow
        if (pAnimBlock && CAnimManager::GetNumRefsToAnimBlock(blockIndex) > 0)
            CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    }

    if (bRemoveExtraMeleeCombo && GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        // sa-mp: fighting style changes can drop a ref twice, don't underflow
        if (pAnimBlock && CAnimManager::GetNumRefsToAnimBlock(blockIndex) > 0)
            CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    }
}

void CPlayerPed::ClearWeaponTarget()
{
    if (GetPedType() == PEDTYPE_PLAYER1)
    {
        SetWeaponLockOnTarget(NULL);
        // sa-mp: only the local player owns the camera, and the crosshair
        if (IsLocalPlayer())
        {
            TheCamera.ClearPlayerWeaponMode();
            CWeaponEffects::ClearCrossHair(GetPedType());
        }
    }
}

float CPlayerPed::GetWeaponRadiusOnScreen()
{
    eWeaponType weaponType = GetWeapon()->GetWeaponType();
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(weaponType, GetWeaponSkill());
    float fScopeSizeMult = 0.5f / pWeaponInfo->GetAccuracy();

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        return 0.0f;

    if (weaponType == WEAPONTYPE_SHOTGUN || weaponType == WEAPONTYPE_SAWNOFF_SHOTGUN || weaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        static const float SCOPE_SHOTGUN_MULT = 1.0f;
        fScopeSizeMult *= SCOPE_SHOTGUN_MULT;
    }
    else
    {
        static const float SCOPE_RANGE_BASE = 15.0f;
        static const float SCOPE_BUTTON_COUNTER_MULT = 0.5f;
        fScopeSizeMult *= MIN(1.0f, SCOPE_RANGE_BASE / pWeaponInfo->GetWeaponRange());
        fScopeSizeMult *= 1.0f + SCOPE_BUTTON_COUNTER_MULT * GetPlayerData()->m_fAttackButtonCounter;
        if (m_nPedFlags.bIsDucking)
            fScopeSizeMult *= 0.5f;
    }

    if (fScopeSizeMult < 0.2f)
        fScopeSizeMult = 0.2f;

    return fScopeSizeMult;
}

bool LOSBlockedBetweenPeds(CEntity* pPed1, CEntity* pPed2)
{
    CVector VecPos1;
    CVector VecPos2;

    if (pPed1->GetType() == ENTITY_TYPE_PED)
    {
        ((CPed*)pPed1)->GetBonePosition(VecPos1, BONETAG_NECK, false);
        if (((CPed*)pPed1)->m_nPedFlags.bIsDucking)
            VecPos1.z += 0.35f;
    }
    else
    {
        VecPos1 = pPed1->GetPosition();
    }

    if (pPed2->GetType() == ENTITY_TYPE_PED)
        ((CPed*)pPed2)->GetBonePosition(VecPos2, BONETAG_NECK, false);
    else
        VecPos2 = pPed2->GetPosition();

    CColPoint colPoint;
    CEntity* pHitEntity;
    bool bResult = CWorld::ProcessLineOfSight(VecPos1, VecPos2, colPoint, pHitEntity, true, false, false, true, false, false, false, true);
    if (!bResult)
        return false;
    if (pHitEntity != pPed2)
        return true;
    return false;
}

void CPlayerPed::Clear3rdPersonMouseTarget()
{
    if (m_pMouseLockOnRecruitPed)
    {
        CLEAN_UP_REFERENCE(m_pMouseLockOnRecruitPed, (CEntity**)&m_pMouseLockOnRecruitPed);
        m_pMouseLockOnRecruitPed = NULL;
    }
}

void CPlayerPed::Compute3rdPersonMouseTarget(bool bUseCrosshair)
{
    CPed* pTarget = NULL;

    if (CCamera::m_bUseMouse3rdPerson)
    {
        const float fRange = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->GetTargetRange();
        CVector vecGunMuzzle = GetPosition();
        CVector vecSource;
        CVector vecTarget;
        const SPlayerAim aim = GetAim();

        if (bUseCrosshair)
        {
            CCamera::Find3rdPersonCamTargetVector(aim, fRange, vecGunMuzzle, vecSource, vecTarget);
        }
        else
        {
            vecSource = aim.vecSource;
            vecTarget = aim.vecFront;

            CVector vecSourceOffset = vecSource - vecGunMuzzle;
            if (DotProduct(vecSourceOffset, vecTarget) < 0.0f)
                vecSource -= vecTarget * DotProduct(vecSourceOffset, vecTarget);

            vecTarget *= fRange;
            vecTarget += vecSource;
        }

        {
            CColPoint colPoint;
            CEntity* pHitEntity = NULL;
            CWorld::pIgnoreEntity = this;
            CWorld::bIncludeBikers = true;
            if (CWorld::ProcessLineOfSight(vecSource, vecTarget, colPoint, pHitEntity, false, false, true, false, false, false, false, false))
            {
                CPed* pHitPed = (CPed*)pHitEntity;
                if (pHitEntity != this && pHitPed->IsAlive())
                    pTarget = pHitPed;
            }
            CWorld::ResetLineTestOptions();
        }
    }

    if (pTarget)
    {
        if (pTarget != m_pMouseLockOnRecruitPed)
        {
            if (m_pMouseLockOnRecruitPed)
                CLEAN_UP_REFERENCE(m_pMouseLockOnRecruitPed, (CEntity**)&m_pMouseLockOnRecruitPed);
            m_pMouseLockOnRecruitPed = pTarget;
            REGISTER_REFERENCE(pTarget, (CEntity**)&m_pMouseLockOnRecruitPed);
        }
        m_iMouseLockOnRecruitTimer = CTimer::GetTimeInMilliseconds() + 1000;
    }
    else if (m_pMouseLockOnRecruitPed && (uint32)m_iMouseLockOnRecruitTimer < CTimer::GetTimeInMilliseconds())
    {
        m_pMouseLockOnRecruitPed = NULL;
    }
}

void CPlayerPed::DrawTriangleForMouseRecruitPed() const
{
    if (!m_pMouseLockOnRecruitPed)
        return;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAALWAYS);

    uint8 Red, Green, Blue;
    float targetHealth = m_pMouseLockOnRecruitPed->m_nHealth / m_pMouseLockOnRecruitPed->m_nMaxHealth;
    if (targetHealth > 1.0f)
        targetHealth = 1.0f;
    if (targetHealth > 0.0f)
    {
        Red = targetHealth * 0.0f + (1.0f - targetHealth) * 255.0f;
        Green = targetHealth * 255.0f + (1.0f - targetHealth) * 0.0f;
        Blue = targetHealth * 0.0f + (1.0f - targetHealth) * 0.0f;
    }
    else
        Red = Green = Blue = 0;
    uint8 Alpha = 255;

    const float minScale = 0.175f;
    const float maxScale = 1.0f;
    const float distance = (m_pMouseLockOnRecruitPed->GetPosition() - GetPosition()).Magnitude();
    const float minDistance = 10.0f;
    const float beta = 0.02f;
    const float scale = minScale + CMaths::Min(1.0f, beta * CMaths::Max(distance - minDistance, 0.0f)) * (maxScale - minScale);

    CVector right = TheCamera.GetRight();
    right *= scale;
    CVector up(0.0f, 0.0f, 1.0f);
    up *= scale;

    CVector pos;
    CVector pos0, pos1, pos2;
    if (m_pMouseLockOnRecruitPed->GetPedType() == PEDTYPE_GANG1)
    {
        pos = m_pMouseLockOnRecruitPed->GetPosition() + CVector(0.0f, 0.0f, 1.0f);
        pos0 = pos;
        pos1 = pos - right;
        pos1 += up;
        pos2 = pos + right;
        pos2 += up;
    }
    else
    {
        pos = m_pMouseLockOnRecruitPed->GetPosition() + CVector(0.0f, 0.0f, 1.0f);
        pos0 = pos + up;
        pos1 = pos + right;
        pos2 = pos - right;
    }

    CVector ptToCam = TheCamera.GetPosition() - pos0;
    ptToCam.Normalise();
    pos0 += ptToCam;
    ptToCam = TheCamera.GetPosition() - pos1;
    ptToCam.Normalise();
    pos1 += ptToCam;
    ptToCam = TheCamera.GetPosition() - pos2;
    ptToCam.Normalise();
    pos2 += ptToCam;

    TempVertexBuffer.m_3d[0].setX(pos0.x);
    TempVertexBuffer.m_3d[0].setY(pos0.y);
    TempVertexBuffer.m_3d[0].setZ(pos0.z);
    TempVertexBuffer.m_3d[0].setColor(Red, Green, Blue, Alpha);
    TempVertexBuffer.m_3d[1].setX(pos1.x);
    TempVertexBuffer.m_3d[1].setY(pos1.y);
    TempVertexBuffer.m_3d[1].setZ(pos1.z);
    TempVertexBuffer.m_3d[1].setColor(Red, Green, Blue, 0);
    TempVertexBuffer.m_3d[2].setX(pos2.x);
    TempVertexBuffer.m_3d[2].setY(pos2.y);
    TempVertexBuffer.m_3d[2].setZ(pos2.z);
    TempVertexBuffer.m_3d[2].setColor(Red, Green, Blue, 0);

    TempBufferRenderIndexList[0] = 0;
    TempBufferRenderIndexList[1] = 1;
    TempBufferRenderIndexList[2] = 2;

    rw::im3d::Transform(TempVertexBuffer.m_3d, 3, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
    {
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, 3);
        rw::im3d::End();
    }

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
}

CPlayerInfo* CPlayerPed::GetPlayerInfoForThisPlayerPed()
{
    int32 Loop;
    for (Loop = 0; Loop < WORLD_MAX_PLAYERS; Loop++)
    {
        if (CWorld::Players[Loop].pPed == this)
            return &CWorld::Players[Loop];
    }
    return NULL;
}

void CPlayerPed::DoStuffToGoOnFire()
{
    if (GetPedState() == PED_SNIPER_MODE)
        ClearWeaponCamMode();
}

void CPlayerPed::AnnoyPlayerPed(bool bUsingVees)
{
    if (m_pPedStats->m_nTemper < 52)
        m_pPedStats->m_nTemper++;
    else if (bUsingVees)
    {
        if (m_pPedStats->m_nTemper < 55)
            m_pPedStats->m_nTemper++;
        else
            m_pPedStats->m_nTemper = 46;
    }
}

void CPlayerPed::ClearAdrenaline()
{
    if (GetPlayerData()->m_bAdrenaline && GetPlayerData()->m_AdrenalineEndTime != 0)
    {
        GetPlayerData()->m_AdrenalineEndTime = 0;
        CTimer::SetTimeScale(1.0f);
    }
}

void CPlayerPed::SetPlayerMoveBlendRatio(CVector* pvecTarget)
{
    if (pvecTarget)
    {
        CVector2D vec2DDiff(pvecTarget->x - GetPosition().x, pvecTarget->y - GetPosition().y);
        GetPlayerData()->m_moveBlendRatio = vec2DDiff.Magnitude() * 2.0f;
        if (GetPlayerData()->m_moveBlendRatio > 2.0f)
            GetPlayerData()->m_moveBlendRatio = 2.0f;
    }
    else
    {
        switch (GetMoveState())
        {
            case PEDMOVE_WALK:
                GetPlayerData()->m_moveBlendRatio = 1.0f;
                break;
            case PEDMOVE_RUN:
                GetPlayerData()->m_moveBlendRatio = 1.8f;
                break;
            case PEDMOVE_SPRINT:
                GetPlayerData()->m_moveBlendRatio = 2.5f;
                break;
            default:
                GetPlayerData()->m_moveBlendRatio = 0.0f;
                break;
        }
    }
    SetRealMoveAnim();
}

void CPlayerPed::ResetSprintEnergy()
{
    GetPlayerData()->m_fSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
}

bool CPlayerPed::HandleSprintEnergy(bool bSprint, float fRate)
{
    // its own client knows how tired it is, the sync shows it
    if (IsRemotePlayer())
        return bSprint && !((CRemotePlayerPed*)this)->m_bTired;

    float ts = CTimer::GetTimeStep() * fRate;
    if (bSprint)
    {
        if ((this == FindPlayerPed() && CWorld::Players[CWorld::PlayerInFocus].DoesNotGetTired) || GetPlayerData()->m_bAdrenaline || fRate == 0.0f)
            return true;

        if (GetPlayerData()->m_fSprintEnergy > -150.0f)
        {
            GetPlayerData()->m_fSprintEnergy = CMaths::Max(-150.0f, GetPlayerData()->m_fSprintEnergy - ts);
            return true;
        }
        return false;
    }
    else if (GetPlayerData()->m_fSprintEnergy < CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY))
    {
        GetPlayerData()->m_fSprintEnergy += CTimer::GetTimeStep() * fRate * 0.5f;
    }
    return false;
}

float CPlayerPed::ControlButtonSprint(eSprintType nSprintType)
{
    if (GetPlayerData() == NULL)
        return 0.0f;

    CPad* pPad = GetPadFromPlayer();
    bool bCanSprint = false;

    if (!GetPlayerData()->m_bPlayerSprintDisabled && (GetPlayerData()->m_fSprintControlCounter > 0.0f || GetPlayerData()->m_fSprintEnergy > 0.0f))
        bCanSprint = true;

    if (pPad->SprintJustDown() && bCanSprint)
    {
        GetPlayerData()->m_fSprintControlCounter =
            CMaths::Min(PLAYER_SPRINT_SET[nSprintType].fMaxLimit, GetPlayerData()->m_fSprintControlCounter + PLAYER_SPRINT_SET[nSprintType].fTapAdd);
    }
    else if (pPad->GetSprint() && bCanSprint)
    {
        GetPlayerData()->m_fSprintControlCounter = CMaths::Max(1.0f, GetPlayerData()->m_fSprintControlCounter - PLAYER_SPRINT_SET[nSprintType].fHoldSub * CTimer::GetTimeStep());
    }
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f)
    {
        GetPlayerData()->m_fSprintControlCounter = CMaths::Max(0.0f, GetPlayerData()->m_fSprintControlCounter - PLAYER_SPRINT_SET[nSprintType].fReleaseSub * CTimer::GetTimeStep());
    }

    float fSprintMult = 0.0f;
    float fUseEnergyMult = 1.0f;

    if (GetPlayerData()->m_fSprintControlCounter > PLAYER_SPRINT_SET[nSprintType].fThreshhold)
    {
        fSprintMult = GetPlayerData()->m_fSprintControlCounter / PLAYER_SPRINT_SET[nSprintType].fThreshhold;
        fUseEnergyMult = PLAYER_SPRINT_SET[nSprintType].fEnergyRateBashing;
    }
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f && bCanSprint)
    {
        fSprintMult = 1.0f;
        fUseEnergyMult = PLAYER_SPRINT_SET[nSprintType].fEnergyRateStd;
    }

    if (fSprintMult > 0.0f)
    {
        if (HandleSprintEnergy(true, fUseEnergyMult))
            return 1.0f + PLAYER_SPRINT_SET[nSprintType].fResultMult * CMaths::Max(0.0f, fSprintMult - 1.0f);
        GetPlayerData()->m_fSprintControlCounter = 0.0f;
    }
    return 0.0f;
}

float CPlayerPed::GetButtonSprintResults(eSprintType nSprintType)
{
    if (GetPlayerData()->m_fSprintControlCounter > PLAYER_SPRINT_THRESHOLD)
        return 1.0f + PLAYER_SPRINT_SET[nSprintType].fResultMult * CMaths::Max(0.0f, GetPlayerData()->m_fSprintControlCounter / PLAYER_SPRINT_THRESHOLD - 1.0f);
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f)
        return 1.0f;
    return 0.0f;
}

void CPlayerPed::ResetPlayerBreath()
{
    GetPlayerData()->m_fBreath = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
    GetPlayerData()->m_bRequireHandleBreath = false;
}

void CPlayerPed::HandlePlayerBreath(bool bUnderwater, float fRate)
{
    // a remote player drowns at its own client
    if (IsRemotePlayer())
        return;

    if (bUnderwater)
    {
        float ts = CTimer::GetTimeStep() * fRate;
        if (GetPlayerData()->m_fBreath > 0.0f && m_nPedFlags.bDrownsInWater)
            GetPlayerData()->m_fBreath = CMaths::Max(0.0f, GetPlayerData()->m_fBreath - ts);
        else
        {
            // the damage carried and dealt in about a 30 fps frame's amount, where the truncation deals
            // none above ~167 fps, so it comes as at 30 fps
            GetPlayerData()->m_fDrownDamageCarry += ts * 3.0f;
            float fDamage30 = TIMER_STEP_AT_30FPS * fRate * 3.0f;
            if (GetPlayerData()->m_fDrownDamageCarry >= CMaths::Max(1.0f, fDamage30 - 0.5f))
            {
                int32 nDamage = (int32)GetPlayerData()->m_fDrownDamageCarry;
                GetPlayerData()->m_fDrownDamageCarry -= nDamage;
                CWeapon::GenerateDamageEvent(this, this, WEAPONTYPE_DROWNING, nDamage, PED_SPHERE_CHEST, 0);
            }
        }
    }
    else if (GetPlayerData()->m_fBreath < CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER))
    {
        GetPlayerData()->m_fBreath += 2.0f * fRate * CTimer::GetTimeStep();
    }
    GetPlayerData()->m_bRequireHandleBreath = false;
}
